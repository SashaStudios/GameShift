#pragma once
#include "../core/windows.hpp"
#include <powrprof.h>
namespace advisor {
enum class Finding { normal, confirmed, possible, manual, unavailable };
struct Rule {
    S maker,board,revision,bios,setting,menu,purpose,conditions,risks,source,checked;
};
inline S lookup(const vector<Rule>& rules,S maker,S board,S revision,S bios){
    for(auto& k:{maker,board,revision,bios})
        if(k.empty()||k==L"н/д"||k==L"Default string"||k==L"To be filled by O.E.M.")return L"Недостаточно данных о плате или прошивке.";
    S s;
    for(auto& r:rules){
        if(r.maker!=maker||r.board!=board||r.revision!=revision||r.bios!=bios)continue;
        if(r.setting.empty()||r.menu.empty()||r.purpose.empty()||r.conditions.empty()||r.risks.empty()||r.checked.empty()||!r.source.starts_with(L"https://"))continue;
        s+=L"\r\nРучная проверка   •   "+r.setting+L"\r\n"+r.menu+L"\r\n"+r.purpose+L"\r\n"+r.conditions+L"\r\n"+r.risks+L"\r\n"+r.source+L"   "+r.checked;
    }
    return s.empty()?L"Нет проверенной инструкции для этой ревизии платы и версии BIOS.":s;
}
inline S inspect(){
    constexpr auto path=L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    auto get=[&](const wchar_t* name){return reg(HKEY_LOCAL_MACHINE,path,name);};
    static const vector<Rule> approved{};
    S s=L"\r\n\r\nBIOS   •   "+lookup(approved,get(L"BaseBoardManufacturer"),get(L"BaseBoardProduct"),get(L"BaseBoardVersion"),get(L"BIOSVersion"));
    GUID* active=nullptr; S power=L"н/д";
    if(PowerGetActiveScheme(nullptr,&active)==ERROR_SUCCESS&&active){
        wchar_t name[512]{};DWORD bytes=sizeof(name);
        if(PowerReadFriendlyName(nullptr,active,nullptr,nullptr,reinterpret_cast<BYTE*>(name),&bytes)==ERROR_SUCCESS&&bytes<sizeof(name))power=name;
        LocalFree(active);
    }
    s+=L"\r\nПлан электропитания   •   "+power;
    DWORD mode=0,n=sizeof(mode);
    s+=L"\r\nИгровой режим Windows   •   ";
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\GameBar",L"AutoGameModeEnabled",RRF_RT_REG_DWORD,nullptr,&mode,&n)==ERROR_SUCCESS&&mode<=1)
        s+=mode?L"включён по настройке пользователя":L"выключен по настройке пользователя";
    else s+=L"нет явного значения";
    return s;
}
}