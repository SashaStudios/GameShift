#pragma once
#include "session.hpp"
#include "trace.hpp"
#include "../profiles/games.hpp"

namespace worker {
using trace::Handle;
inline S pathOf(HANDLE h){
    wchar_t p[32768]{};DWORD n=DWORD(size(p));
    return QueryFullProcessImageNameW(h,0,p,&n)?S(p,n):S{};
}
inline S supported(unsigned kind){
#ifdef GS_RECOVERY_TEST
    return kind==1?trace::self():S{};
#else
    wchar_t root[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_PROGRAM_FILES,nullptr,SHGFP_TYPE_CURRENT,root)))return {};
    if(kind==1)return S(root)+L"\\7-Zip\\7zG.exe";
    if(kind==2)return S(root)+L"\\HandBrake\\HandBrake.Worker.exe";
    return {};
#endif
}
inline bool sameUser(HANDLE process){
    HANDLE raw=nullptr;
    if(!OpenProcessToken(process,TOKEN_QUERY,&raw))return false;
    Handle token(raw);
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw))return false;
    Handle selfToken(raw);
    alignas(TOKEN_USER) BYTE a[512]{},b[512]{};
    DWORD n=0;
    TOKEN_ELEVATION elevation{};
#ifndef GS_RECOVERY_TEST
    for(auto h:{token.value,selfToken.value})
        if(!GetTokenInformation(h,TokenElevation,&elevation,sizeof(elevation),&n)||elevation.TokenIsElevated)return false;
#else
    (void)elevation;
#endif
    return GetTokenInformation(token.value,TokenUser,a,sizeof(a),&n)&&
           GetTokenInformation(selfToken.value,TokenUser,b,sizeof(b),&n)&&
           EqualSid(reinterpret_cast<TOKEN_USER*>(a)->User.Sid,reinterpret_cast<TOKEN_USER*>(b)->User.Sid);
}
struct Target {
    DWORD pid=0;
    uint64_t stamp=0;
    unsigned kind=0;
    bool matches(HANDLE h)const{
        DWORD mine=0,theirs=0;BOOL critical=TRUE;
        auto path=supported(kind);
        return pid&&stamp&&!path.empty()&&h&&GetProcessId(h)==pid&&birth(h)==stamp&&
            ProcessIdToSessionId(pid,&theirs)&&ProcessIdToSessionId(GetCurrentProcessId(),&mine)&&mine==theirs&&
            WaitForSingleObject(h,0)==WAIT_TIMEOUT&&IsProcessCritical(h,&critical)&&!critical&&
            sameUser(h)&&!_wcsicmp(pathOf(h).c_str(),path.c_str());
    }
    HANDLE open()const{
        return OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_SET_INFORMATION,FALSE,pid);
    }
    bool background()const{
#ifdef GS_RECOVERY_TEST
        return true;
#else
        DWORD active=0;GetWindowThreadProcessId(GetForegroundWindow(),&active);
        return active&&active!=pid;
#endif
    }
};
inline fs::path journal(){
#ifdef GS_RECOVERY_TEST
    wchar_t dir[32768]{};
    auto len=GetEnvironmentVariableW(L"GS_TEST_DIR",dir,DWORD(size(dir)));
    if(!len||len>=size(dir))return {};
    return fs::path(dir)/L"worker.log";
#else
    return home()/L"worker.log";
#endif
}
struct Entry {
    Target target;
    Phase phase=Phase::idle;
    string key;
    string bytes;
    uint64_t changed=0;
    bool load(){
        error_code ec;
        if(!journal().is_absolute())return false;
        if(!fs::exists(journal(),ec))return !ec;
        auto data=readFile(journal(),512);
        if(!data)return false;
        bytes=*data;
        auto at=bytes.rfind(' ');
        if(at==string::npos||bytes.substr(at+1)!=to_string(SelfPriority::hash(bytes.substr(0,at))))return false;
        istringstream in(bytes.substr(0,at));string version,extra;int value=0;
        if(!(in>>version>>key>>target.kind>>target.pid>>target.stamp>>value>>changed)||in>>extra||
           version!="v2-normal-below"||key.size()!=38||!changed||!target.pid||!target.stamp||
           supported(target.kind).empty()||value<1||value>6)return false;
        phase=Phase(value);return true;
    }
    bool update(Phase next){
        if(!bytes.empty()&&readFile(journal(),512)!=bytes)return false;
        FILETIME time{};GetSystemTimeAsFileTime(&time);changed=ticks(time);
        ostringstream out;
        out<<"v2-normal-below "<<key<<" "<<target.kind<<" "<<target.pid<<" "<<target.stamp<<" "<<int(next)<<" "<<changed;
        auto body=out.str();
        auto data=body+" "+to_string(SelfPriority::hash(body));
        if(!saveFile(journal(),data)||readFile(journal(),512)!=data)return false;
        bytes=data;phase=next;return true;
    }
    bool settled()const{return phase==Phase::idle||phase==Phase::restored||phase==Phase::expired;}
    // На старте только сверяем состояние. Не применяем изменения по данным с диска.
    bool inspect(){
        if(!load())return false;
        if(settled())return true;
        Handle h(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,target.pid));
        if(!h.value)return GetLastError()==ERROR_INVALID_PARAMETER&&update(Phase::expired);
        auto id=birth(h.value);
        if((id&&id!=target.stamp)||WaitForSingleObject(h.value,0)==WAIT_OBJECT_0)return update(Phase::expired);
        return target.matches(h.value)&&GetPriorityClass(h.value)==NORMAL_PRIORITY_CLASS&&update(Phase::restored);
    }
};
struct Adapter {
    Entry& entry;
    HANDLE process;
    const DWORD before=NORMAL_PRIORITY_CLASS,after=BELOW_NORMAL_PRIORITY_CLASS;
    bool allowed(){return entry.target.matches(process)&&entry.target.background();}
    DWORD get(){return GetPriorityClass(process);}
    bool set(DWORD value){
        if(value!=before&&value!=after)return false;
        if(value==after&&!allowed())return false;
        return get()==(value==before?after:before)&&SetPriorityClass(process,value);
    }
    bool record(Phase phase){return entry.update(phase);}
};
inline bool restore(Entry& e,HANDLE h){
    if(WaitForSingleObject(h,0)==WAIT_OBJECT_0)return e.update(Phase::expired);
    Adapter a{e,h};Transaction<Adapter> tx{a,true};
    return tx.restore();
}
inline bool parentIs(DWORD pid){
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    if(snapshot.value==INVALID_HANDLE_VALUE)return false;
    PROCESSENTRY32W row{sizeof(row)};
    if(Process32FirstW(snapshot.value,&row))do{
        if(row.th32ProcessID==GetCurrentProcessId())return row.th32ParentProcessID==pid;
    }while(Process32NextW(snapshot.value,&row));
    return false;
}
inline string asciiGuid(const S& key){
    if(key.size()!=38)return {};
    string result;
    for(auto c:key){
        if(c>127)return {};
        result.push_back(static_cast<char>(c));
    }
    return result;
}
inline int guard(S args){
    S mode,key,extra;DWORD pid=0;uint64_t stamp=0;
    wistringstream in(args);GUID id{};
    if(!(in>>mode>>pid>>stamp>>key)||in>>extra||mode!=L"--restore-worker"||
       key.size()!=38||FAILED(CLSIDFromString(key.c_str(),&id))||!stamp||!parentIs(pid))return 1;
    Handle parent(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
    if(!parent.value||birth(parent.value)!=stamp||pathOf(parent.value)!=trace::self()||!sameUser(parent.value))return 2;
    Entry e;
    if(!e.load()||e.phase!=Phase::prepared||e.key!=asciiGuid(key))return 3;
    Handle target(e.target.open());
    if(!e.target.matches(target.value)||GetPriorityClass(target.value)!=NORMAL_PRIORITY_CLASS)return 4;
    S name=L"Local\\GameShift-Worker-"+key;
    Handle ready(OpenEventW(EVENT_MODIFY_STATE,FALSE,(name+L"-ready").c_str()));
    Handle done(OpenEventW(SYNCHRONIZE,FALSE,(name+L"-done").c_str()));
    if(!ready.value||!done.value||!SetEvent(ready.value))return 5;
    HANDLE waits[]={done.value,parent.value,target.value};
    auto rc=WaitForMultipleObjects(3,waits,FALSE,INFINITE);
    if(rc==WAIT_OBJECT_0||rc==WAIT_OBJECT_0+2)return 0;
    if(rc!=WAIT_OBJECT_0+1)return 6;
    Entry current;
    if(!current.load()||current.key!=e.key||current.target.pid!=e.target.pid||
       current.target.stamp!=e.target.stamp||current.target.kind!=e.target.kind)return 7;
    if(current.settled())return 0;
    if(current.phase!=Phase::active&&current.phase!=Phase::prepared)return 8;
    return restore(current,target.value)?0:9;
}
}

namespace worker {
struct Session {
    Entry entry;
    HANDLE process{},child{},done{};
    bool blocked=false;
    Session()=default;
    Session(const Session&)=delete;
    ~Session(){if(process)stop();}
    bool active()const{return process!=nullptr;}
    bool inspect(){
        if(active())return false;
        entry={};blocked=!entry.inspect();return !blocked;
    }
    void release(){
        if(done)SetEvent(done);
        if(child)WaitForSingleObject(child,1500);
        for(auto h:{child,done,process})if(h)CloseHandle(h);
        child=done=process=nullptr;
    }
    bool stop(){
        if(!active())return !blocked;
        blocked=!restore(entry,process);
        release();return !blocked;
    }
    bool healthy()const{
        return active()&&WaitForSingleObject(child,0)==WAIT_TIMEOUT&&
            WaitForSingleObject(process,0)==WAIT_TIMEOUT&&GetPriorityClass(process)==BELOW_NORMAL_PRIORITY_CLASS;
    }
    bool arm(S key){
        S name=L"Local\\GameShift-Worker-"+key;
        Handle ready(CreateEventW(nullptr,TRUE,FALSE,(name+L"-ready").c_str()));
        if(!ready.value||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        done=CreateEventW(nullptr,TRUE,FALSE,(name+L"-done").c_str());
        if(!done||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        auto exe=trace::self();
        S cmd=L"\""+exe+L"\" --restore-worker "+to_wstring(GetCurrentProcessId())+L" "+
              to_wstring(birth(GetCurrentProcess()))+L" "+key;
        STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
        if(exe.empty()||!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                                        nullptr,nullptr,&si,&pi))return false;
        CloseHandle(pi.hThread);child=pi.hProcess;
        HANDLE waits[]={ready.value,child};
        return WaitForMultipleObjects(2,waits,FALSE,5000)==WAIT_OBJECT_0;
    }
    bool start(Target target,bool consent){
        if(!consent||active()||blocked||!inspect())return false;
        GUID id{};wchar_t key[40]{};
        if(FAILED(CoCreateGuid(&id))||StringFromGUID2(id,key,40)!=39)return false;
        process=target.open();
        if(!process)return false;
        entry.target=target;entry.key=asciiGuid(key);
        Adapter a{entry,process};
        if(!a.allowed()||a.get()!=a.before){release();return false;}
        if(!a.record(Phase::prepared)){blocked=true;release();return false;}
        if(!arm(key)||WaitForSingleObject(child,0)!=WAIT_TIMEOUT||!a.allowed()||a.get()!=a.before){
            blocked=!entry.update(Phase::expired);release();return false;
        }
        if(!a.set(a.after)){
            blocked=!entry.update(Phase::expired);release();return false;
        }
        if(a.get()!=a.after||!a.record(Phase::active)||!healthy()){stop();return false;}
        return true;
    }
    S status()const{
        S id=entry.target.pid?L"   PID "+to_wstring(entry.target.pid):L"";
        FILETIME time{DWORD(entry.changed),DWORD(entry.changed>>32)},local{};
        SYSTEMTIME t{};
        if(entry.changed&&FileTimeToLocalFileTime(&time,&local)&&FileTimeToSystemTime(&local,&t)){
            wchar_t stamp[48]{};
            swprintf_s(stamp,L"   %02u.%02u.%04u %02u:%02u:%02u",t.wDay,t.wMonth,t.wYear,t.wHour,t.wMinute,t.wSecond);
            id+=stamp;
        }
        if(blocked)return L"Фоновая задача"+id+L"   •   откат не подтверждён. Проверьте приоритет вручную. Новые изменения заблокированы.";
        if(active())return L"Снижен приоритет "+fs::path(supported(entry.target.kind)).filename().wstring()+id;
        if(entry.phase==Phase::restored)return L"Обычный приоритет подтверждён"+id;
        if(entry.phase==Phase::expired)return L"Фоновая операция завершена или пропущена"+id;
        return L"Фоновая задача не выбрана.";
    }
};
}
