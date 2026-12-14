#pragma once
#include "events.hpp"
#include "gpu.hpp"
#include "sensors.hpp"
#include "../profiles/games.hpp"
#include <thread>
namespace insight {
struct Counters {
    PDH_HQUERY query{};
    PDH_HCOUNTER cores{},gpu{};
    bool previous=false;
    Counters(){
        if(PdhOpenQueryW(nullptr,0,&query))return;
        if(PdhAddEnglishCounterW(query,L"\\Processor Information(*)\\% Processor Time",0,&cores))cores=nullptr;
        if(PdhAddEnglishCounterW(query,L"\\GPU Engine(*)\\Utilization Percentage",0,&gpu))gpu=nullptr;
        previous=PdhCollectQueryData(query)==ERROR_SUCCESS;
    }
    template<class F> static void each(PDH_HCOUNTER counter,F record){
        DWORD bytes=0,n=0;
        if(!counter||PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&n,nullptr)!=PDH_MORE_DATA||
           bytes<sizeof(PDH_FMT_COUNTERVALUE_ITEM_W)||bytes>32*1024*1024)return;
        Bytes storage(bytes);
        auto rows=reinterpret_cast<PPDH_FMT_COUNTERVALUE_ITEM_W>(storage.data());
        if(PdhGetFormattedCounterArrayW(counter,PDH_FMT_DOUBLE,&bytes,&n,rows)||n>storage.size()/sizeof(*rows))return;
        for(DWORD i=0;i<n;++i){
            const auto& v=rows[i].FmtValue;
            if(v.CStatus<=1&&percent(v.doubleValue)&&rows[i].szName)record(rows[i].szName,v.doubleValue);
        }
    }
    void measure(Capture& c,int i){
        bool ok=query&&PdhCollectQueryData(query)==ERROR_SUCCESS;
        bool ready=previous&&ok;previous=ok;if(!ready)return;
        each(cores,[&](const S& name,double v){
            if(name==L"_Total")c.fallbackCpu[i]=v;
            else if(logical(name))peak(c.thread[i],v);
        });
        each(gpu,[&](const S& name,double v){if(engine3d(name))peak(c.engine[i],v);});
    }
    Counters(const Counters&)=delete;
    ~Counters(){if(query)PdhCloseQuery(query);}
};
struct Times {uint64_t idle=0,total=0;};
inline optional<Times> processor(){
    FILETIME a{},b{},c{};
    if(GetActiveProcessorGroupCount()!=1||!GetSystemTimes(&a,&b,&c))return {};
    return Times{ticks(a),ticks(b)+ticks(c)};
}
inline void displayMode(Capture& c){
    DEVMODEW now{};now.dmSize=sizeof(now);
    if(!EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&now)||now.dmDisplayFrequency<=1)return;
    c.hz=now.dmDisplayFrequency;
    if(now.dmDisplayFlags&DM_INTERLACED)return;
    DEVMODEW mode{};mode.dmSize=sizeof(mode);
    for(DWORD i=0;i<8192&&EnumDisplaySettingsW(nullptr,i,&mode);++i)
        if(mode.dmPelsWidth==now.dmPelsWidth&&mode.dmPelsHeight==now.dmPelsHeight&&
           mode.dmBitsPerPel==now.dmBitsPerPel&&!(mode.dmDisplayFlags&DM_INTERLACED)&&
           mode.dmDisplayOrientation==now.dmDisplayOrientation&&mode.dmDisplayFrequency>1)
            c.maximum=max(c.maximum,unsigned(mode.dmDisplayFrequency));
}
inline bool sameGame(const vector<Proc>& first,const vector<Proc>& last,const Settings& prefs){
    for(const auto& a:first)if(a.stamp&&a.pid&&!detect(prefs,{a}).empty())
        for(const auto& b:last)if(a.stamp==b.stamp&&a.pid==b.pid&&a.path==b.path)return true;
    return false;
}
struct Progress {
    atomic_bool stop{false};
    atomic_int samples{0};
    void start(){stop=false;samples=0;}
};
inline optional<Review> inspect(const Settings& prefs,Progress& progress){
    Capture c;
    auto first=processes(&prefs);
    {
        DisplaySensors sensors;
        c.hasNvidia=sensors.nvidia;
        Nvidia nv(sensors.nvidia);
        Counters counters;
        auto before=processor();
        for(int i=0;i<intervals;i++){
            for(int j=0;j<20&&!progress.stop;++j)this_thread::sleep_for(chrono::milliseconds(50));
            if(progress.stop)return {};
            auto after=processor();
            if(before&&after)c.cpu[i]=busy(before->idle,before->total,after->idle,after->total);
            before=after;
            MEMORYSTATUSEX mem{sizeof(mem)};
            if(GlobalMemoryStatusEx(&mem))c.memory[i]=used(mem.ullTotalPhys,mem.ullAvailPhys);
            PERFORMANCE_INFORMATION info{sizeof(info)};
            if(GetPerformanceInfo(&info,sizeof(info)))c.fallbackMemory[i]=used(info.PhysicalTotal,info.PhysicalAvailable);
            counters.measure(c,i);
            sensors.measure(c.temperature[i]);
            nv.measure(c.nvidia[i],c.nvTemp[i]);
            progress.samples=i+1;
        }
    }
    c.when=timeNow();
    c.game=sameGame(first,processes(&prefs),prefs);
    if(progress.stop)return {};
    packageTemperature(c);
    SYSTEM_POWER_STATUS power{};
    if(GetSystemPowerStatus(&power)){
        if(power.ACLineStatus==1)c.battery=false;
        if(power.ACLineStatus==0&&power.BatteryFlag!=255&&!(power.BatteryFlag&128))c.battery=true;
    }
    displayMode(c);
    static_assert(size(logRules)==LogCount);
    for(int i=0;i<LogCount;i++){
        if(progress.stop)return {};
        c.logs[i]=eventCount(logRules[i].channel,logRules[i].filter);
    }
    if(progress.stop)return {};
    return review(c);
}
}
