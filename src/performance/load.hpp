#pragma once
#include "../core/windows.hpp"
struct Load {
    uint64_t idle=0,total=0,self=0,last=0;
    double system=-1,app=-1,ram=-1;
    S used,working;
    S sample(){
        system=app=ram=-1;
        used=working=L"Нет данных";
        MEMORYSTATUSEX m{sizeof(m)};
        if(GlobalMemoryStatusEx(&m)&&m.ullTotalPhys){
            ram=100.*(m.ullTotalPhys-m.ullAvailPhys)/m.ullTotalPhys;
            used=num((m.ullTotalPhys-m.ullAvailPhys)/1073741824.,1)+L" из "+num(m.ullTotalPhys/1073741824.,1)+L" ГиБ";
        }
        FILETIME a,b,c,d,e,f,g; S s=L"CPU   н/д"; auto now=GetTickCount64();
        PROCESS_MEMORY_COUNTERS pm{sizeof(pm)};
        if(GetSystemTimes(&a,&b,&c)&&GetProcessTimes(GetCurrentProcess(),&d,&e,&f,&g)){
            auto i=ticks(a),t=ticks(b)+ticks(c),p=ticks(f)+ticks(g);
            if(last&&t>total&&i>=idle&&t-total>=i-idle&&now>last){
                if(GetActiveProcessorGroupCount()==1){
                    system=100.*(1.-double(i-idle)/(t-total));
                    s=L"CPU   "+num(system,1)+L"%";
                }
                app=double(p-self)/100./(now-last)/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
                s+=L"      GameShift   "+num(app,3)+L"% CPU";
            }
            idle=i;total=t;self=p;last=now;
        }
        if(GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm))){
            working=num(pm.WorkingSetSize/1048576.,1)+L" МиБ";
            s+=L"    •    рабочий набор "+working;
        }
        return s+L"\r\n"+memory();
    }
};
inline S counters(){
    PDH_HQUERY q{};
    if(PdhOpenQueryW(nullptr,0,&q))return L"Счётчики недоступны.";
    PDH_HCOUNTER cpuCounter{},gpuCounter{};
    PdhAddEnglishCounterW(q,L"\\Processor Information(*)\\% Processor Time",0,&cpuCounter);
    PdhAddEnglishCounterW(q,L"\\GPU Engine(*)\\Utilization Percentage",0,&gpuCounter);
    PdhCollectQueryData(q); Sleep(2000); auto status=PdhCollectQueryData(q);
    auto report=[&](PDH_HCOUNTER c,bool gpu)->S{
        DWORD bytes=0,n=0;
        if(status||!c||PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&bytes,&n,nullptr)!=PDH_MORE_DATA||bytes>33554432)return L"н/д\r\n";
        Bytes buf(bytes);auto rows=reinterpret_cast<PPDH_FMT_COUNTERVALUE_ITEM_W>(buf.data());
        if(PdhGetFormattedCounterArrayW(c,PDH_FMT_DOUBLE,&bytes,&n,rows))return L"н/д\r\n";
        S s; bool valid=false;
        for(DWORD i=0;i<n;i++){
            auto v=rows[i].FmtValue;
            if(v.CStatus>1)continue;
            valid=true;
            if(!gpu||v.doubleValue>=0.1)s+=S(rows[i].szName)+L"    "+num(v.doubleValue,1)+L"%\r\n";
        }
        if(s.empty())return valid?L"Нет значений от 0,1%.\r\n":L"н/д\r\n";
        return s;
    };
    S s=L"Нагрузка за 2 секунды   •   группа, поток\r\n"+report(cpuCounter,false)+L"\r\nДвижки GPU по процессам   •   значения не суммируются\r\n"+report(gpuCounter,true);
    PdhCloseQuery(q);return s;
}