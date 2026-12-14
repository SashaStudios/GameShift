#include "../src/diagnostics/scan.hpp"
#include "../src/profiles/filter.hpp"
#include "../src/performance/import.hpp"
#include "../src/bios/advisor.hpp"
#include "../src/recovery/session.hpp"
#include "../src/feedback/report.hpp"
#include "../src/services/windows.hpp"
#include <iostream>
#define VERIFY(x) if(!(x)){std::cerr<<#x<<" "<<__LINE__;return 1;}
int main(){
    {
        S exe=L"%SystemRoot%\\System32\\SearchIndexer.exe /Embedding",user=L"LocalSystem",path,dll;
        QUERY_SERVICE_CONFIGW c{};
        c.dwServiceType=SERVICE_WIN32_OWN_PROCESS;c.lpServiceStartName=user.data();c.lpBinaryPathName=exe.data();
        VERIFY(svc::configIdentity(0,c,path,dll))
        VERIFY(!svc::configIdentity(1,c,path,dll))
        S extra=exe+L" /other";c.lpBinaryPathName=extra.data();
        VERIFY(!svc::configIdentity(0,c,path,dll))
        S unknown=L"C:\\Other\\SearchIndexer.exe /Embedding";c.lpBinaryPathName=unknown.data();
        VERIFY(!svc::configIdentity(0,c,path,dll))
        VERIFY(!svc::configIdentity(svc::count,c,path,dll))
    }
    {
        using Adapter=insight::DisplaySensors;
        insight::Value measured;
        Adapter::collect(nullptr,1,measured);
        VERIFY(!measured)
        Adapter::collect([](Adapter::Query* request)->LONG{
            auto* perf=static_cast<Adapter::Perf*>(request->data);
            perf->decicelsius=614;
            return request->type==62&&request->size==64&&perf->index==0?0:-1;
        },1,measured);
        VERIFY(measured==61.4)
        Adapter::collect([](Adapter::Query* request)->LONG{
            static_cast<Adapter::Perf*>(request->data)->decicelsius=940;
            return -1;
        },2,measured);
        VERIFY(measured==61.4)
        Adapter::collect([](Adapter::Query* request)->LONG{
            static_cast<Adapter::Perf*>(request->data)->decicelsius=0xFFFFFFFFu;
            return 0;
        },3,measured);
        VERIFY(measured==61.4)
        insight::Nvidia provider(false);
        insight::Value usage,heat;
        provider.measure(usage,heat);
        VERIFY(!usage&&!heat)
        provider.cards[0]=&provider;
        provider.utilization=[](void*,insight::Nvidia::Usage* u){u->gpu=82;return 0;};
        provider.temperature=[](void*,insight::Nvidia::Temp* t){t->value=55;return t->version==(12u|(1u<<24))?0:2;};
        provider.measure(usage,heat);
        VERIFY(usage==82&&heat==55)
        provider.temperature=[](void*,insight::Nvidia::Temp*){return 3;};
        provider.oldTemperature=[](void*,unsigned,unsigned* t){*t=63;return 0;};
        provider.utilization=[](void*,insight::Nvidia::Usage* u){u->gpu=100;return 3;};
        usage.reset();heat.reset();provider.measure(usage,heat);
        VERIFY(!usage&&heat==63)
        provider.oldTemperature=[](void*,unsigned,unsigned* t){*t=65535;return 0;};
        heat.reset();provider.measure(usage,heat);
        VERIFY(!usage&&!heat)
        Settings sample;sample.games={L"C:/Игры/Тест.exe"};
        Proc app{1,0,L"Тест.exe",sample.games[0],15,0};
        auto changed=app;changed.stamp=16;
        VERIFY(insight::sameGame({app},{app},sample))
        VERIFY(!insight::sameGame({app},{changed},sample))
        VERIFY(!insight::sameGame({app},{},sample))
    }
    auto dir=fs::temp_directory_path()/(L"GameShift-Test-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
    VERIFY(fs::create_directory(dir))
    auto first=dir/L"Первый замер.csv",second=dir/L"Второй замер.csv",badSample=dir/L"broken.csv";
    auto record=[](int pid){
        string text="Application,ProcessID,SwapChainAddress,MsBetweenPresents\r\n";
        for(int i=0;i<1000;++i)text+="fixture,"+to_string(pid)+",1,10\r\n";
        return text;
    };
    VERIFY(saveFile(first,record(1))&&saveFile(second,record(2))&&saveFile(badSample,"broken"))
    lab::Series clean;
    auto copy=clean;
    VERIFY(!lab::importCsv({first,badSample},0,copy).empty()&&clean.runs[0].empty())
    copy=clean;
    VERIFY(!lab::importCsv({first,first},0,copy).empty())
    copy=clean;
    VERIFY(lab::importCsv({first,second},0,copy).empty()&&copy.runs[0].size()==2)
    VERIFY(!lab::importCsv({first},1,copy).empty()&&copy.runs[1].empty())
    VERIFY(copy.removeRun(0,0)&&lab::importCsv({first},1,copy).empty())
    VERIFY(!lab::importCsv(vector<fs::path>(33,first),0,copy).empty())
    VERIFY(readFile(first)==record(1)&&readFile(second)==record(2))
    fs::remove(first);fs::remove(second);fs::remove(badSample);
    Settings a;a.path=dir/L"test.json";a.games={L"C:\\Игры\\game.exe",L"D:\\Games\\game.exe"};
    a.automatic=true;
    VERIFY(saveFile(a.path,a.json()))
    Settings b;b.path=a.path;
    VERIFY(b.load()&&a.json()==b.json())
    VERIFY(detect(b,{{12,1,L"game",L"E:\\other\\game.exe",11,20}}).empty())
    VERIFY(detect(b,{{12,1,L"game",a.games[0],11,20},{13,1,L"game",a.games[1],15,20}})==L"game (12), game (13)")
    VERIFY(profiles::matches(b,L"").size()==2)
    VERIFY(profiles::matches(b,L"GAME.EXE").size()==2)
    VERIFY(profiles::matches(b,L"игРЫ")==vector<size_t>{0})
    VERIFY(profiles::matches(b,L"D:\\games")==vector<size_t>{1})
    VERIFY(profiles::matches(b,L"unmatched").empty())
    VERIFY(profiles::running(b,{{12,1,L"game",a.games[1],15,20}})==2)
    VERIFY(profiles::running(b,{{12,1,L"game",a.games[1],0,20}})==0)
    VERIFY(profiles::running(b,{{12,1,L"game",L"E:\\other\\game.exe",15,20}})==0)
    b.manual=1;
    VERIFY(saveFile(b.path,b.json())&&b.load()&&b.manual==1)
    VERIFY(detect(b,{{12,1,L"game",a.games[0],11,20},{13,1,L"game",a.games[1],15,20}},true)==L"game (13)")
    b.eraseGame(0);
    VERIFY(b.manual==0&&b.games.size()==1&&b.games.front()==a.games.back())
    b.manual=2;
    VERIFY(saveFile(b.path,b.json())&&!b.load())
    b.games.resize(64,a.games.front());b.manual=1ull<<63;
    b.games[63]=L"D:\\Library\\Target.exe";
    VERIFY(profiles::matches(b,L"target")==vector<size_t>{63})
    VERIFY(profiles::running(b,{{1,0,L"Target",b.games[63],1,0}})==(1ull<<63))
    b.eraseGame(62);
    VERIFY(profiles::matches(b,L"target")==vector<size_t>{62})
    VERIFY(b.manual==(1ull<<62))
    Settings live;wchar_t path[4096]{};
    VERIFY(GetModuleFileNameW(nullptr,path,DWORD(size(path))))
    live.games={path};
    VERIFY(!detect(live,processes(&live)).empty())
    VERIFY(saveFile(a.path,"{broken")&&!a.load())
    advisor::Rule r{L"A",L"B",L"C",L"D",L"fixture",L"menu",L"test",L"if",L"risk",L"https://example.invalid",L"test"};
    VERIFY(advisor::lookup({r},L"A",L"B",L"C",L"E").find(L"fixture")==S::npos)
    VERIFY(advisor::lookup({r},L"A",L"B",L"C",L"D").find(L"fixture")!=S::npos)
    VERIFY(report(false,false).find(a.games.front())==S::npos)
    SelfPriority p;p.file=dir/L"test.log";VERIFY(p.open())
    Transaction<SelfPriority> tx{p};
    // Runner может передать процессу нестандартный приоритет.
    const DWORD original=p.get();
    VERIFY(original!=0)
    struct Cleanup {
        DWORD initial;
        ~Cleanup(){SetPriorityClass(GetCurrentProcess(),initial);}
    } cleanup{original};
    if(original!=p.before){
        VERIFY(!tx.start(true)&&p.get()==original&&!tx.active)
    }
    VERIFY(SetPriorityClass(GetCurrentProcess(),p.before))
    VERIFY(p.get()==p.before)
    VERIFY(tx.start(true)&&p.get()==p.after)
    VERIFY(tx.restore()&&p.get()==p.before)
    VERIFY(SetPriorityClass(GetCurrentProcess(),original)&&p.get()==original)
    SelfPriority again;again.file=p.file;VERIFY(again.open())
    VERIFY(saveFile(p.file,"incomplete"))
    SelfPriority bad;bad.file=p.file;VERIFY(!bad.open()&&!bad.allowed())
    fs::remove(p.file);fs::remove(a.path);fs::remove(dir);
}