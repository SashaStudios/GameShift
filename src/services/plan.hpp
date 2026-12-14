#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

// The only service operations are running -> stopped -> running.
// The bit numbers are stable across releases. A new assignment needs a new format.
namespace svc {
using Word=std::uint32_t;
using Wide=std::uint64_t;
inline constexpr Word count=3,all=(1u<<count)-1;
constexpr Word bit(Word i){return i<count?1u<<i:0;}
constexpr bool legal(Word mask){return mask&&!(mask&~all);}
enum class Step:Word { ready,prepared,holding,restoring,conflict,done,aborted };
enum class State { unknown,running,stopped,busy };
enum class Attempt { rejected,accepted,uncertain };
struct Record {
    Word format=0x10001,requested=0,pending=0,applied=0;
    Step step=Step::ready;
    Word error=0,broker=0,uncertain=0;
    Wide launched=0,updated=0;
    std::array<Wide,count> config{};
    std::array<Wide,count> born{};
    std::array<Word,count> pid{};
    Word check=0;
    Word digest()const{
        Word sum=2166136261u;
        auto mix=[&](Wide item){for(int n=0;n<8;n++){sum=(sum^Word(item&255))*16777619u;item>>=8;}};
        mix(format);mix(requested);mix(pending);mix(applied);mix(Word(step));mix(error);
        mix(broker);mix(uncertain);mix(launched);mix(updated);
        for(Word i=0;i<count;++i){mix(config[i]);mix(born[i]);mix(pid[i]);}
        return sum;
    }
    bool valid()const{
        if(format!=0x10001||!legal(requested)||!broker||!launched||!updated||
           (pending&~requested)||(applied&~requested)||(uncertain&~pending)||
           Word(step)>Word(Step::aborted)||check!=digest())return false;
        if((step==Step::done||step==Step::aborted||step==Step::ready)&&pending)return false;
        if(step==Step::holding&&(pending!=requested||applied!=requested||uncertain))return false;
        for(Word i=0;i<count;++i)if((requested&bit(i))&&(!config[i]||!born[i]||!pid[i]))return false;
        return true;
    }
};
static_assert(std::is_trivially_copyable_v<Record>);
enum class Result:Word { restored=0,cancelled=10,blocked,failed,repair,badRequest,locked,unavailable };
inline constexpr Wide waitGame=15*60*1000ull,hardLimit=4*60*60*1000ull;
constexpr bool expired(Wide elapsed,bool seen){
    return elapsed>=(seen?hardLimit:waitGame);
}
template<class System> struct Plan {
    System& os;
    Record r;
    bool keep(Step step){
        r.step=step;
        return os.save(r);
    }
    // A failed journal write must never keep us from trying every rollback.
    Result restore(bool interrupted=false,bool confirmedRepair=false){
        bool failed=false;
        for(Word n=count;n>0;--n){
            Word i=n-1,b=bit(i);
            if(!(r.pending&b))continue;
            if(!keep(Step::restoring))failed=true;
            auto current=os.observe(i,r);
            bool ok=current==State::running;
            if(current==State::stopped&&(!(r.uncertain&b)||confirmedRepair))
                ok=os.start(i,r)&&os.observe(i,r)==State::running;
            if(ok){r.pending&=~b;r.uncertain&=~b;}
            else if(!r.error)r.error=os.failure();
            if(!keep(ok?Step::restoring:Step::conflict))failed=true;
        }
        if(r.pending||failed){
            if(!r.error)r.error=os.failure();
            keep(Step::conflict);
            return Result::repair;
        }
        if(!keep(interrupted?Step::aborted:Step::done))return Result::repair;
        return interrupted?Result::failed:Result::restored;
    }
    Result apply(bool consent){
        if(!consent)return Result::cancelled;
        if(!legal(r.requested)||r.pending||r.applied||r.step!=Step::ready)return Result::blocked;
        for(Word i=0;i<count;i++)if((r.requested&bit(i))&&!os.match(i,r))return Result::blocked;
        if(os.cancelled())return Result::cancelled;
        if(!keep(Step::ready))return Result::unavailable;
        auto fail=[&](){r.error=os.failure();return restore(true);};
        for(Word i=0;i<count;i++){
            const Word b=bit(i);
            if(!(r.requested&b))continue;
            if(os.cancelled()||!os.match(i,r))return fail();
            r.pending|=b;
            // A crash between this write and acceptance requires a fresh decision.
            r.uncertain|=b;
            if(!keep(Step::prepared)){
                r.pending&=~b;r.uncertain&=~b;
                return fail();
            }
            auto reply=os.stop(i,r);
            if(reply==Attempt::rejected){
                r.pending&=~b;r.uncertain&=~b;
                return fail();
            }
            if(reply==Attempt::uncertain)return fail();
            r.uncertain&=~b;r.applied|=b;
            if(!keep(Step::prepared)||os.observe(i,r)!=State::stopped)return fail();
        }
        for(Word i=0;i<count;i++)if((r.pending&bit(i))&&os.observe(i,r)!=State::stopped)return fail();
        if(!keep(Step::holding))return fail();
        os.wait();
        return restore();
    }
};
}
