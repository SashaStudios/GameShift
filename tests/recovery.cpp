#define GS_RECOVERY_TEST
#include "../src/recovery/worker.hpp"
#include <iostream>
#define CHECK(x) do{if(!(x)){std::cerr<<#x<<" line "<<__LINE__<<" error "<<GetLastError();return 1;}}while(false)
int wmain(int argc,wchar_t** argv){
    if(argc>1){
        S args;
        for(int i=1;i<argc;++i)args+=S(argv[i])+L" ";
        if(S(argv[1])==L"--restore-worker")return worker::guard(args);
        if(argc!=4||S(argv[1])!=L"--owner")return 2;
        worker::Session controller;
        worker::Target t{wcstoul(argv[2],nullptr,10),wcstoull(argv[3],nullptr,10),1};
        CHECK(controller.start(t,true));
        // Завершение только этого процесса без вызова деструктора Session.
        ExitProcess(0);
    }
    auto current=GetCurrentProcess();
    DWORD original=GetPriorityClass(current);
    CHECK(original&&SetPriorityClass(current,NORMAL_PRIORITY_CLASS));
    struct Cleanup{DWORD value;~Cleanup(){SetPriorityClass(GetCurrentProcess(),value);}} cleanup{original};
    auto folder=fs::temp_directory_path()/(L"GameShift-recovery-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
    CHECK(fs::create_directory(folder)&&SetEnvironmentVariableW(L"GS_TEST_DIR",folder.c_str()));
    auto file=worker::journal();
    CHECK(!fs::exists(file));
    worker::Target target{GetCurrentProcessId(),birth(current),1};
    worker::Session action;
    CHECK(!action.start(target,false));
    auto wrong=target;wrong.stamp++;
    CHECK(!action.start(wrong,true));
    wrong=target;wrong.kind=4;
    CHECK(!action.start(wrong,true));
    CHECK(action.start(target,true)&&action.healthy());
    CHECK(action.stop()&&action.stop()&&GetPriorityClass(current)==NORMAL_PRIORITY_CLASS);
    CHECK(action.start(target,true));
    CHECK(SetPriorityClass(current,IDLE_PRIORITY_CLASS));
    CHECK(!action.stop()&&action.blocked&&GetPriorityClass(current)==IDLE_PRIORITY_CLASS);
    CHECK(!action.inspect());
    CHECK(SetPriorityClass(current,NORMAL_PRIORITY_CLASS)&&action.inspect());
    for(int cycle=0;cycle<10;++cycle){
    auto exe=trace::self();
    S cmd=L"\""+exe+L"\" --owner "+to_wstring(target.pid)+L" "+to_wstring(target.stamp);
    STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
    CHECK(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi));
    CloseHandle(pi.hThread);trace::Handle owner(pi.hProcess);
    DWORD code=1;
    CHECK(WaitForSingleObject(owner.value,12000)==WAIT_OBJECT_0&&GetExitCodeProcess(owner.value,&code)&&code==0);
    bool recovered=false;
    for(int i=0;i<100;i++){
        worker::Entry e;
        if(e.load()&&e.phase==Phase::restored&&GetPriorityClass(current)==NORMAL_PRIORITY_CLASS){recovered=true;break;}
        Sleep(50);
    }
    CHECK(recovered);
    }
    CHECK(saveFile(file,"bad")&&!action.inspect()&&!action.start(target,true));
    CHECK(GetPriorityClass(current)==NORMAL_PRIORITY_CLASS);
    fs::remove(file);fs::remove(folder);
}
