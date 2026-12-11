#include "../src/performance/events.hpp"
int main(){
    capture::Stream s;
    for(auto id:{10,26,42,58})s.network(id,22,12);
    for(auto id:{11,27,43,59})s.network(id,22,20);
    s.network(14,22,10000);
    s.network(42,33,1);
    if(s.bytes[22].rx!=80||s.bytes[22].tx!=48||s.bytes[33].tx!=1)return 1;
    s.begin(1,10,5,1);s.finish(1,0);
    s.begin(1,10,6,0);s.finish(1,1);
    if(!s.chains.empty())return 2;
    for(int i=0;i<=1000;i++){
        s.begin(2,20,10*i,0);s.finish(2,0);
    }
    auto m=s.metrics(1000);
    if(!m||m->fps!=100||s.metrics(0))return 3;
    s.begin(3,30,1234,0);s.finish(3,0);
    if(s.metrics(1000))return 4;
    s.chains.erase(30);s.invalid=true;
    if(s.metrics(1000))return 5;
}