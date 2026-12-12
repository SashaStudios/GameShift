// Воспроизводимая проверка переносимых расчётов на синтетических данных.
#include "../src/performance/results.hpp"
#include "../src/network/latency.hpp"
#include <random>
#include <iostream>
#include <limits>
int main(int argc, char** argv){
    using namespace lab;
    constexpr size_t maxRows=2000000;
    string header="Application,ProcessID,SwapChainAddress,MsBetweenPresents\r\n";
    string source=header;
    source.reserve(25000000);
    for(size_t i=0;i<maxRows;++i)source+="a,1,1,10\r\n";
    Series data;
    istringstream input(move(source));
    if(!data.add(input,0,"full")||data.runs[0][0].fps!=100||data.runs[0][0].stalls!=0)return 1;
    if(analyze(vector<double>(maxRows+1,12)))return 2;
    mt19937 random(argc > 1 ? stoul(argv[1]) : 278512);
    string tokens="xyz,1234567890\t\n\r\".+-infNaN";
    for(int i=0;i<50000;i++){
        string row;
        int count=int(random()%1024);
        while(count--)row+=tokens[random()%tokens.size()];
        istringstream bad(header+row);
        if(data.add(bad,1,"bad")||data.sources.size()!=1||!data.runs[1].empty())return 3;
    }
    for(int i=0;i<10000;i++){
        vector<double> values(1000);
        for(auto& v:values)v=double(1+random()%5000)/100;
        auto s=analyze(move(values));
        if(!s||!(s->low>=s->rare&&s->fps>=s->low&&s->median<=s->p95&&s->p95<=s->p99))return 4;
        if(i%2==0){
            vector<int> pings{-1,int(random()%300),-1,int(random()%300)};
            auto result=latency::describe(pings);
            if(!result||result->variation)return 5;
        }
    }
    auto original=exportRuns(data);
    if(original.empty()||original.find("100,000")==string::npos)return 6;
    std::cout<<"OK 2000000 frames, 50000 short or malformed inputs, 10000 metric batches, 5000 ping gaps\n";
}
