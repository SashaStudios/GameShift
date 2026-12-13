#include "../src/performance/html.hpp"
#include <iostream>
#define CHECK(x) if(!(x)){std::cerr<<"line "<<__LINE__<<" "<<#x;return 1;}
int main(){
    using namespace lab;
    using State=Series::State;
    Series s;
    CHECK(s.state()==State::empty&&!snapshot(s,true).compared)
    CHECK(durationText({60.38,60.4,60.41})==L"60,4 с")
    CHECK(durationText({60.,60.4,60.5})==L"60,0 – 60,5 с")
    auto a=Sample{100,10,12,16,80,65,60,0};
    auto b=Sample{120,8,10,18,70,50,60,2};
    for(int i=0;i<3;i++){
        CHECK(s.addLive(0,L"C:/Private/Game.exe",a))
        if(!i)CHECK(s.state()==State::insufficient)
        CHECK(s.addLive(1,L"C:/Private/Game.exe",b))
    }
    CHECK(!snapshot(s,false).compared&&htmlReport(s,false).empty())
    auto v=snapshot(s,true);
    CHECK(v.compared&&v.rows[0].direction==1&&v.rows[1].direction==-1)
    CHECK(v.rows[3].direction==1&&v.rows[5].direction==-1)
    CHECK(!v.rows[6].percent&&v.rows[6].direction==-1)
    CHECK(guidance(v).find(L"просадки")!=wstring::npos)
    auto html=htmlReport(s,true);
    CHECK(html.find("Private")==string::npos&&html.find("20,000 %")!=string::npos&&html.find("из нуля")!=string::npos)
    CHECK(html.find("Проверьте просадки")!=string::npos&&html.find("Учебные данные")==string::npos)
    CHECK(s.addLive(1,L"C:/Private/Game.exe",a)&&s.state()==State::unequal)
    CHECK(htmlReport(s,true).empty()&&!s.removeRun(1,5)&&s.removeRun(1,3))
    s.runs[1][0].seconds=63;
    CHECK(snapshot(s,true).compared)
    s.runs[1][1].seconds=57;
    CHECK(s.state()==State::duration&&!s.delta()&&htmlReport(s,true).empty())
    s.runs[1]=s.runs[0];
    v=snapshot(s,true);
    CHECK(v.rows[6].percent==0&&v.rows[0].direction==0)
    CHECK(constantPair(v.rows[0])&&htmlReport(s,true).find("Ровно")!=string::npos)
    s.runs[1][0].fps=110;
    CHECK(!constantPair(snapshot(s,true).rows[0])&&htmlReport(s,true).find("Разброс")!=string::npos)
    CHECK(snapshot(s,true).rows[0].direction==0)
    s.runs[1][2].fps=NAN;
    CHECK(s.state()==State::invalid&&!snapshot(s,true).compared)
    s={};
    const auto csv=[](){
        stringstream f;f<<"Application,ProcessID,SwapChainAddress,MsBetweenPresents\n";
        for(int i=0;i<1000;i++)f<<"<script>,21,1,12\n";
        return f;
    };
    for(int i=0;i<6;i++){auto f=csv();CHECK(s.add(f,i%2,to_string(i)))}
    CHECK(htmlReport(s,true).find("<script>")==string::npos)
    CHECK(!s.removeRun(-1,0)&&!s.removeRun(0,3)&&s.removeRun(0,1))
    CHECK(s.sources.count("2")==0&&s.sources.count("4")==1)
    auto f=csv();CHECK(s.add(f,0,"2")&&s.state()==State::ready)
    for(int j=0;j<2;j++)while(!s.runs[j].empty()){CHECK(s.removeRun(j,0))}
    CHECK(s.game.empty()&&s.sources.empty()&&s.addLive(0,L"game",a))
    CHECK(s.removeRun(0,0)&&s.livePath.empty())
}
