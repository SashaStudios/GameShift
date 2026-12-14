#pragma once
#include "../core/windows.hpp"
inline optional<unsigned> eventCount(const wchar_t* channel,S filter){
    S q=L"*[System[TimeCreated[timediff(@SystemTime) <= 604800000] and ("+filter+L")]]";
    auto queryHandle=EvtQuery(nullptr,channel,q.c_str(),EvtQueryChannelPath|EvtQueryReverseDirection);
    if(!queryHandle)return {};
    DWORD count=0; bool ok=true;
    while(count<500){
        EVT_HANDLE e[16]; DWORD n=0;
        if(!EvtNext(queryHandle,16,e,1000,0,&n)){ok=GetLastError()==ERROR_NO_MORE_ITEMS;break;}
        count+=n;
        for(DWORD i=0;i<n;i++)EvtClose(e[i]);
    }
    EvtClose(queryHandle);
    if(!ok)return {};
    return min(500u,unsigned(count));
}
struct LogRule { const wchar_t *channel,*filter,*title; };
inline constexpr LogRule logRules[]={
    {L"System",L"Provider[@Name='disk'] and (EventID=7 or EventID=51 or EventID=153)",L"Ошибки диска и повторы операций"},
    {L"System",L"Provider[@Name='Microsoft-Windows-WER-SystemErrorReporting'] and EventID=1001",L"Системные сбои BugCheck"},
    {L"System",L"Provider[@Name='Microsoft-Windows-WHEA-Logger'] and (Level=1 or Level=2 or Level=3)",L"Ошибки и предупреждения WHEA"},
    {L"System",L"Provider[@Name='Display'] and EventID=4101",L"Сброс видеодрайвера"},
    {L"Application",L"Provider[@Name='Application Error'] and EventID=1000",L"Сбои приложений"}
};
inline S doctor(){
    S s=L"События за 7 дней   •   источник Windows\r\n";
    for(auto& rule:logRules){
        auto n=eventCount(rule.channel,rule.filter);
        s+=S(L"\r\n")+rule.title+L"    "+(!n?S(L"н/д"):*n>=500?S(L"500+"):to_wstring(*n));
    }
    s+=L"\r\n\r\n"+memory()+L"\r\n\r\nСопоставьте время сбоя с журналами «Система» и «Приложение». Чтобы получить пояснения и следующие шаги, нажмите «Начать проверку».";
    return s;
}
inline S services(){
    SC_HANDLE scm=OpenSCManagerW(nullptr,nullptr,SC_MANAGER_ENUMERATE_SERVICE);
    if(!scm)return L"Список служб недоступен.";
    Bytes buf(256*1024); DWORD n=0,count=0,resume=0; S s=L"Службы Windows   •   только чтение\r\n";
    for(;;){
        BOOL ok=EnumServicesStatusExW(scm,SC_ENUM_PROCESS_INFO,SERVICE_WIN32,SERVICE_STATE_ALL,buf.data(),DWORD(buf.size()),&n,&count,&resume,nullptr);
        auto err=GetLastError();
        auto rows=reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
        for(DWORD i=0;i<count;i++){
            auto state=rows[i].ServiceStatusProcess.dwCurrentState;
            s+=S(state==SERVICE_RUNNING?L"Работает":state==SERVICE_STOPPED?L"Остановлена":L"Иное состояние")+L"    "+rows[i].lpDisplayName+L"\r\n";
        }
        if(ok)break;
        if(err!=ERROR_MORE_DATA||!count){s+=L"Часть данных недоступна.";break;}
    }
    CloseServiceHandle(scm);return s;
}