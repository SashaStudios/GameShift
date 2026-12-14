// Portable crash simulation. No Windows calls, files or real services.
#include "../src/services/plan.hpp"
#include <iostream>
#include <cstdlib>

namespace {
using namespace svc;
#define REQUIRE(x) do { if(!(x)){std::cerr<<"line "<<__LINE__<<": "<<#x<<"\n"; std::abort();} } while(false)

struct Interrupted {};
struct Machine {
    Word chosen=0,stopped=0,commands=0,starts=0;
    Word reject=0,early=0;
    unsigned tick=0,at=0;
    Record journal{};
    void checkpoint(){if(++tick==at)throw Interrupted{};}
    bool cancelled(){return false;}
    Word failure(){return 5;}
    bool save(Record& r){
        checkpoint();
        ++r.updated;r.check=r.digest();REQUIRE(r.valid());
        journal=r;
        checkpoint();return true;
    }
    bool match(Word i,const Record&){
        checkpoint();return (chosen&bit(i))&&!(stopped&bit(i));
    }
    Attempt stop(Word i,const Record&){
        const Word b=bit(i);
        REQUIRE(journal.valid()&&(journal.uncertain&b)&&(journal.pending&b));
        REQUIRE((chosen&b)&&!(commands&b));
        checkpoint();
        if(reject&b)return Attempt::rejected;
        stopped|=b;commands|=b;
        checkpoint();return Attempt::accepted;
    }
    State observe(Word i,const Record&){
        checkpoint();return (stopped&bit(i))?State::stopped:State::running;
    }
    bool start(Word i,const Record&){
        const Word b=bit(i);
        REQUIRE((journal.pending&b)&&(commands&b)&&(stopped&b)&&!(starts&b));
        checkpoint();stopped&=~b;starts|=b;checkpoint();return true;
    }
    void wait(){
        checkpoint();stopped&=~early;checkpoint();
    }
    void recover(){
        REQUIRE(!(stopped&~journal.pending));
        if(!journal.pending)return;
        REQUIRE(journal.valid());
        // User has checked ambiguous transitions and confirmed manual recovery.
        Plan<Machine> resumed{*this,journal};
        REQUIRE(resumed.restore(false,true)==Result::restored);
    }
};
unsigned test(Word mask,Word reject,Word early,unsigned cut,unsigned again){
    Machine os;
    os.chosen=mask;os.reject=reject;os.early=early;os.at=cut;
    Record initial;
    initial.requested=mask;initial.pid.fill(1);initial.born.fill(2);initial.config.fill(3);
    initial.broker=2;initial.launched=42;
    Plan<Machine> first{os,initial};
    try{first.apply(true);}catch(const Interrupted&){}
    unsigned duration=os.tick;
    os.tick=0;os.at=again;
    try{os.recover();}catch(const Interrupted&){}
    os.at=0;os.recover();
    REQUIRE(!os.stopped&&!os.journal.pending&&!(os.commands&~mask));
    Word before=os.starts;
    os.recover();REQUIRE(os.starts==before);
    return cut?os.tick:duration;
}
}
int main(){
    unsigned long long cases=0;
    for(Word mask=1;mask<=all;++mask)
        for(Word reject=0;reject<=all;++reject)
            for(Word early=0;early<=all;++early){
                if((reject|early)&~mask)continue;
                auto end=test(mask,reject,early,0,0);
                ++cases;
                for(unsigned cut=1;cut<=end;++cut){
                    auto length=test(mask,reject,early,cut,0);++cases;
                    for(unsigned again=1;again<=length;++again){
                        test(mask,reject,early,cut,again);++cases;
                    }
                }
            }
    std::cout<<cases<<" simulated service scenarios passed\n";
}
