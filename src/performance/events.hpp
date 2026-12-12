#pragma once
#include "frames.hpp"
#include <cstdint>
#include <map>
#include <utility>
namespace capture {
struct Volume { uint64_t rx=0,tx=0; };
struct Stream {
    std::map<uint32_t,Volume> bytes;
    std::map<uint32_t,std::pair<uint64_t,int64_t>> pending;
    std::map<uint64_t,std::vector<int64_t>> chains;
    bool invalid=false;
    size_t accepted=0;
    void network(unsigned event,uint32_t pid,uint32_t length){
        if(invalid||!pid||!length)return;
        if(bytes.size()>=65536&&!bytes.contains(pid)){invalid=true;return;}
        switch(event){
        case 10:case 26:case 42:case 58:bytes[pid].tx+=length;break;
        case 11:case 27:case 43:case 59:bytes[pid].rx+=length;break;
        }
    }
    void begin(uint32_t thread,uint64_t chain,int64_t tick,uint32_t flags){
        if(invalid)return;
        pending.erase(thread);
        if(pending.size()>=8192){invalid=true;return;}
        if(chain&&!(flags&1))pending.emplace(thread,std::pair{chain,tick});
    }
    void finish(uint32_t thread,uint32_t result){
        if(invalid)return;
        auto it=pending.find(thread);
        if(it==pending.end())return;
        auto [chain,tick]=it->second;pending.erase(it);
        if(result)return;
        if((chains.size()>=64&&!chains.contains(chain))||accepted>=200000){invalid=true;return;}
        chains[chain].push_back(tick);++accepted;
    }
    std::optional<lab::Sample> metrics(double frequency)const{
        if(invalid||chains.size()!=1||!std::isfinite(frequency)||frequency<=0)return {};
        auto& stamps=chains.begin()->second;
        std::vector<double> intervals;
        for(size_t i=1;i<stamps.size();i++){
            if(stamps[i-1]<0||stamps[i]<=stamps[i-1])return {};
            intervals.push_back(1000.*double(stamps[i]-stamps[i-1])/frequency);
        }
        return lab::analyze(std::move(intervals));
    }
};
}