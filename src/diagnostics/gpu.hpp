#pragma once
#include "insights.hpp"
#include "../core/windows.hpp"
#include <bit>
#include <cstddef>

namespace insight {
template<class F> F symbol(HMODULE module,const char* name){
    if(!module)return nullptr;
    return std::bit_cast<F>(GetProcAddress(module,name));
}
// Documented x64 D3DKMT entry points. Keep the optional runtime independent of WDK installs.
struct DisplaySensors {
    struct Open {LUID luid; UINT adapter;};
    struct Query {UINT adapter,type;void* data;UINT size;};
    struct Perf {
        UINT index;
        alignas(8) UINT64 clock,maxClock,maxOcClock,bandwidth,pcie;
        ULONG rpm,power,decicelsius;
        BYTE overrideState;
    };
    static_assert(sizeof(Open)==12&&sizeof(Query)==24&&sizeof(Perf)==64&&offsetof(Perf,decicelsius)==56);
    static constexpr UINT adapterPerfData=62;
    HMODULE gdi=GetModuleHandleW(L"gdi32.dll");
    using OpenFn=LONG(WINAPI*)(Open*);
    using QueryFn=LONG(WINAPI*)(Query*);
    using CloseFn=LONG(WINAPI*)(const UINT*);
    QueryFn query=symbol<QueryFn>(gdi,"D3DKMTQueryAdapterInfo");
    CloseFn close=symbol<CloseFn>(gdi,"D3DKMTCloseAdapter");
    std::array<UINT,16> handles{};
    bool nvidia=false;
    DisplaySensors(){
        auto open=symbol<OpenFn>(gdi,"D3DKMTOpenAdapterFromLuid");
        ComPtr<IDXGIFactory1> factory;
        if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()))))return;
        for(UINT i=0;i<handles.size();++i){
            ComPtr<IDXGIAdapter1> gpu;
            if(FAILED(factory->EnumAdapters1(i,&gpu)))break;
            DXGI_ADAPTER_DESC1 d{};
            if(FAILED(gpu->GetDesc1(&d))||(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE))continue;
            nvidia|=d.VendorId==0x10DE;
            if(!open||!query||!close)continue;
            Open request{d.AdapterLuid,0};
            if(open(&request)>=0)handles[i]=request.adapter;
        }
    }
    static void collect(QueryFn readAdapter,UINT h,Value& temperature){
        if(readAdapter&&h){
            Perf perf{};
            Query request{h,adapterPerfData,&perf,sizeof(perf)};
            if(readAdapter(&request)>=0)thermal(temperature,perf.decicelsius/10.);
        }
    }
    void measure(Value& temperature)const{
        for(auto h:handles)collect(query,h,temperature);
    }
    DisplaySensors(const DisplaySensors&)=delete;
    ~DisplaySensors(){for(auto h:handles)if(h)close(&h);}
};

// The read-only subset of the NVML x64 API. Never look in the current directory.
struct Nvidia {
    struct Usage {unsigned gpu,mem;};
    struct Temp {unsigned version,sensor;int value;};
    static_assert(sizeof(Usage)==8&&sizeof(Temp)==12);
    using Lifecycle=int(*)();
    using CountFn=int(*)(unsigned*);
    using GetFn=int(*)(unsigned,void**);
    using UtilFn=int(*)(void*,Usage*);
    using TempFn=int(*)(void*,Temp*);
    using LegacyFn=int(*)(void*,unsigned,unsigned*);
    HMODULE dll=nullptr;
    Lifecycle shutdown=nullptr;
    UtilFn utilization=nullptr;
    TempFn temperature=nullptr;
    LegacyFn oldTemperature=nullptr;
    std::array<void*,16> cards{};
    explicit Nvidia(bool found){
        if(!found)return;
        dll=LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll){
            wchar_t path[MAX_PATH]{};
            if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PROGRAM_FILES,nullptr,0,path))){
                auto location=fs::path(path)/L"NVIDIA Corporation"/L"NVSMI"/L"nvml.dll";
                if(location.is_absolute())dll=LoadLibraryExW(location.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
            }
        }
        auto init=symbol<Lifecycle>(dll,"nvmlInit_v2");
        auto finish=symbol<Lifecycle>(dll,"nvmlShutdown");
        auto count=symbol<CountFn>(dll,"nvmlDeviceGetCount_v2");
        auto get=symbol<GetFn>(dll,"nvmlDeviceGetHandleByIndex_v2");
        if(!init||!finish||!count||!get||init()!=0)return;
        shutdown=finish;
        utilization=symbol<UtilFn>(dll,"nvmlDeviceGetUtilizationRates");
        temperature=symbol<TempFn>(dll,"nvmlDeviceGetTemperatureV");
        oldTemperature=symbol<LegacyFn>(dll,"nvmlDeviceGetTemperature");
        unsigned n=0;
        if(count(&n)==0)for(unsigned i=0;i<n&&i<cards.size();i++)
            if(get(i,&cards[i])!=0)cards[i]=nullptr;
    }
    void measure(Value& gpu,Value& temp)const{
        for(auto card:cards)if(card){
            Usage u{};
            if(utilization&&utilization(card,&u)==0)peak(gpu,u.gpu);
            Temp current{(1u<<24)|unsigned(sizeof(Temp)),0,0};
            if(temperature&&temperature(card,&current)==0&&current.value>0&&current.value<=150)
                thermal(temp,current.value);
            else{
                unsigned value=0;
                if(oldTemperature&&oldTemperature(card,0,&value)==0)thermal(temp,value);
            }
        }
    }
    Nvidia(const Nvidia&)=delete;
    ~Nvidia(){if(shutdown)shutdown();if(dll)FreeLibrary(dll);}
};
}
