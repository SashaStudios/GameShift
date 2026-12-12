#include "../src/performance/activity.hpp"
int main(){
    using namespace activity;
    Snapshot before{{1,{10,0,32,0,1000}},{2,{11,0,0,0,1200}}};
    Snapshot after{{1,{10,10000000,2097184,1048576,3000}},{2,{11,20000000,0,0,3200}}};
    auto rows=compare(before,after,4);
    if(rows.size()!=2||rows[0].pid!=2||rows[1].cpu!=12.5||
       rows[1].read!=1||rows[1].written!=.5)return 1;
    if(!compare(before,after,0).empty())return 2;
    after[1].born++;
    after[2].time=1200;
    if(!compare(before,after,4).empty())return 3;
    after[1].born--;after[1].read=31;
    after[2].time=2200;after[2].cpu=90000000;
    if(!compare(before,after,4).empty())return 4;
    if(!compare({},after,4).empty())return 5;
}
