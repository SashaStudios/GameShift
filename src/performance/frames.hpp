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
        game=name;sources.insert(source);runs[group].push_back(*result);return true;
    }
    struct Range {double minimum,middle,maximum;};
    Range range(int group,double Sample::*field)const{
        vector<double> v;
        for(const auto& run:runs[group])v.push_back(run.*field);
        if(v.empty())return {};
        auto bounds=minmax_element(v.begin(),v.end());
        return {*bounds.first,median(v),*bounds.second};
    }
    optional<double> delta()const{
        vector<double> values[2];double lo=1e20,hi=0;
        if(runs[0].size()!=runs[1].size()||runs[0].size()<3)return {};
        for(int i=0;i<2;i++)for(auto r:runs[i]){
            lo=min(lo,r.seconds);hi=max(hi,r.seconds);values[i].push_back(r.fps);
        }
        if(hi>lo*1.05)return {};
        return (median(values[1])/median(values[0])-1)*100;
    }
};
}