#pragma once
#include "../core/windows.hpp"
#include <evntrace.h>
#include <evntcons.h>
namespace trace {
inline constexpr GUID dxgi{0xca11c036,0x0102,0x4a2d,{0xa6,0xad,0xf0,0x3c,0xfe,0xd5,0xd3,0xc9}};
inline constexpr GUID net{0x7dd42a49,0x5329,0x4832,{0x8d,0xfd,0x43,0xd9,0x79,0x15,0x3a,0x88}};
struct Handle {
    HANDLE value{};
    Handle(HANDLE h):value(h){}
    Handle(const Handle&)=delete;
    ~Handle(){if(value)CloseHandle(value);}
};
struct Properties {
    EVENT_TRACE_PROPERTIES p{};
    wchar_t room[256]{};
    Properties(){
        p.Wnode.BufferSize=sizeof(*this);
        p.Wnode.Flags=WNODE_FLAG_TRACED_GUID;
        p.Wnode.ClientContext=1;
        p.BufferSize=64;p.MinimumBuffers=4;p.MaximumBuffers=32;
        p.LogFileMode=EVENT_TRACE_REAL_TIME_MODE|EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
        p.FlushTimer=1;p.LoggerNameOffset=sizeof(EVENT_TRACE_PROPERTIES);
    }
};
inline S self(){
    wchar_t path[32768]{};auto n=GetModuleFileNameW(nullptr,path,DWORD(size(path)));
    return n&&n<size(path)?path:L"";
}
// Собственный процесс без повышения прав. Командная строка не содержит пути к игре.
inline int guard(S args){
    DWORD pid=0;uint64_t stamp=0;S id,kind,extra;
    wistringstream in(args);
    if(!(in>>kind>>pid>>stamp>>id)||(in>>extra)||!stamp||!pid||
       (kind!=L"--frames"&&kind!=L"--traffic")||id.size()!=38)return ERROR_INVALID_PARAMETER;
    GUID token{};
    if(FAILED(CLSIDFromString(id.c_str(),&token)))return ERROR_INVALID_PARAMETER;
    Handle parent(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
    wchar_t path[32768];DWORD n=DWORD(size(path));
    if(!parent.value||birth(parent.value)!=stamp||!QueryFullProcessImageNameW(parent.value,0,path,&n)||self()!=path)return ERROR_ACCESS_DENIED;
    S name=L"GameShift-"+id;
    Handle ready(OpenEventW(EVENT_MODIFY_STATE,FALSE,(L"Local\\"+name+L"-ready").c_str()));
    Handle done(OpenEventW(SYNCHRONIZE,FALSE,(L"Local\\"+name+L"-done").c_str()));
    if(!ready.value||!done.value)return ERROR_INVALID_HANDLE;
    Properties props;
    TRACEHANDLE session=0;
    ULONG err=StartTraceW(&session,name.c_str(),&props.p);
    if(err)return int(err);
    bool gaming=kind==L"--frames";
    err=EnableTraceEx2(session,gaming?&dxgi:&net,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_VERBOSE,gaming?2ull:0ull,0,3000,nullptr);
    if(!err){
        HANDLE handles[]={parent.value,done.value};
        if(!SetEvent(ready.value))err=GetLastError();
        else if(WaitForMultipleObjects(2,handles,FALSE,gaming?75000:20000)!=WAIT_OBJECT_0+1)err=ERROR_CANCELLED;
    }
    Properties end;
    ULONG stop=ControlTraceW(session,nullptr,&end.p,EVENT_TRACE_CONTROL_STOP);
    if(stop)return int(stop);
    if(end.p.EventsLost||end.p.RealTimeBuffersLost)return ERROR_INVALID_DATA;
    return int(err);
}
struct Controller {
    S name;
    HANDLE child{},ready{},done{};
    bool ended=false;
    DWORD finish(){
        if(!child||ended)return ERROR_INVALID_HANDLE;
        SetEvent(done);ended=true;
        if(WaitForSingleObject(child,6000)!=WAIT_OBJECT_0)return ERROR_TIMEOUT;
        DWORD code=0;return GetExitCodeProcess(child,&code)?code:ERROR_GEN_FAILURE;
    }
    ~Controller(){
        if(child&&!ended)finish();
        for(auto h:{child,ready,done})if(h)CloseHandle(h);
    }
    DWORD start(bool gaming){
        GUID token{};wchar_t id[40]{};
        if(FAILED(CoCreateGuid(&token))||!StringFromGUID2(token,id,40))return ERROR_INVALID_DATA;
        name=S(L"GameShift-")+id;
        ready=CreateEventW(nullptr,TRUE,FALSE,(L"Local\\"+name+L"-ready").c_str());
        done=CreateEventW(nullptr,TRUE,FALSE,(L"Local\\"+name+L"-done").c_str());
        if(!ready||!done)return ERROR_INVALID_HANDLE;
        auto exe=self();if(exe.empty())return ERROR_PATH_NOT_FOUND;
        auto cmd=L"\""+exe+(gaming?L"\" --frames ":L"\" --traffic ")+to_wstring(GetCurrentProcessId())+L" "+to_wstring(birth(GetCurrentProcess()))+L" "+id;
        STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi))return GetLastError();
        CloseHandle(pi.hThread);child=pi.hProcess;
        HANDLE handles[]={ready,child};
        auto rc=WaitForMultipleObjects(2,handles,FALSE,6000);
        if(rc==WAIT_OBJECT_0)return 0;
        auto code=finish();return code?code:ERROR_TIMEOUT;
    }
};
}