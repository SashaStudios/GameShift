#include "../src/safety/transaction.hpp"
#include <iostream>
#define CHECK(x) if(!(x)){std::cerr<<#x<<" "<<__LINE__;return 1;}
struct Fake {
    int before=32,after=16384,value=32,writes=0;
    bool permit=true,denyRestore=false;
    Phase reject=Phase::idle;
    bool allowed(){return permit;}
    int get(){return value;}
    bool set(int n){writes++; if(n==before&&denyRestore)return false;value=n;return true;}
    bool record(Phase p){return p!=reject;}
};
int main(){
    Fake a; Transaction<Fake> t{a};
    CHECK(!t.start(false)&&!a.writes)
    a.permit=false; CHECK(!t.start(true)&&!a.writes)
    a.permit=true; a.reject=Phase::prepared;
    CHECK(!t.start(true)&&!a.writes)
    a.reject=Phase::active; CHECK(!t.start(true)&&a.value==32&&!t.active)
    a.reject=Phase::idle; CHECK(t.start(true)&&!t.start(true))
    a.value=77; CHECK(!t.restore()&&a.value==77&&t.blocked&&!t.start(true))
    a.value=a.after; a.denyRestore=true; CHECK(!t.restore()&&t.blocked)
    a.denyRestore=false; CHECK(t.restore()&&a.value==32)
    auto n=a.writes; CHECK(t.restore()&&a.writes==n)
    CHECK(t.start(true))
    a.reject=Phase::restored; CHECK(!t.restore()&&a.value==32&&t.blocked)
    a.reject=Phase::idle; CHECK(t.restore()&&!t.blocked)
}