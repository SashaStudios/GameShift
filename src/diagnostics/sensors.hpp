#pragma once
#include "insights.hpp"
#include "../core/windows.hpp"

namespace insight {
// Read only explicitly named CPU sensors from an already running local monitor.
// ACPI zones and motherboard channels are deliberately excluded.
inline Value packageReading(const wchar_t* nameSpace){
    ComPtr<IWbemLocator> locator;
    if(FAILED(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(locator.GetAddressOf()))))return {};
    ComPtr<IWbemServices> service;
    BSTR ns=SysAllocString(nameSpace);
    if(!ns)return {};
    auto result=locator->ConnectServer(ns,nullptr,nullptr,nullptr,WBEM_FLAG_CONNECT_USE_MAX_WAIT,nullptr,nullptr,&service);
    SysFreeString(ns);
    if(FAILED(result)||!service||FAILED(CoSetProxyBlanket(service.Get(),RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,
        RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE)))return {};
    BSTR language=SysAllocString(L"WQL");
    BSTR sql=SysAllocString(L"SELECT Identifier, Name, Value FROM Sensor WHERE SensorType='Temperature'");
    ComPtr<IEnumWbemClassObject> rows;
    if(language&&sql)result=service->ExecQuery(language,sql,WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,&rows);
    SysFreeString(sql);SysFreeString(language);
    if(FAILED(result)||!rows)return {};
    Value peakTemp;
    auto started=GetTickCount64();
    for(int i=0;i<128&&GetTickCount64()-started<1500;++i){
        ComPtr<IWbemClassObject> row;ULONG count=0;
        if(rows->Next(250,1,&row,&count)!=S_OK||!count||!row)break;
        struct Item {VARIANT v{};~Item(){VariantClear(&v);}} key,label,reading;
        if(FAILED(row->Get(L"Identifier",0,&key.v,nullptr,nullptr))||key.v.vt!=VT_BSTR||!key.v.bstrVal||
           FAILED(row->Get(L"Name",0,&label.v,nullptr,nullptr))||label.v.vt!=VT_BSTR||!label.v.bstrVal||
           FAILED(row->Get(L"Value",0,&reading.v,nullptr,nullptr)))continue;
        if(!isPackage(key.v.bstrVal,label.v.bstrVal))continue;
        if(reading.v.vt==VT_R4)thermal(peakTemp,reading.v.fltVal);
        if(reading.v.vt==VT_R8)thermal(peakTemp,reading.v.dblVal);
    }
    return peakTemp;
}
inline void packageTemperature(Capture& c){
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snapshot==INVALID_HANDLE_VALUE)return;
    bool libre=false,open=false;
    PROCESSENTRY32W item{sizeof(item)};
    if(Process32FirstW(snapshot,&item))do{
        if(!_wcsicmp(item.szExeFile,L"LibreHardwareMonitor.exe"))libre=true;
        if(!_wcsicmp(item.szExeFile,L"OpenHardwareMonitor.exe"))open=true;
    }while(Process32NextW(snapshot,&item));
    CloseHandle(snapshot);
    if(!libre&&!open)return;
    c.monitor=true;
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return;
    struct Cleanup {~Cleanup(){CoUninitialize();}} cleanup;
    if(libre)c.package=packageReading(L"ROOT\\LibreHardwareMonitor");
    if(open&&!c.package){
        c.package=packageReading(L"ROOT\\OpenHardwareMonitor");
        c.legacyMonitor=c.package.has_value();
    }
}
}
