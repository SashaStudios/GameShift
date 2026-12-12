#pragma once
#include "activity.hpp"
#include "../profiles/games.hpp"
inline S activityReport(Settings prefs){
    auto list=processes();
    auto sample=[&](){
        activity::Snapshot result;
        for(auto& p:list){
            HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,p.pid);
            if(!h)continue;
            FILETIME created,exitTime,kernel,user;
            IO_COUNTERS io{};
            if(GetProcessTimes(h,&created,&exitTime,&kernel,&user)&&ticks(created)==p.stamp&&
               WaitForSingleObject(h,0)==WAIT_TIMEOUT&&GetProcessIoCounters(h,&io)){
                result[p.pid]={p.stamp,ticks(kernel)+ticks(user),io.ReadTransferCount,
                               io.WriteTransferCount,GetTickCount64()};
            }
            CloseHandle(h);
        }
        return result;
    };
    auto first=sample();
    Sleep(3000);
    auto rows=activity::compare(first,sample(),GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    if(rows.empty())return L"Нет сопоставимых данных за три секунды. Проверьте доступность счётчиков.";
    S result=L"Активность за 3 секунды   •   по убыванию нагрузки на процессор\r\n"
             L"CPU от всего ПК   /   чтение и запись в МиБ/с   /   процесс\r\n\r\n";
    for(auto& r:rows){
        auto p=find_if(list.begin(),list.end(),[&](const Proc& item){return item.pid==r.pid;});
        if(p==list.end())continue;
        result+=num(r.cpu,2)+L"%     "+num(r.read,2)+L" / "+num(r.written,2)+L"     "+p->name+
                L"   ("+to_wstring(p->pid)+L")"+(detect(prefs,{*p}).empty()?L"":L"   •   игра")+L"\r\n";
    }
    return result+L"\r\nУчитываются доступные процессы из начального снимка. Ввод и вывод включают файлы, устройства и сеть. Повторите замер во время просадки FPS. Программы продолжают работать.";
}
