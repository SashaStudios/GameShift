#pragma once
#include <vector>
#include <string>
#include <numeric>
#include <algorithm>
#include <optional>
#include <sstream>
#include <cmath>
#include <set>
#include <charconv>
namespace lab {
using namespace std;
struct Sample {double fps,median,p95,p99,low,rare,seconds;size_t stalls;};
inline double median(vector<double> v){
    sort(v.begin(),v.end());return (v[v.size()/2]+v[(v.size()-1)/2])/2;
}
inline optional<Sample> analyze(vector<double> ms){
    if(ms.size()<1000||ms.size()>2000000)return {};
    for(double v:ms)if(!isfinite(v)||v<=0||v>60000)return {};
    sort(ms.begin(),ms.end());
    double sec=accumulate(ms.begin(),ms.end(),0.)/1000,mid=(ms[ms.size()/2]+ms[(ms.size()-1)/2])/2;
    auto tail=[&](size_t scale){
        auto n=(ms.size()+scale-1)/scale;
        return 1000.*n/accumulate(ms.end()-n,ms.end(),0.);
    };
    if(!isfinite(ms.size()/sec)||!isfinite(tail(100))||!isfinite(tail(1000)))return {};
    return Sample{ms.size()/sec,mid,ms[size_t(ceil(ms.size()*.95))-1],ms[size_t(ceil(ms.size()*.99))-1],
        tail(100),tail(1000),sec,size_t(ms.end()-upper_bound(ms.begin(),ms.end(),max(50.,3*mid)))};
}
inline vector<string> columns(string line){
    if(line.size()>65536)return {};
    if(!line.empty()&&line.back()=='\r')line.pop_back();
    vector<string> out(1);bool quoted=false;
    for(char c:line){
        if(c=='"')quoted=!quoted;
        else if(c==','&&!quoted){if(out.size()>=256)return {};out.emplace_back();}
        else out.back()+=c;
    }
    if(quoted)return {};
    return out;
}
struct Series {
    string game;
    vector<Sample> runs[2];
    set<string> sources;
    vector<string> runSources[2];
    wstring livePath;
    bool addLive(int group,const wstring& path,Sample sample){
        if(group<0||group>1||path.empty()||!game.empty()||
           (!livePath.empty()&&livePath!=path)||!isfinite(sample.seconds)||
           sample.seconds<57||sample.seconds>63)return false;
        for(double value:{sample.fps,sample.median,sample.p95,sample.p99,sample.low,sample.rare})
            if(!isfinite(value)||value<=0)return false;
        livePath=path;
        runs[group].push_back(sample);
        return true;
    }
    bool add(istream& stream,int group,string source){
        if(!livePath.empty()||group<0||group>1||sources.count(source))return false;
        string row; if(!getline(stream,row))return false;
        if(row.starts_with("\xef\xbb\xbf"))row.erase(0,3);
        auto h=columns(row);
        auto index=[&](string name){return size_t(find(h.begin(),h.end(),name)-h.begin());};
        size_t app=index("Application"),pid=index("ProcessID"),swap=index("SwapChainAddress"),frame=index("MsBetweenPresents");
        if(max({app,pid,swap,frame})>=h.size())return false;
        for(auto indexValue:{app,pid,swap,frame})
            if(count(h.begin(),h.end(),h[indexValue])!=1)return false;
        string name,process,chain; vector<double> ms;
        while(getline(stream,row)){
            auto fields=columns(row);
            if(fields.size()!=h.size()||fields[app].empty()||fields[pid].empty()||fields[swap].empty())return false;
            if(name.empty()){name=fields[app];process=fields[pid];chain=fields[swap];}
            if(name!=fields[app]||process!=fields[pid]||chain!=fields[swap])return false;
            double v=0; auto& x=fields[frame];auto end=x.data()+x.size();
            auto res=from_chars(x.data(),end,v);
            if(res.ec!=errc{}||res.ptr!=end||ms.size()>=2000000)return false;
            ms.push_back(v);
        }
        auto result=analyze(move(ms));
        if(!stream.eof()||!result||(!game.empty()&&name!=game))return false;
        game=name;sources.insert(source);runSources[group].push_back(source);
        runs[group].push_back(*result);return true;
    }
    bool removeRun(int group,size_t index){
        if(group<0||group>1||index>=runs[group].size())return false;
        if(livePath.empty()){
            if(runSources[group].size()!=runs[group].size())return false;
            sources.erase(runSources[group][index]);
            runSources[group].erase(runSources[group].begin()+index);
        }
        runs[group].erase(runs[group].begin()+index);
        if(runs[0].empty()&&runs[1].empty())*this={};
        return true;
    }
    struct Range {double minimum,middle,maximum;};
    Range range(int group,double Sample::*field)const{
        vector<double> v;
        for(const auto& run:runs[group])v.push_back(run.*field);
        if(v.empty())return {};
        auto bounds=minmax_element(v.begin(),v.end());
        return {*bounds.first,median(v),*bounds.second};
    }
    enum class State { empty, insufficient, unequal, duration, invalid, ready };
    State state()const{
        if(runs[0].empty()&&runs[1].empty())return State::empty;
        double lo=INFINITY,hi=0;
        for(const auto& group:runs)for(const auto& r:group){
            for(double v:{r.seconds,r.fps,r.low,r.rare,r.median,r.p95,r.p99})
                if(!isfinite(v)||v<=0)return State::invalid;
            lo=min(lo,r.seconds);hi=max(hi,r.seconds);
        }
        if(hi>lo*1.05)return State::duration;
        if(runs[0].size()<3||runs[1].size()<3)return State::insufficient;
        if(runs[0].size()!=runs[1].size())return State::unequal;
        return State::ready;
    }
    optional<double> delta()const{
        if(state()!=State::ready)return {};
        double d=(range(1,&Sample::fps).middle/range(0,&Sample::fps).middle-1)*100;
        if(!isfinite(d))return {};
        return d;
    }
};
}
