#pragma once
#include "../core/windows.hpp"
inline S report(bool blocked,bool active){
    MEMORYSTATUSEX m{sizeof(m)};
    S text=L"GameShift 0.5.1 preview   •   Sasha Studios\r\n";
    text+=L"Логических процессоров   "+num(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    if(GlobalMemoryStatusEx(&m))text+=L"\r\nДоступный системе объём ОЗУ   "+num(m.ullTotalPhys/1073741824.,1)+L" ГиБ";
    text+=L"\r\nСостояние сессии   ";
    text+=blocked?L"требуется проверка":active?L"активна":L"нет изменений";
    return text;
}
inline S choose(HWND w,bool csv){
    wchar_t file[4096]{};
    OPENFILENAMEW dialog{sizeof(dialog)};dialog.hwndOwner=w;
    dialog.lpstrFilter=csv?L"Данные PresentMon\0*.csv\0":L"Программа игры\0*.exe\0";
    dialog.lpstrFile=file;dialog.nMaxFile=size(file);dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
    return GetOpenFileNameW(&dialog)?file:L"";
}
inline bool exportReport(S text){
    auto path=home()/(L"report-"+to_wstring(GetTickCount64())+L".txt");
    if(!path.is_absolute())return false;
    string data("\xff\xfe",2);
    data.append(reinterpret_cast<const char*>(text.data()),text.size()*sizeof(wchar_t));
    return saveFile(path,data);
}