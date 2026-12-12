#pragma once
#include <cmath>
#include <vector>
#include <optional>
#include <algorithm>
namespace latency {
struct Summary {double median,peak;std::optional<double> variation;};
inline std::optional<Summary> describe(const std::vector<int>& replies){
    std::vector<int> times;
    int previous=-1;
    double sum=0;
    unsigned pairs=0;
    for(int t:replies){
        if(t>=0){
            times.push_back(t);
            if(previous>=0){sum+=std::abs(double(t)-previous);pairs++;}
        }
        previous=t;
    }
    if(times.empty())return {};
    std::sort(times.begin(),times.end());
    auto n=times.size();
    Summary s{(double(times[n/2])+times[(n-1)/2])/2,double(times.back()),{}};
    if(pairs)s.variation=sum/pairs;
    return s;
}
}
