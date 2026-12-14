#pragma once
#include "../core/windows.hpp"
struct Settings {
    bool dark=true,automatic=false;
    vector<S> games;
    uint64_t manual=0;
    bool excluded(size_t i)const{return i>=64||(manual&(1ull<<i))!=0;}
    void eraseGame(size_t i){
        if(i>=games.size()||i>=64)return;
        auto low=(1ull<<i)-1;
        manual=(manual&low)|((manual>>1)&~low);
        games.erase(games.begin()+i);
    }
    fs::path path=home()/L"settings.json";
    string json()const{
        ostringstream s; s<<"{\"dark\":"<<dark<<",\"auto\":"<<automatic;
        if(manual)s<<",\"manual\":"<<manual;
        s<<",\"games\":[";
        for(size_t i=0;i<games.size();i++){
            s<<(i?",\"":"\"");
            for(wchar_t c:games[i])s<<"\\u"<<hex<<setw(4)<<setfill('0')<<unsigned(c);
            s<<"\"";
        }
        return s.str()+"]}";
    }
    bool load(){
        error_code ec;
        if(!fs::exists(path,ec))return !ec;
        auto data=readFile(path); if(!data)return false;
        Settings tmp;tmp.path=path;
        istringstream in(*data); string prefix; getline(in,prefix,'[');
        tmp.dark=prefix.find("\"dark\":1")!=string::npos;
        tmp.automatic=prefix.find("\"auto\":1")!=string::npos;
        auto pos=prefix.find("\"manual\":");
        if(pos!=string::npos){
            istringstream mask(prefix.substr(pos+9));
            if(!(mask>>tmp.manual))return false;
        }
        while(in.peek()=='"'){
            in.get(); S game;
            while(in.peek()=='\\'){
                in.get(); if(in.get()!='u')return false;
                unsigned v=0;
                for(int j=0;j<4;j++){
                    int c=in.get(); if(c<0||!isxdigit(c))return false;
                    v=v*16+(c<='9'?c-'0':tolower(c)-'a'+10);
                }
                if(v<32)return false;
                game+=wchar_t(v);
            }
            if(in.get()!='"'||!fs::path(game).is_absolute()||tmp.games.size()>=64)return false;
            tmp.games.push_back(game);
            if(in.peek()==',')in.get();
        }
        if(tmp.games.size()<64&&(tmp.manual>>tmp.games.size()))return false;
        if(tmp.json()!=*data)return false;
        *this=tmp;return true;
    }
};
struct Proc {DWORD pid,parent; S name,path; uint64_t stamp,ram;};
inline vector<Proc> processes(const Settings* filter=nullptr){
    vector<S> names;
    if(filter){
        for(auto& path:filter->games)names.push_back(fs::path(path).filename().wstring());
        if(names.empty())return {};
    }
    vector<Proc> list;
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snap==INVALID_HANDLE_VALUE)return list;
    PROCESSENTRY32W e{sizeof(e)};
    if(Process32FirstW(snap,&e))do{
        if(filter&&none_of(names.begin(),names.end(),[&](const S& name){
            return CompareStringOrdinal(name.c_str(),-1,e.szExeFile,-1,TRUE)==CSTR_EQUAL;
        }))continue;
        HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,e.th32ProcessID);
        if(!h)continue;
        wchar_t buf[4096]; DWORD n=size(buf); auto t=birth(h);
        PROCESS_MEMORY_COUNTERS pm{sizeof(pm)};
        if(!filter)GetProcessMemoryInfo(h,&pm,sizeof(pm));
        if(t&&QueryFullProcessImageNameW(h,0,buf,&n))
            list.push_back({e.th32ProcessID,e.th32ParentProcessID,e.szExeFile,S(buf,n),t,pm.WorkingSetSize});
        CloseHandle(h);
    }while(Process32NextW(snap,&e));
    CloseHandle(snap); return list;
}
inline S detect(const Settings& settings,const vector<Proc>& list,bool automaticOnly=false){
    S result;
    for(auto& p:list)for(size_t i=0;i<settings.games.size();i++){
        if(automaticOnly&&settings.excluded(i))continue;
        auto& path=settings.games[i];
        if(CompareStringOrdinal(path.c_str(),-1,p.path.c_str(),-1,TRUE)==CSTR_EQUAL){
            if(!result.empty())result+=L", ";
            result+=p.name+L" ("+num(p.pid)+L")";
            break;
        }
    }
    return result;
}
inline S background(){
    auto list=processes();
    sort(list.begin(),list.end(),[](auto& a,auto& b){return a.ram>b.ram;});
    S s=L"Рабочий набор   •   PID / родитель   •   приложение\r\n";
    for(auto& p:list)s+=(p.ram?num(p.ram/1048576.)+L" МиБ":L"н/д")+L"      "+num(p.pid)+L" / "+num(p.parent)+L"      "+p.name+L"\r\n";
    return s;
}