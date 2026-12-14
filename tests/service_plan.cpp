#include "../src/services/plan.hpp"
#include <iostream>
#include <vector>
#include <algorithm>
using namespace svc;
#define CHECK(p) do{if(!(p)){std::cerr<<"line "<<__LINE__<<" "<<#p;return 1;}}while(0)
struct Fake {
    State states[3]={State::running,State::running,State::running};
    Word bad=0,reject=0,unclear=0,failStart=0,failAt=0,writes=0,skip=0;
    bool cancel=false;
    Record disk{};
    std::vector<int> order;
    Word failure(){return 5;}
    bool cancelled(){return cancel;}
    bool save(Record& r){
        if(++writes==failAt)return false;
        r.broker=2;r.launched=3;r.updated=writes;r.check=r.digest();if(!r.valid())std::abort();
        disk=r;return true;
    }
    bool match(Word i,const Record&){return !(bad&bit(i))&&states[i]==State::running;}
    Attempt stop(Word i,const Record&){
        if(!(disk.pending&bit(i))||disk.step!=Step::prepared)std::abort();
        if(reject&bit(i))return Attempt::rejected;
        order.push_back(int(i)+1);states[i]=State::stopped;
        return (unclear&bit(i))?Attempt::uncertain:Attempt::accepted;
    }
    State observe(Word i,const Record&){return states[i];}
    bool start(Word i,const Record&){
        if(failStart&bit(i))return false;
        order.push_back(-int(i)-1);states[i]=State::running;return true;
    }
    void wait(){
        if(skip&1)states[0]=State::running;
        if(skip&2)states[1]=State::busy;
        if(skip&4)states[2]=State::unknown;
    }
};
Record sample(Word n=7){Record r;r.requested=n;r.pid.fill(12);r.born.fill(3);r.config.fill(7);return r;}
int main(){
    using Ops=Plan<Fake>;
    CHECK(!expired(waitGame-1,false)&&expired(waitGame,false)&&!expired(waitGame,true)&&expired(hardLimit,true));
    for(unsigned n=0;n<256;n++){
        Fake os;Ops plan{os,sample(n)};
        CHECK(plan.apply(false)==Result::cancelled&&os.order.empty());
        auto result=plan.apply(true);
        if(n==0||n>7){CHECK(result==Result::blocked&&os.writes==0);continue;}
        CHECK(result==Result::restored&&os.disk.valid()&&!os.disk.pending);
        auto copy=os.order;std::reverse(copy.begin(),copy.end());
        for(size_t j=0;j<copy.size();j++)CHECK(copy[j]==-os.order[j]&&(n&bit(unsigned(std::abs(copy[j])-1))));
        auto old=os.order;CHECK(plan.restore()==Result::restored&&old==os.order);
        auto invalid=os.disk;invalid.applied=0;CHECK(!invalid.valid());
    }
    for(Word n:{1u,2u,4u}){
        Fake os;os.bad=n;Ops p{os,sample()};
        CHECK(p.apply(true)==Result::blocked&&os.order.empty());
        os.bad=0;os.reject=n;CHECK(p.apply(true)==Result::failed&&os.disk.pending==0);
        CHECK(std::count(os.states,os.states+3,State::running)==3);
        Fake f;f.failStart=n;Ops q{f,sample()};CHECK(q.apply(true)==Result::repair&&f.disk.pending==n);
        f.failStart=0;CHECK(q.restore()==Result::restored);
        Fake u;u.unclear=n;Ops k{u,sample()};CHECK(k.apply(true)==Result::repair&&u.disk.pending==n);
        CHECK(k.restore(false,true)==Result::restored);
    }
    for(Word n=1;n<17;n++){
        Fake f;f.failAt=n;Ops p{f,sample()};p.apply(true);
        CHECK(std::count(f.states,f.states+3,State::running)==3);
    }
    Fake changed;changed.skip=7;Ops x{changed,sample()};
    CHECK(x.apply(true)==Result::repair&&changed.disk.pending==6&&changed.order.size()==3);
    Fake cancelled;cancelled.cancel=true;Ops c{cancelled,sample()};CHECK(c.apply(true)==Result::cancelled&&cancelled.order.empty());
    std::cout<<"Selection, refusal, crash windows, external changes and reverse rollback OK\n";
}
