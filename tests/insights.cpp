#include "../src/diagnostics/insights.hpp"
#include <iostream>
#include <limits>
#include <random>
#define CHECK(c) do{if(!(c)){std::cerr<<"line "<<__LINE__<<" "<<#c;return 1;}}while(false)
int main(){
    using namespace insight;
    Capture c;
    auto r=review(c);
    CHECK(!r.cpu.count&&!r.temp.count&&r.checks.empty()&&r.logTypes==0&&r.title.find(L"часть")!=Text::npos);
    CHECK(!used(0,0)&&!used(5,6)&&used(100,39)==61);
    CHECK(busy(2,8,7,28)==75&&!busy(4,8,2,18)&&!busy(1,8,9,15)&&!busy(1,3,1,3));
    CHECK(logical(L"1,19")&&!logical(L"0,_Total")&&!logical(L"0,")&&!logical(L"x,4")&&!logical(L"0,5,6"));
    CHECK(engine3d(L"pid_60_luid_00_phys_0_eng_2_engtype_3D#1")&&!engine3d(L"engtype_VideoDecode")&&!engine3d(L"1_engtype_3DCopy"));
    Value v;
    thermal(v,0);thermal(v,6553.5);thermal(v,NAN);CHECK(!v);
    thermal(v,42.5);thermal(v,39);CHECK(v==42.5);
    CHECK(isPackage(L"/intelcpu/0/temperature/1",L"CPU Package"));
    CHECK(isPackage(L"/amdcpu/0/temperature/2",L"Core (Tctl/Tdie)"));
    CHECK(!isPackage(L"/amdcpu/0/temperature/2",L"Core (Tctl)"));
    CHECK(!isPackage(L"/amdcpu/0/temperature/2/junk",L"CPU Package"));
    CHECK(!isPackage(L"/amdcpu//temperature/1",L"CPU Package"));
    CHECK(!isPackage(L"/intelcpu/0/power/1",L"CPU Package"));
    CHECK(!isPackage(L"/motherboard/0/temperature/1",L"CPU Package"));
    c.package=65;c.monitor=true;
    CHECK(review(c).cpuTemp==L"65 °C"&&review(c).details.find(L"Libre Hardware Monitor")!=Text::npos);
    CHECK(review(c).details.find(L"\\r")==Text::npos);
    c.package=0;CHECK(review(c).cpuTemp==L"Нет данных");
    c.logs.fill(0);c.cpu.fill(38);c.thread.fill(65);c.memory.fill(66);c.engine.fill(9);c.nvidia.fill(88);
    c.temperature.fill(52);c.nvTemp.fill(72);
    c.hz=59;c.maximum=60;c.battery=false;
    r=review(c);
    CHECK(r.logTypes==5&&r.checks.empty()&&r.gpu.mean==9&&!r.nv&&r.temp.mean==52);
    c.cpu[0]=100;c.engine[0]=100;
    CHECK(review(c).checks.empty());
    c.cpu.fill({});c.engine.fill({});c.memory.fill({});c.temperature.fill({});
    c.fallbackCpu.fill(41);c.fallbackMemory.fill(87);
    r=review(c);CHECK(r.cpuAlt&&r.ramAlt&&r.nv&&r.nvTemp&&r.temp.mean==72);
    c.engine[2]=12; c.engine[3]=20;
    CHECK(review(c).gpu.mean==88);
    c.thread.fill(95);c.thread[0]=0;c.thread[1]=0;c.thread[2]=0;
    r=review(c);CHECK(r.checks.size()==1&&r.thread.sustained());
    c.thread[3]=94.9;CHECK(review(c).checks.empty());
    c.thread.fill(95);c.thread[0]={};c.thread[1]={};c.thread[2]={};
    CHECK(!review(c).thread.enough()&&review(c).checks.empty());
    c.fallbackCpu.fill(90);c.fallbackMemory.fill(90);c.nvidia.fill(95);
    c.maximum=165;c.battery=true;
    r=review(c);CHECK(r.checks.size()==5&&r.title.find(L"памяти")!=Text::npos);
    c.logs[Disk]=510;c.logs[App]=1;c.logs[Hardware]=2;c.logs[Crash]=1;c.logs[Driver]=7;
    r=review(c);CHECK(r.capped&&r.checks.size()==10&&r.records==511&&r.title.find(L"диска")!=Text::npos);
    c.logs[App]={};CHECK(review(c).events==L"Часть данных");
    for(double invalid:{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN(),-1.,100.01}){
        c.cpu.fill(invalid);c.fallbackCpu.fill(invalid);
        CHECK(review(c).cpu.count==0);
    }
    std::mt19937 rng(731);
    for(int k=0;k<10000;k++){
        Trace samples{};int valid=0,high=0;
        for(auto& sample:samples){
            int x=int(rng()%130)-12;
            sample=x;
            if(x>=0&&x<=100){valid++;high+=x>=90;}
        }
        auto row=read(samples,90);
        CHECK(row.count==valid&&row.high==high&&row.sustained()==(valid>=8&&high>=7));
        CHECK(row.mean>=0&&row.mean<=row.maximum);
    }
}
