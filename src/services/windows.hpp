#pragma once
#include "plan.hpp"
#include "../core/windows.hpp"
#include "../recovery/trace.hpp"
#include <wintrust.h>
#include <softpub.h>
#include <mscat.h>

namespace svc {
using trace::Handle;
struct Rule {const wchar_t *key,*name,*effect;};
#ifdef GS_SERVICE_FIXTURE
// Test-only executable. It cannot address the application's service targets.
inline constexpr Rule rules[]={
    {L"GameShiftQaOnly_1_0",L"Test",L"Test"},
    {L"GameShiftQaOnly_Dep_1_0",L"Dependent",L"Test"},
    {L"GameShiftQaOnly_Absent_1_0",L"Missing",L"Test"}
};
inline constexpr auto subkey=L"Software\\GameShiftQaOnly_1_0";
inline HKEY root(){return HKEY_CURRENT_USER;}
#else
inline constexpr Rule rules[]={
    {L"WSearch",L"Поиск Windows",L"Поиск по файлам и письмам может замедлиться или стать недоступным."},
    {L"MapsBroker",L"Офлайн-карты",L"Приложения могут потерять доступ к загруженным картам."},
    {L"WMPNetworkSvc",L"Медиатека Windows Media Player",L"Другие устройства потеряют доступ к общей медиатеке."}
};
inline constexpr auto subkey=L"SOFTWARE\\SashaStudios.GameShift.Services";
inline HKEY root(){return HKEY_LOCAL_MACHINE;}
#endif
static_assert(size(rules)==count);
enum class Access { ready,stopped,absent,denied,transition,disabled,dependent,unexpected,unsupported };
struct Probe {
    Access access=Access::denied;
    Word pid=0;
    Wide born=0,config=0;
    bool ready()const{return access==Access::ready;}
};
struct Sc {
    SC_HANDLE h;
    explicit Sc(SC_HANDLE val):h(val){}
    Sc(const Sc&)=delete;
    ~Sc(){if(h)CloseServiceHandle(h);}
};
inline bool desktop(){
#ifdef GS_SERVICE_FIXTURE
    return true;
#else
    OSVERSIONINFOEXW os{};os.dwOSVersionInfoSize=sizeof(os);os.wProductType=VER_NT_WORKSTATION;
    DWORDLONG mask=0;VER_SET_CONDITION(mask,VER_PRODUCT_TYPE,VER_EQUAL);
    if(!VerifyVersionInfoW(&os,VER_PRODUCT_TYPE,mask))return false;
    auto build=reg(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuildNumber");
    auto n=_wtoi(build.c_str());return n>=10240&&n<30000;
#endif
}
inline bool equals(const S& a,const S& b){
    return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
}
inline S image(HANDLE process){
    wchar_t file[32768]{};DWORD len=DWORD(size(file));
    return QueryFullProcessImageNameW(process,0,file,&len)?S(file,len):S{};
}
inline bool trustedFile(const S& path){
    Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
        OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(file.value==INVALID_HANDLE_VALUE){file.value=nullptr;return false;}
    BY_HANDLE_FILE_INFORMATION meta{};
    if(!GetFileInformationByHandle(file.value,&meta)||(meta.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return false;
    GUID policy=WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_FILE_INFO info{};info.cbStruct=sizeof(info);info.pcwszFilePath=path.c_str();info.hFile=file.value;
    WINTRUST_DATA data{};data.cbStruct=sizeof(data);data.dwUIChoice=WTD_UI_NONE;
    data.fdwRevocationChecks=WTD_REVOKE_NONE;data.dwProvFlags=WTD_CACHE_ONLY_URL_RETRIEVAL;
    data.dwUnionChoice=WTD_CHOICE_FILE;data.pFile=&info;
    if(WinVerifyTrust(nullptr,&policy,&data)==ERROR_SUCCESS)return true;
    // Many Windows binaries carry a signature in a system catalog only.
    HCATADMIN admin=nullptr;
    if(!CryptCATAdminAcquireContext2(&admin,nullptr,L"SHA256",nullptr,0))return false;
    BYTE digest[32]{};DWORD len=sizeof(digest);bool valid=false;
    if(CryptCATAdminCalcHashFromFileHandle2(admin,file.value,&len,digest,0)&&len==sizeof(digest)){
        auto entry=CryptCATAdminEnumCatalogFromHash(admin,digest,len,0,nullptr);
        if(entry){
            CATALOG_INFO cat{};cat.cbStruct=sizeof(cat);
            if(CryptCATCatalogInfoFromContext(entry,&cat,0)){
                S tag;for(auto val:digest){const wchar_t* hex=L"0123456789ABCDEF";tag+=hex[val>>4];tag+=hex[val&15];}
                WINTRUST_CATALOG_INFO c{};c.cbStruct=sizeof(c);
                c.pcwszCatalogFilePath=cat.wszCatalogFile;c.pcwszMemberTag=tag.c_str();
                c.pcwszMemberFilePath=path.c_str();c.hMemberFile=file.value;c.pbCalculatedFileHash=digest;
                c.cbCalculatedFileHash=len;c.hCatAdmin=admin;
                data.dwUnionChoice=WTD_CHOICE_CATALOG;data.pCatalog=&c;
                valid=WinVerifyTrust(nullptr,&policy,&data)==ERROR_SUCCESS;
            }
            CryptCATAdminReleaseCatalogContext(admin,entry,0);
        }
    }
    CryptCATAdminReleaseContext(admin,0);return valid;
}
inline bool configIdentity(Word i,const QUERY_SERVICE_CONFIGW& c,S& path,S& dll){
    if(i>=count||!c.lpBinaryPathName||!c.lpServiceStartName)return false;
    S command=c.lpBinaryPathName,account=c.lpServiceStartName,suffix;
#ifdef GS_SERVICE_FIXTURE
    path=trace::self();(void)dll;suffix=L" --fixture";
    if(!equals(account,L"NT AUTHORITY\\LocalService")||c.dwServiceType!=SERVICE_WIN32_OWN_PROCESS)return false;
#else
    if(!equals(account,i?L"NT AUTHORITY\\NetworkService":L"LocalSystem"))return false;
    if(c.dwServiceType!=SERVICE_WIN32_OWN_PROCESS&&!(i==1&&c.dwServiceType==SERVICE_WIN32_SHARE_PROCESS))return false;
    wchar_t dir[MAX_PATH]{};auto n=GetSystemDirectoryW(dir,DWORD(size(dir)));
    if(!n||n>=size(dir))return false;
    S sys=dir;
    auto expand=[&](S s){
        for(S token:{L"%SystemRoot%\\System32",L"%windir%\\system32"})
            if(equals(s.substr(0,token.size()),token))return sys+s.substr(token.size());
        return s;
    };
    if(i==2){
        wchar_t pf[MAX_PATH]{};
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_PROGRAM_FILES,nullptr,SHGFP_TYPE_CURRENT,pf)))return false;
        path=S(pf)+L"\\Windows Media Player\\wmpnetwk.exe";
    }else if(i==1){
        path=sys+L"\\svchost.exe";suffix=L" -k NetworkService -p";
        S cfg=reg(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Services\\MapsBroker\\Parameters",L"ServiceDll");
        if(cfg.empty()||cfg==L"н/д"){
            wchar_t v[MAX_PATH]{};DWORD len=sizeof(v);
            if(RegGetValueW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Services\\MapsBroker\\Parameters",L"ServiceDll",
                            RRF_RT_REG_EXPAND_SZ|RRF_NOEXPAND,nullptr,v,&len)!=ERROR_SUCCESS)return false;
            cfg=v;
        }
        dll=sys+L"\\moshost.dll";if(!equals(expand(cfg),dll))return false;
    }else{path=sys+L"\\SearchIndexer.exe";suffix=L" /Embedding";}
    // Accept only exact system locations and known arguments, never a path from the UI.
    const S token=L"%ProgramFiles%";
    size_t off=command.starts_with(L"\"")?1u:0u;
    if(i==2&&equals(command.substr(off,token.size()),token))
        command.replace(off,token.size(),fs::path(path).parent_path().parent_path().wstring());
    command=command.substr(0,off)+expand(command.substr(off));
#endif
    return equals(command,path+suffix)||equals(command,L"\""+path+L"\""+suffix);
}
inline bool query(SC_HANDLE h,SERVICE_STATUS_PROCESS& out){
    DWORD n=0;
    return QueryServiceStatusEx(h,SC_STATUS_PROCESS_INFO,reinterpret_cast<BYTE*>(&out),sizeof(out),&n)!=FALSE;
}
inline Probe inspect(SC_HANDLE h,Word i,bool strong,bool restoring=false){
    Probe p;
    if(!h||i>=count)return p;
    alignas(QUERY_SERVICE_CONFIGW) BYTE bytes[8192]{};DWORD n=0;
    auto cfg=reinterpret_cast<QUERY_SERVICE_CONFIGW*>(bytes);
    SERVICE_STATUS_PROCESS status{};
    if(!QueryServiceConfigW(h,cfg,sizeof(bytes),&n)||!query(h,status))return p;
    if(cfg->dwStartType!=SERVICE_AUTO_START&&cfg->dwStartType!=SERVICE_DEMAND_START)return {Access::disabled};
    if(status.dwCurrentState!=SERVICE_RUNNING&&status.dwCurrentState!=SERVICE_STOPPED)return {Access::transition};
    if(!restoring&&status.dwCurrentState==SERVICE_STOPPED)return {Access::stopped};
    S path,dll;
    if(!configIdentity(i,*cfg,path,dll))return {Access::unexpected};
    if(!restoring){
        DWORD total=0;
        if(!EnumDependentServicesW(h,SERVICE_STATE_ALL,nullptr,0,&n,&total)){
            if(GetLastError()==ERROR_MORE_DATA)return {Access::dependent};
            return p;
        }
        if(total)return {Access::dependent};
    }
    if(status.dwCurrentState==SERVICE_RUNNING){
        if(!status.dwProcessId||(!restoring&&!(status.dwControlsAccepted&SERVICE_ACCEPT_STOP)))return {Access::transition};
        p.pid=status.dwProcessId;
        if(strong){
            Handle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,status.dwProcessId));
            if(!proc.value||!(p.born=birth(proc.value))||!equals(image(proc.value),path))return {Access::unexpected};
        }
    }
#ifndef GS_SERVICE_FIXTURE
    if(strong&&(!trustedFile(path)||(!dll.empty()&&!trustedFile(dll))))return {Access::unexpected};
#endif
    Wide hash=14695981039346656037ull;
    auto mix=[&](Wide item){hash=(hash^item)*1099511628211ull;};
    mix(i);mix(cfg->dwServiceType);mix(cfg->dwStartType);mix(cfg->dwErrorControl);
    for(auto s:{cfg->lpBinaryPathName,cfg->lpServiceStartName,cfg->lpLoadOrderGroup,dll.data()}){
        if(s)while(*s)mix(*s++);
        mix(0);
    }
    if(auto s=cfg->lpDependencies)while(*s){while(*s)mix(*s++);mix(0);++s;}
    p.config=hash;p.access=status.dwCurrentState==SERVICE_RUNNING?Access::ready:Access::stopped;
    return p;
}
inline constexpr DWORD readRights=SERVICE_QUERY_CONFIG|SERVICE_QUERY_STATUS|SERVICE_ENUMERATE_DEPENDENTS;
inline std::array<Probe,count> preview(){
    std::array<Probe,count> out{};
    const bool allowed=desktop();
    Sc scm(OpenSCManagerW(nullptr,nullptr,SC_MANAGER_CONNECT));if(!scm.h)return out;
    for(Word i=0;i<count;i++){
        Sc service(OpenServiceW(scm.h,rules[i].key,readRights));
        if(service.h)out[i]=inspect(service.h,i,false);
        else if(GetLastError()==ERROR_SERVICE_DOES_NOT_EXIST)out[i].access=Access::absent;
        if(!allowed&&out[i].ready())out[i].access=Access::unsupported;
    }
    return out;
}
inline bool readRecord(Record& r){
    r={};DWORD n=sizeof(r);
    auto result=RegGetValueW(root(),subkey,L"LastSession",RRF_RT_REG_BINARY|RRF_SUBKEY_WOW6464KEY,nullptr,&r,&n);
    if(result==ERROR_FILE_NOT_FOUND||result==ERROR_PATH_NOT_FOUND){r={};return true;}
    return result==ERROR_SUCCESS&&n==sizeof(r)&&r.valid();
}
inline bool persist(Record& r){
    FILETIME now{};GetSystemTimeAsFileTime(&now);r.updated=ticks(now);r.check=r.digest();
    if(!r.valid())return false;
    HKEY key{};
    if(RegCreateKeyExW(root(),subkey,0,nullptr,REG_OPTION_NON_VOLATILE,KEY_SET_VALUE|KEY_QUERY_VALUE|KEY_WOW64_64KEY,
        nullptr,&key,nullptr)!=ERROR_SUCCESS)return false;
    bool ok=RegSetValueExW(key,L"LastSession",0,REG_BINARY,reinterpret_cast<const BYTE*>(&r),sizeof(r))==ERROR_SUCCESS&&
        RegFlushKey(key)==ERROR_SUCCESS;
    RegCloseKey(key);Record saved;
    return ok&&readRecord(saved)&&saved.check==r.check&&saved.updated==r.updated;
}
}
