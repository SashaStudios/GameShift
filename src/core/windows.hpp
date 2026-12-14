#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commdlg.h>
#include <winsvc.h>
#include <chrono>
#include <cstdint>
#include <cctype>
#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dxgi.h>
#include <wrl/client.h>
#include <wbemidl.h>
#include <winevt.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <wmistr.h>
#include <evntrace.h>
#include <evntcons.h>
#include <taskschd.h>
#include <powrprof.h>
#include <atomic>
#include <cstring>
#include <algorithm>
#include <numeric>
#include <array>
#include <map>
#include <vector>
#include <set>
#include <string>
#include <filesystem>
#include <fstream>
#include <future>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <optional>
using namespace std;
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
using S=wstring;
using Bytes=vector<BYTE>;
inline S num(double v,int precision=0){
    if(!isfinite(v)) return L"н/д";
    wostringstream out; out<<fixed<<setprecision(precision)<<v; return out.str();
}
inline S timeNow(){
    SYSTEMTIME t; GetLocalTime(&t); wchar_t buf[48];
    swprintf_s(buf,L"%04u-%02u-%02u %02u:%02u:%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    return buf;
}
inline fs::path home(){
    wchar_t p[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,p))) return {};
    return fs::path(p)/L"Sasha Studios"/L"GameShift";
}
inline bool saveFile(fs::path p,const string& data){
    if(!p.is_absolute()||data.size()>1024*1024) return false;
    auto tmp=p.wstring()+L".new";
    HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_FLAG_WRITE_THROUGH|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE) return false;
    DWORD n=0;
    bool ok=WriteFile(h,data.data(),DWORD(data.size()),&n,nullptr)&&n==data.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    return ok&&MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline optional<string> readFile(fs::path p,size_t limit=1048576){
    if(!p.is_absolute()) return {};
    ifstream in(p,ios::binary|ios::ate);
    if(!in||in.tellg()<0||uint64_t(in.tellg())>limit) return {};
    string data(size_t(in.tellg()),'\0'); in.seekg(0);
    if(!in.read(data.data(),data.size())) return {};
    return data;
}
inline uint64_t ticks(FILETIME t){return (uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime;}
inline uint64_t birth(HANDLE h){
    FILETIME a,b,c,d; return GetProcessTimes(h,&a,&b,&c,&d)?ticks(a):0;
}
inline S memory(){
    MEMORYSTATUSEX m{sizeof(m)};
    if(!GlobalMemoryStatusEx(&m))return L"ОЗУ   н/д";
    return L"ОЗУ   "+num((m.ullTotalPhys-m.ullAvailPhys)/1073741824.,1)+L" из "+num(m.ullTotalPhys/1073741824.,1)+L" ГиБ"+(m.dwMemoryLoad>=90?L"   •   Высокая нагрузка. Проверьте фоновые приложения.":L"");
}
inline S reg(HKEY root,const wchar_t* path,const wchar_t* name){
    wchar_t s[512]{}; DWORD size=sizeof(s);
    return RegGetValueW(root,path,name,RRF_RT_REG_SZ,nullptr,s,&size)==ERROR_SUCCESS?s:L"н/д";
}