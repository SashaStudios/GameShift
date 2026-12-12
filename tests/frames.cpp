#include "../src/performance/frames.hpp"
int main(){
    using namespace lab;
    if(analyze({1,2})||analyze(vector<double>(1000,0)))return 1;
    auto s=analyze(vector<double>(1000,10));
    if(!s||s->fps!=100||s->rare!=100||s->low!=100||s->stalls)return 2;
    Series data;
    for(int i=0;i<6;i++){
        stringstream in;
        in<<"Application,ProcessID,SwapChainAddress,MsBetweenPresents\n";
        for(int j=0;j<(i%2?1000:2000);j++)in<<"fixture,8,1,"<<(i%2?20:10)<<"\n";
        if(!data.add(in,i%2,to_string(i)))return 3;
        if(i<5&&data.delta())return 4;
    }
    if(data.delta()!=-50.)return 5;
    data.runs[1][0].seconds=22;
    if(data.delta())return 6;
    istringstream bad("Application,ProcessID,SwapChainAddress,MsBetweenPresents\na,1,1,3\nb,1,1,4\n");
    if(data.add(bad,0,"bad"))return 7;
    data.runs[1][0].seconds=20;
    data.runs[0][0].low=97;
    data.runs[0][1].low=102;
    auto spread=data.range(0,&Sample::low);
    if(spread.minimum!=97||spread.middle!=100||spread.maximum!=102)return 8;
    stringstream duplicate;
    duplicate<<"Application,ProcessID,SwapChainAddress,MsBetweenPresents,MsBetweenPresents\n";
    for(int j=0;j<1000;j++)duplicate<<"fixture,8,1,20,40\n";
    if(data.add(duplicate,0,"duplicate"))return 9;
    data.runs[1]=data.runs[0];
    if(data.delta()!=0.)return 10;
    auto run=*s;run.seconds=60;
    if(data.addLive(0,L"A",run))return 11;
    Series live;
    for(int i=0;i<6;i++)if(!live.addLive(i%2,L"A",run))return 12;
    if(live.delta()!=0||live.addLive(1,L"B",run)||live.addLive(-1,L"A",run))return 13;
    if(live.add(duplicate,1,"unused"))return 14;
    run.seconds=56;
    if(live.addLive(0,L"A",run))return 15;
    run.seconds=60;run.p99=0;
    if(live.addLive(1,L"A",run))return 16;
    if(!columns(string(257,',')).empty()||!columns(string(65537,'X')).empty())return 17;
    if(analyze(vector<double>(1000,1e-310)))return 18;
}
