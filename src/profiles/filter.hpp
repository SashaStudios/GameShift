#pragma once
#include "games.hpp"

namespace profiles {
// Indices always refer to the saved list, even when the view is filtered.
inline vector<size_t> matches(const Settings& prefs,const S& query){
    vector<size_t> out;
    for(size_t i=0;i<prefs.games.size();++i){
        const auto& path=prefs.games[i];
        if(query.empty()||FindStringOrdinal(FIND_FROMSTART,path.c_str(),-1,query.c_str(),-1,TRUE)>=0)
            out.push_back(i);
    }
    return out;
}
inline uint64_t running(const Settings& prefs,const vector<Proc>& processes){
    uint64_t result=0;
    for(size_t i=0;i<prefs.games.size()&&i<64;++i)
        for(const auto& p:processes)
            if(p.stamp&&CompareStringOrdinal(prefs.games[i].c_str(),-1,p.path.c_str(),-1,TRUE)==CSTR_EQUAL){
                result|=1ull<<i;break;
            }
    return result;
}
}
