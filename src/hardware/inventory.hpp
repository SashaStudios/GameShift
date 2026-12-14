#pragma once
#include "../core/windows.hpp"
#include "../bios/advisor.hpp"
inline S cpu(){return reg(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString");}
inline S adapters(){
    ComPtr<IDXGIFactory1> factory;
    S s;
    if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())))){
        for(UINT i=0;;i++){
            ComPtr<IDXGIAdapter1> gpu; DXGI_ADAPTER_DESC1 d{};
            if(FAILED(factory->EnumAdapters1(i,&gpu)))break;
            if(FAILED(gpu->GetDesc1(&d))||(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE))continue;
            s+=S(d.Description)+L"   •   выделено "+num(d.DedicatedVideoMemory/1048576.)+L" МиБ\r\n";
        }
    }
    return s.empty()?L"Видео   н/д\r\n":s;
}
inline S topology(){
    DWORD n=0; GetLogicalProcessorInformationEx(RelationAll,nullptr,&n);
    if(!n||n>16777216)return L"Топология недоступна";
    Bytes data(n); auto p=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(data.data());
    if(!GetLogicalProcessorInformationEx(RelationAll,p,&n))return L"Топология недоступна";
    map<int,int> classes; int cores=0; S caches;
    for(DWORD off=0;off<n;){
        auto r=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(data.data()+off);
        if(!r->Size||r->Size>n-off)break;
        if(r->Relationship==RelationProcessorCore){classes[r->Processor.EfficiencyClass]++; cores++;}
        if(r->Relationship==RelationCache&&r->Cache.Level==3){
            auto& m=r->Cache.GroupMask;
            caches+=L"\r\nL3   "+num(r->Cache.CacheSize/1048576.,1)+L" МиБ   •   группа "+num(m.Group)+L", потоки ";
            for(int i=0;i<64;i++)if(m.Mask&(1ull<<i))caches+=num(i)+L" ";
        }
        off+=r->Size;
    }
    S s=L"Ядер   "+num(cores)+L"     Потоков   "+num(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    for(auto [k,v]:classes)s+=L"\r\nКласс эффективности "+num(k)+L"   •   ядер "+num(v);
    return s+caches+L"\r\nГруппы L3 не подтверждают число CCD или наличие 3D V-Cache.";
}
inline S displays(){
    S s;
    for(DWORD i=0;;i++){
        DISPLAY_DEVICEW dev{sizeof(dev)},mon{sizeof(mon)};
        if(!EnumDisplayDevicesW(nullptr,i,&dev,0))break;
        if(!(dev.StateFlags&DISPLAY_DEVICE_ATTACHED_TO_DESKTOP))continue;
        EnumDisplayDevicesW(dev.DeviceName,0,&mon,0);
        DEVMODEW now{}; now.dmSize=sizeof(now);
        if(!EnumDisplaySettingsW(dev.DeviceName,ENUM_CURRENT_SETTINGS,&now))continue;
        set<DWORD> hz; DEVMODEW m{}; m.dmSize=sizeof(m);
        for(DWORD j=0;EnumDisplaySettingsW(dev.DeviceName,j,&m);j++)
            if(m.dmPelsWidth==now.dmPelsWidth&&m.dmPelsHeight==now.dmPelsHeight&&m.dmBitsPerPel==now.dmBitsPerPel&&!(m.dmDisplayFlags&DM_INTERLACED)&&m.dmDisplayFrequency>1)hz.insert(m.dmDisplayFrequency);
        s+=S(mon.DeviceString)+L"   "+num(now.dmPelsWidth)+L" × "+num(now.dmPelsHeight)+L"   "+(now.dmDisplayFrequency>1?num(now.dmDisplayFrequency):L"н/д")+L" Гц\r\nРежимы Windows   ";
        for(auto v:hz)s+=num(v)+L" ";
        if(!hz.empty()&&now.dmDisplayFrequency>1&&*hz.rbegin()>now.dmDisplayFrequency)
            s+=L"\r\nДоступна более высокая частота. Проверьте кабель и дополнительные параметры дисплея.";
        s+=L"\r\n";
    }
    return s.empty()?L"Дисплеи недоступны":s;
}
inline S query(IWbemServices* svc,S type,initializer_list<const wchar_t*> fields){
    if(!svc)return L"н/д\r\n";
    S q=L"SELECT "; for(auto f:fields)q+=S(f)+L",";
    q.pop_back(); q+=L" FROM "+type;
    BSTR lang=SysAllocString(L"WQL"),cmd=SysAllocString(q.c_str());
    ComPtr<IEnumWbemClassObject> rows;
    auto hr=svc->ExecQuery(lang,cmd,WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,&rows);
    SysFreeString(lang); SysFreeString(cmd);
    if(FAILED(hr))return L"н/д\r\n";
    S s;
    for(int i=0;i<128;i++){
        ComPtr<IWbemClassObject> obj; ULONG count=0;
        if(rows->Next(2000,1,&obj,&count)!=S_OK||!count)break;
        for(auto f:fields){
            VARIANT v{},b{}; S value=L"н/д";
            if(SUCCEEDED(obj->Get(f,0,&v,nullptr,nullptr))&&v.vt!=VT_NULL&&v.vt!=VT_EMPTY&&SUCCEEDED(VariantChangeType(&b,&v,0,VT_BSTR))&&b.bstrVal){
                value=b.bstrVal;
                if(value.empty()||value==L"Default string"||value==L"To be filled by O.E.M.")value=L"н/д";
                if(S(f)==L"Capacity"&&value!=L"н/д")value=num(_wtoi64(value.c_str())/1073741824.,1)+L" ГиБ";
                if(S(f)==L"SMBIOSMemoryType"&&value!=L"н/д")value=value==L"26"?L"DDR4":value==L"34"?L"DDR5":L"SMBIOS "+value;
                if(S(f)==L"ConfiguredClockSpeed"&&(value==L"0"||value==L"65535"))value=L"н/д";
            }
            VariantClear(&v); VariantClear(&b); s+=value+L"    ";
        }
        s+=L"\r\n";
    }
    return s.empty()?L"н/д\r\n":s;
}
inline S hardware(){
    S s=cpu()+L"\r\n"+topology()+L"\r\n\r\n"+adapters()+L"\r\n"+displays();
    ComPtr<IWbemLocator> loc; ComPtr<IWbemServices> svc;
    if(SUCCEEDED(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(loc.GetAddressOf())))){
        BSTR ns=SysAllocString(L"ROOT\\CIMV2");
        loc->ConnectServer(ns,nullptr,nullptr,nullptr,WBEM_FLAG_CONNECT_USE_MAX_WAIT,nullptr,nullptr,&svc); SysFreeString(ns);
        if(svc&&FAILED(CoSetProxyBlanket(svc.Get(),RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE)))svc.Reset();
    }
    auto w=svc.Get();
    auto fallback=[](const S& text,initializer_list<const wchar_t*> fields)->S{
        if(text.find(L"н/д")==S::npos&&!text.empty())return text;
        S values;
        bool known=false;
        for(auto name:fields){
            auto value=reg(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\BIOS",name);
            if(value.empty()||value==L"Default string"||value==L"To be filled by O.E.M.")value=L"н/д";
            if(value!=L"н/д")known=true;
            values+=value+L"    ";
        }
        return known?text+L"Дополнительно из реестра Windows   •   "+values+L"\r\n":text;
    };
    s+=L"\r\nПлата   •   производитель, модель и ревизия\r\n"+
        fallback(query(w,L"Win32_BaseBoard",{L"Manufacturer",L"Product",L"Version"}),
                 {L"BaseBoardManufacturer",L"BaseBoardProduct",L"BaseBoardVersion"});
    s+=L"BIOS   •   версия и дата прошивки\r\n"+
        fallback(query(w,L"Win32_BIOS",{L"SMBIOSBIOSVersion",L"ReleaseDate"}),
                 {L"BIOSVersion",L"BIOSReleaseDate"});
    ULONGLONG installed=0;
    if(GetPhysicallyInstalledSystemMemory(&installed)&&installed)
        s+=L"\r\nУстановлено ОЗУ по SMBIOS   •   "+num(double(installed)/1048576.,1)+L" ГиБ\r\n";
    MEMORYSTATUSEX physical{sizeof(physical)};
    if(GlobalMemoryStatusEx(&physical)&&physical.ullTotalPhys)
        s+=L"Доступно системе всего   •   "+num(double(physical.ullTotalPhys)/1073741824.,1)+L" ГиБ\r\n";
    s+=L"\r\nОЗУ   •   слот, марка, модель, объём, тип, настроенная скорость по SMBIOS (МТ/с)\r\n"+query(w,L"Win32_PhysicalMemory",{L"DeviceLocator",L"Manufacturer",L"PartNumber",L"Capacity",L"SMBIOSMemoryType",L"ConfiguredClockSpeed"});
    s+=L"\r\nВидео   •   адаптер и драйвер\r\n"+query(w,L"Win32_VideoController",{L"Name",L"DriverVersion"});
    s+=L"\r\nПроцессор   •   текущая и максимальная частота по WMI (МГц)\r\n"+query(w,L"Win32_Processor",{L"CurrentClockSpeed",L"MaxClockSpeed"});
    s+=L"\r\nЧастоты WMI могут быть номинальными. Низкая частота в простое не доказывает отключение Boost.\r\nТемпературы смотрите в сводке после проверки. Статус XMP, EXPO, каналов, CPPC, ReBAR, VRR и лимитов питания не подтверждён. Профили памяти выходят за базовые параметры JEDEC и могут снизить стабильность. Сверяйте совместимость с документацией платы, процессора и модулей.";
    return s+advisor::inspect();
}