// Only the hosted test target contains the following two temporary service names.
// This program never controls any Windows service installed by the OS.
#define GS_SERVICE_FIXTURE
#include "../src/services/client.hpp"
#include <iostream>
using namespace svc;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<" "<<#x<<" win32="<<GetLastError()<<"\n";return 1;}}while(false)
HANDLE finishEvent=nullptr;
void WINAPI serviceControl(DWORD cmd){if(cmd==SERVICE_CONTROL_STOP)SetEvent(finishEvent);}
void WINAPI fixtureMain(DWORD,wchar_t**){
    Handle event(CreateEventW(nullptr,TRUE,FALSE,nullptr));finishEvent=event.value;
    auto h=RegisterServiceCtrlHandlerW(rules[0].key,serviceControl);
    if(!event.value||!h)return;
    SERVICE_STATUS state{};state.dwServiceType=SERVICE_WIN32_OWN_PROCESS;
    state.dwCurrentState=SERVICE_RUNNING;state.dwControlsAccepted=SERVICE_ACCEPT_STOP;
    if(!SetServiceStatus(h,&state))return;
    WaitForSingleObject(event.value,90000);
    state.dwControlsAccepted=0;state.dwCurrentState=SERVICE_STOPPED;
    SetServiceStatus(h,&state);
}
struct Fixture {
    SC_HANDLE h=nullptr;
    ~Fixture(){
        if(!h)return;
        SERVICE_STATUS status{};
        ControlService(h,SERVICE_CONTROL_STOP,&status);
        DeleteService(h);CloseServiceHandle(h);
    }
    bool wait(DWORD state){
        SERVICE_STATUS_PROCESS now{};
        for(int i=0;i<100;i++){if(query(h,now)&&now.dwCurrentState==state)return true;Sleep(100);}
        return false;
    }
    bool create(SC_HANDLE scm,Word n,const wchar_t* dependencies=nullptr){
        S cmd=L"\""+trace::self()+L"\" --fixture";
        h=CreateServiceW(scm,rules[n].key,rules[n].key,readRights|SERVICE_START|SERVICE_STOP|DELETE,
            SERVICE_WIN32_OWN_PROCESS,SERVICE_DEMAND_START,SERVICE_ERROR_NORMAL,cmd.c_str(),nullptr,nullptr,
            dependencies,L"NT AUTHORITY\\LocalService",nullptr);
        return h!=nullptr;
    }
};
int wmain(int argc,wchar_t** args){
    if(argc==2&&S(args[1])==L"--fixture"){
        SERVICE_TABLE_ENTRYW table[]={{const_cast<wchar_t*>(rules[0].key),fixtureMain},{nullptr,nullptr}};
        return StartServiceCtrlDispatcherW(table)?0:1;
    }

    wchar_t env[50]{};
    CHECK(GetEnvironmentVariableW(L"RUNNER_ENVIRONMENT",env,50)&&S(env)==L"github-hosted");
    CHECK(GetEnvironmentVariableW(L"GITHUB_ACTIONS",env,50)&&S(env)==L"true");
    if(argc==6&&S(args[1])==L"--service-session"){
        S line=args[1];
        for(int i=2;i<argc;++i)line+=S(L" ")+args[i];
        return int(svc::run(line));
    }
    CHECK(argc==1);
    wchar_t systemDir[MAX_PATH]{};
    CHECK(GetSystemDirectoryW(systemDir,MAX_PATH));
    CHECK(trustedFile(S(systemDir)+L"\\kernel32.dll"));
    CHECK(!trustedFile(trace::self()));
    Request req;
    CHECK(!req.parse(L"--service-session 1 1 8 {00000000-0000-0000-0000-000000000001}"));
    CHECK(!req.parse(L"--service-session 1 1 1 arbitrary"));
    CHECK(!req.parse(L"--service-session 1 1 1 {00000000-0000-0000-0000-000000000001} extra"));
    CHECK(req.parse(L"--service-session 1 1 1 {00000000-0000-0000-0000-000000000001}"));
    Sc scm(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT|SC_MANAGER_CREATE_SERVICE));
    CHECK(scm.h);
    Fixture mainService;
    CHECK(mainService.create(scm.h,0));
    CHECK(preview()[0].access==Access::stopped);
    CHECK(StartServiceW(mainService.h,0,nullptr)&&mainService.wait(SERVICE_RUNNING));
    {
        Fixture dep;CHECK(dep.create(scm.h,1,L"GameShiftQaOnly_1_0\0"));
        CHECK(preview()[0].access==Access::dependent);
    }
    for(int i=0;i<30&&!preview()[0].ready();i++)Sleep(100);
    CHECK(preview()[0].ready());
    Record previous;
    CHECK(readRecord(previous)&&!previous.pending);
    for(int round=0;round<3;round++){
        Handle owner(CreateEventW(nullptr,TRUE,FALSE,nullptr));
        Handle undo(CreateEventW(nullptr,TRUE,FALSE,nullptr));
        Handle game(CreateEventW(nullptr,TRUE,TRUE,nullptr));
        CHECK(owner.value&&undo.value&&game.value);
        Guard g(owner.value,undo.value,game.value);
        auto job=async(launch::async,[&](){return execute(g,1,false);});
        Record r;
        bool active=false;
        for(int i=0;i<120;i++){
            if(job.wait_for(chrono::milliseconds(80))==future_status::ready)break;
            if(readRecord(r)&&r.step==Step::holding&&r.pending==1){active=true;break;}
        }
        if(active)active=mainService.wait(SERVICE_STOPPED);
        if(active&&round==2)active=StartServiceW(mainService.h,0,nullptr)&&mainService.wait(SERVICE_RUNNING);
        SetEvent(round==1?owner.value:undo.value);
        auto outcome=job.get();
        if(!active||outcome!=Result::restored)std::cerr<<"outcome="<<Word(outcome)<<" error="<<g.last<<"\n";
        CHECK(active&&outcome==Result::restored&&mainService.wait(SERVICE_RUNNING));
        CHECK(readRecord(r)&&r.valid()&&r.step==Step::done&&r.pending==0&&r.applied==1);
        CHECK(preview()[0].config==r.config[0]);
    }
    // Launch the real client and child process with the isolated SCM target.
    CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    Client client;
    client.refresh();
    CHECK(!client.selected&&client.canPick(0)&&!client.canPick(2));
    client.toggle(2);CHECK(!client.selected);
    client.toggle(0);CHECK(client.selected==1);
    CHECK(client.launch(nullptr,false,false));
    for(int i=0;i<200&&client.active()&&!client.holding();++i){Sleep(75);client.poll();}
    if(!client.holding())std::wcerr<<client.message<<L" step="<<Word(client.record.step)<<L"\n";
    CHECK(client.holding()&&!client.selected&&!client.canPick(0));
    CHECK(mainService.wait(SERVICE_STOPPED));
    CHECK(client.status(0)==L"На паузе");
    client.track(false);CHECK(!client.seen&&!client.closing);
    client.track(true);CHECK(client.seen&&!client.closing);
    client.track(false);CHECK(client.closing);
    for(int i=0;i<200&&client.active();++i){Sleep(75);client.poll();}
    CHECK(!client.active()&&!client.warning&&!client.blocked());
    CHECK(client.record.step==Step::done&&mainService.wait(SERVICE_RUNNING));
    CoUninitialize();
    RegDeleteKeyW(root(),subkey);
    std::cout<<"SCM fixture: stop, dependency rejection, manual restore, owner loss, already running OK\n";
}
