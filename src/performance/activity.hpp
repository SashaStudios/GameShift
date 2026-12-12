#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>
namespace activity {
struct Point {
    std::uint64_t born, cpu, read, written, time;
};
using Snapshot=std::map<std::uint32_t,Point>;
struct Row {
    std::uint32_t pid;
    double cpu, read, written;
};
inline std::vector<Row> compare(const Snapshot& first,const Snapshot& last,unsigned processors){
    std::vector<Row> rows;
    if(!processors)return rows;
    for(const auto& [pid,b]:last){
        auto it=first.find(pid);
        if(it==first.end())continue;
        auto& a=it->second;
        if(!a.born||a.born!=b.born||a.time>=b.time||a.cpu>b.cpu||
           a.read>b.read||a.written>b.written)continue;
        double seconds=(b.time-a.time)/1000.;
        double cpu=(b.cpu-a.cpu)/(100000.*seconds*processors);
        if(cpu>100.)continue;
        double divisor=seconds*1048576.;
        rows.push_back({pid,cpu,(b.read-a.read)/divisor,(b.written-a.written)/divisor});
    }
    std::sort(rows.begin(),rows.end(),[](const Row& a,const Row& b){
        if(a.cpu!=b.cpu)return a.cpu>b.cpu;
        return a.read+a.written>b.read+b.written;
    });
    return rows;
}
}
