#include "../src/profiles/filter.hpp"
#include "../src/bios/advisor.hpp"
#include "../src/recovery/session.hpp"
#include "../src/feedback/report.hpp"
#include <iostream>
#define VERIFY(x) if(!(x)){std::cerr<<#x<<" "<<__LINE__;return 1;}
int main(){
    auto dir=fs::temp_directory_path()/(L"GameShift-Test-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
    VERIFY(fs::create_directory(dir))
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