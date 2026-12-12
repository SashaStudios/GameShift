#pragma once
#include "../core/windows.hpp"
#include "../safety/transaction.hpp"
struct SelfPriority {
    const DWORD before=NORMAL_PRIORITY_CLASS,after=BELOW_NORMAL_PRIORITY_CLASS;
    fs::path file=home()/L"session.log";
    string log;
    bool valid=false;
    DWORD pid=GetCurrentProcessId();
    uint64_t id=birth(GetCurrentProcess());
    static uint32_t hash(const string& s){
        uint32_t v=2166136261u;
        for(unsigned char c:s)v=(v^c)*16777619u;
        return v;
    }
    bool allowed(){return valid&&id&&get()==before;}
    DWORD get(){return GetPriorityClass(GetCurrentProcess());}
    bool set(DWORD v){return valid&&(v==before||v==after)&&get()==(v==before?after:before)&&SetPriorityClass(GetCurrentProcess(),v);}
    bool record(Phase phase){
        auto current=readFile(file);
        if(!valid||!current||*current!=log)return false;
        string next=log;
        if(next.size()>65536)next.erase(0,next.find('\n',32768)+1);
        auto now=timeNow();
        string date;
        for(auto c:now){
            if(c>127)return false;
            date+=static_cast<char>(c);
        }
        string row="1 "+to_string(pid)+" "+to_string(id)+" self 32 16384 "+to_string(int(phase))+" "+date;
        next+=row+" "+to_string(hash(row))+"\n";
        if(!saveFile(file,next)||readFile(file)!=next)return false;
        log=next; return true;
    }
    bool open(){
        if(!file.is_absolute())return false;
        error_code ec;
        if(!fs::exists(file,ec))return valid=!ec&&saveFile(file,"");
        auto data=readFile(file);
        if(!data||(!data->empty()&&data->back()!='\n'))return false;
        log=*data; istringstream lines(log); string line;
        int phase=0; DWORD prev=0; uint64_t stamp=0;
        while(getline(lines,line)){
            auto at=line.rfind(' '); if(at==string::npos||line.substr(at+1)!=to_string(hash(line.substr(0,at))))return false;
            istringstream in(line); string ver,action; int x,y;
            if(!(in>>ver>>prev>>stamp>>action>>x>>y>>phase)||ver!="1"||!prev||!stamp||action!="self"||x!=32||y!=16384||phase<1||phase>6)return false;
        }
        if(phase>0&&phase<5){
            HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,prev);
            if(!h&&GetLastError()!=ERROR_INVALID_PARAMETER)return false;
            if(h){
                auto t=birth(h); bool gone=t&&((t!=stamp)||WaitForSingleObject(h,0)==WAIT_OBJECT_0);
                CloseHandle(h); if(!gone)return false;
            }
            valid=true;
            auto newPid=pid; auto newId=id; pid=prev; id=stamp;
            valid=record(Phase::expired); pid=newPid; id=newId;
        }else valid=true;
        return valid;
    }
    S history(){
        if(!valid)return L"Не удалось подтвердить журнал. Оптимизация заблокирована.";
        S out;
        const wchar_t* labels[]={L"",L"План записан",L"Приоритет снижен",L"Конфликт",L"Сбой отката",L"Восстановлено",L"Процесс завершён или действие пропущено"};
        istringstream lines(log); string line;
        while(getline(lines,line)){
            istringstream in(line); string a,b,c,d,e,f,date,time; int phase;
            if(in>>a>>b>>c>>d>>e>>f>>phase>>date>>time)
                out+=S(date.begin(),date.end())+L"   "+S(time.begin(),time.end())+L"    GameShift    "+labels[phase]+L"\r\n";
        }
        return out.empty()?L"Изменений пока не было.":out;
    }
};