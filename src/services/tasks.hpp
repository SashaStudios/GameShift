#pragma once
#include "../core/windows.hpp"
#include <taskschd.h>
inline S taskList(){
    ComPtr<ITaskService> scheduler;
    VARIANT empty{};
    if(FAILED(CoCreateInstance(CLSID_TaskScheduler,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(scheduler.GetAddressOf())))||
       FAILED(scheduler->Connect(empty,empty,empty,empty)))return L"Планировщик недоступен.";
    ComPtr<ITaskFolder> root;
    BSTR slash=SysAllocString(L"\\");
    auto hr=scheduler->GetFolder(slash,&root);SysFreeString(slash);
    if(FAILED(hr))return L"Нет доступа к папке задач.";
    vector<ComPtr<ITaskFolder>> folders{root};
    S result=L"Задачи планировщика   •   видимые задания, только чтение\r\n";
    int skipped=0;
    for(size_t i=0;i<folders.size()&&i<512;i++){
        auto folder=folders[i];
        ComPtr<IRegisteredTaskCollection> tasks; LONG count=0;
        if(SUCCEEDED(folder->GetTasks(0,&tasks))&&SUCCEEDED(tasks->get_Count(&count))){
            for(LONG j=1;j<=count;j++){
                VARIANT index{};index.vt=VT_I4;index.lVal=j;
                ComPtr<IRegisteredTask> task;
                if(FAILED(tasks->get_Item(index,&task))){skipped++;continue;}
                BSTR path=nullptr;TASK_STATE state=TASK_STATE_UNKNOWN;
                if(FAILED(task->get_Path(&path))||!path){skipped++;continue;}
                task->get_State(&state);
                result+=S(state==TASK_STATE_RUNNING?L"Выполняется":state==TASK_STATE_READY?L"Готово":state==TASK_STATE_DISABLED?L"Отключено":state==TASK_STATE_QUEUED?L"В очереди":L"н/д")+L"    "+path+L"\r\n";
                SysFreeString(path);
                if(result.size()>500000)return result+L"Список сокращён.";
            }
        }else skipped++;
        ComPtr<ITaskFolderCollection> children;
        if(FAILED(folder->GetFolders(0,&children))||FAILED(children->get_Count(&count))){skipped++;continue;}
        for(LONG j=1;j<=count;j++){
            VARIANT index{};index.vt=VT_I4;index.lVal=j;
            ComPtr<ITaskFolder> child;
            if(SUCCEEDED(children->get_Item(index,&child)))folders.push_back(child);else skipped++;
        }
    }
    if(skipped||folders.size()>512)result+=L"Некоторые папки или задания недоступны.";
    return result;
}