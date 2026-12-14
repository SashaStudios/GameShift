#pragma once
#include "windows.hpp"

namespace svc {
inline S names(Word mask,bool detail=false){
    S result;
    for(Word i=0;i<count;i++)if(mask&bit(i)){
        if(!result.empty())result+=detail?L"\r\n\r\n":L", ";
        result+=rules[i].key;
        if(detail)result+=S(L"  ·  ")+rules[i].name+L"\r\n"+rules[i].effect;
    }
    return result;
}
struct Guard {
    HANDLE parent,cancel,played;
    SC_HANDLE held[count]{};
    DWORD last=0;
    Guard(HANDLE p,HANDLE c,HANDLE g):parent(p),cancel(c),played(g){}
    Guard(const Guard&)=delete;
    ~Guard(){for(auto h:held)if(h)CloseServiceHandle(h);}
    bool open(Record& r,bool repair){
        Sc scm(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT));if(!scm.h)return false;
        for(Word i=0;i<count;i++)if((repair?r.pending:r.requested)&bit(i)){
            auto h=OpenServiceW(scm.h,rules[i].key,readRights|SERVICE_START|(repair?0:SERVICE_STOP));
            if(!h){if(repair)continue;return false;}
            held[i]=h;
            if(repair)continue;
            auto p=inspect(h,i,true);
            if(!p.ready()||!p.born||!p.config)return false;
            r.config[i]=p.config;r.pid[i]=p.pid;r.born[i]=p.born;
        }
        return true;
    }
    bool match(Word i,const Record& r){
        auto p=inspect(held[i],i,true);
        return p.ready()&&p.config==r.config[i]&&p.pid==r.pid[i]&&p.born==r.born[i];
    }
    bool save(Record& r){
        if(persist(r))return true;
        last=ERROR_WRITE_FAULT;return false;
    }
    Word failure(){return last?last:ERROR_INVALID_STATE;}
    bool cancelled(){
        return WaitForSingleObject(parent,0)!=WAIT_TIMEOUT||WaitForSingleObject(cancel,0)!=WAIT_TIMEOUT;
    }
    // Status reads are bounded. Never kill a service process or change its start mode.
    State observe(Word i,const Record& r){
        if(!held[i]){last=ERROR_ACCESS_DENIED;return State::unknown;}
        auto deadline=GetTickCount64()+30000;
        SERVICE_STATUS_PROCESS status{};
        do{
            if(!query(held[i],status)){last=GetLastError();return State::unknown;}
            if(status.dwCurrentState!=SERVICE_STOP_PENDING&&status.dwCurrentState!=SERVICE_START_PENDING)break;
            if(GetTickCount64()>=deadline){last=ERROR_TIMEOUT;return State::busy;}
            Sleep(160);
        }while(true);
        auto p=inspect(held[i],i,true,true);
        if(!r.config[i]||r.config[i]!=p.config){last=ERROR_INVALID_DATA;return State::unknown;}
        return p.ready()?State::running:p.access==Access::stopped?State::stopped:State::busy;
    }
    Attempt stop(Word i,const Record& r){
        if(!match(i,r)||cancelled()){last=ERROR_CANCELLED;return Attempt::rejected;}
        SERVICE_STATUS status{};
        if(ControlService(held[i],SERVICE_CONTROL_STOP,&status))return Attempt::accepted;
        last=GetLastError();
        if(last==ERROR_SERVICE_REQUEST_TIMEOUT){
            if(observe(i,r)==State::stopped)return Attempt::accepted;
            return Attempt::uncertain;
        }
        return Attempt::rejected;
    }
    bool start(Word i,const Record& r){
        auto state=observe(i,r);
        if(state==State::running)return true;
        if(state!=State::stopped)return false;
        if(StartServiceW(held[i],0,nullptr))return true;
        last=GetLastError();return last==ERROR_SERVICE_ALREADY_RUNNING;
    }
    void wait(){
        HANDLE handles[]={parent,cancel,played};
        auto startTick=GetTickCount64();
        bool seen=false;
        for(;;){
            auto elapsed=GetTickCount64()-startTick;
            if(expired(elapsed,seen))return;
            auto event=WaitForMultipleObjects(seen?2u:3u,handles,FALSE,DWORD((seen?hardLimit:waitGame)-elapsed));
            if(event!=WAIT_OBJECT_0+2)return;
            seen=true;
        }
    }
};
inline S eventName(const S& token,bool played){
    return S(L"Local\\GameShift.Services.")+token+(played?L".Game":L".Undo");
}
struct Request {
    DWORD pid=0;Wide birthTime=0;Word mask=0;S id;
    bool parse(const S& args){
        wistringstream in(args);S verb,extra;
        if(!(in>>verb>>pid>>birthTime>>mask>>id)||(in>>extra)||!pid||!birthTime||
            verb!=L"--service-session"||mask>all||id.size()!=38)return false;
        GUID key{};wchar_t canonical[40]{};
        return SUCCEEDED(CLSIDFromString(id.c_str(),&key))&&StringFromGUID2(key,canonical,40)&&equals(id,canonical);
    }
};
inline Result execute(Guard& os,Word mask,bool ask){
#ifdef GS_SERVICE_FIXTURE
    constexpr auto mutex=L"Local\\GameShiftQaOnly_1_0";
#else
    constexpr auto mutex=L"Global\\SashaStudios.GameShift.Services.1";
    if(!ask||!desktop())return Result::blocked;
#endif
    if(mask>all)return Result::badRequest;
    Handle lock(CreateMutexW(nullptr,FALSE,mutex));
    if(!lock.value||GetLastError()==ERROR_ALREADY_EXISTS)return Result::locked;
    Record old;
    if(!readRecord(old))return Result::unavailable;
    const bool repair=mask==0;
    if(repair&&!old.pending)return Result::restored;
    if(!repair&&old.pending)return Result::repair;
    Record r=repair?old:Record{};
    if(!repair){
        r.requested=mask;r.broker=GetCurrentProcessId();r.launched=birth(GetCurrentProcess());
    }
    if(!os.open(r,repair))return Result::blocked;
    if(ask){
        S prompt=repair?L"Проверить и вернуть в работу службы из незавершённого сеанса?\r\n\r\n":
            L"Остановить выбранные службы для всех пользователей этого компьютера?\r\n\r\n";
        prompt+=names(repair?r.pending:r.requested,!repair);
        if(repair){
            prompt+=L"\r\n\r\nБудут запущены только остановленные службы из этого списка с прежней конфигурацией. Если вы меняли их вручную, сначала проверьте состояние в Windows.";
            if(r.uncertain)prompt+=L"\r\n\r\nНеизвестно, успела ли пройти команда остановки. Подтверждайте только после проверки.";
        }else prompt+=L"\r\n\r\nGameShift запишет исходное состояние и вернёт службы после выхода из игры или закрытия приложения. Без запуска игры возврат через 15 минут. Максимум 4 часа. Тип запуска сохранится.";
        if(MessageBoxW(nullptr,prompt.c_str(),L"GameShift 1.0  ·  Службы Windows",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING|MB_SETFOREGROUND)!=IDYES)return Result::cancelled;
    }
    if(os.cancelled())return Result::cancelled;
    Plan<Guard> plan{os,r};
    return repair?plan.restore(false,true):plan.apply(true);
}
inline Result run(const S& args){
    Request request;
    if(!request.parse(args))return Result::badRequest;
    HANDLE token=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return Result::blocked;
    Handle own(token);DWORD n=0;
    TOKEN_ELEVATION elevation{};
    if(!GetTokenInformation(own.value,TokenElevation,&elevation,sizeof(elevation),&n)||!elevation.TokenIsElevated)return Result::blocked;
    Handle parent(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,request.pid));
    DWORD a=0,b=0;
    if(!parent.value||request.pid==GetCurrentProcessId()||birth(parent.value)!=request.birthTime||
       !ProcessIdToSessionId(request.pid,&a)||!ProcessIdToSessionId(GetCurrentProcessId(),&b)||a!=b||
       !equals(image(parent.value),trace::self()))return Result::badRequest;
    Handle cancel(OpenEventW(SYNCHRONIZE,FALSE,eventName(request.id,false).c_str()));
    Handle game(OpenEventW(SYNCHRONIZE,FALSE,eventName(request.id,true).c_str()));
    if(!cancel.value||!game.value)return Result::blocked;
    Guard os(parent.value,cancel.value,game.value);
#ifdef GS_SERVICE_FIXTURE
    // Non-interactive hosted test, built exclusively with disposable service names.
    return execute(os,request.mask,false);
#else
    return execute(os,request.mask,true);
#endif
}
}
