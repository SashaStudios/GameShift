#include "../src/performance/results.hpp"
#include "../src/network/latency.hpp"
int main(){
    using namespace lab;
    Series data;
    if(!exportRuns(data).empty())return 1;
    Sample r{101.5,9,10,20,80,60,60,4};
    if(!data.addLive(0,L"C:/private/Game.exe",r)||!data.addLive(1,L"C:/private/Game.exe",r))return 2;
    auto csv=exportRuns(data);
    if(!csv.starts_with("\xef\xbb\xbf")||csv.find("private")!=string::npos||
       csv.find("101,500")==string::npos||count(csv.begin(),csv.end(),'\n')!=3)return 3;
    data.runs[0][0].seconds=0;
    if(!exportRuns(data).empty())return 4;
    if(trend({1,2,3},{2,3,4})!=Trend::overlapping||
       trend({1,2,3},{4,5,6})!=Trend::higher||
       trend({4,5,6},{1,2,3})!=Trend::lower)return 5;
    if(latency::describe({-1,-1}))return 6;
    auto net=latency::describe({10,20,-1,100,110});
    if(!net||net->variation!=10||net->median!=60||net->peak!=110)return 7;
    auto sparse=latency::describe({0,-1,2});
    if(!sparse||sparse->variation||sparse->median!=1)return 8;
    data={};data.game="=DANGEROUS";data.runs[1].push_back(r);
    if(exportRuns(data).find(data.game)!=string::npos)return 9;
}
