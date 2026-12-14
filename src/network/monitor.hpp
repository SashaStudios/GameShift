#include "latency.hpp"
#pragma once
#include "../profiles/games.hpp"
inline map<ULONG64,MIB_IF_ROW2> interfaces(){
    map<ULONG64,MIB_IF_ROW2> out;
    PMIB_IF_TABLE2 table=nullptr;
    if(GetIfTable2(&table)==NO_ERROR){
        for(ULONG i=0;i<table->NumEntries;i++){
            auto& r=table->Table[i];
            if(r.OperStatus==IfOperStatusUp&&r.Type!=IF_TYPE_SOFTWARE_LOOPBACK)out.emplace(r.InterfaceLuid.Value,r);
        }
        FreeMibTable(table);
    }
    return out;
}
inline S traffic(){
    auto a=interfaces(); auto t=GetTickCount64(); Sleep(1500);
    auto b=interfaces(); double dt=(GetTickCount64()-t)/1000.;
    S s=L"Интерфейсы   •   интервал "+num(dt,2)+L" с\r\n";
    if(b.empty())s+=L"Активные интерфейсы недоступны.\r\n";
    for(auto& [key,y]:b){
        s+=S(y.Alias)+L"\r\n";
        auto& x=a[key];
        if(!x.InterfaceIndex||y.InOctets<x.InOctets||y.OutOctets<x.OutOctets||dt<=0)s+=L"Скорости н/д\r\n";
        else s+=L"Приём "+num((y.InOctets-x.InOctets)*8e-6/dt,2)+L" Мбит/с    Отдача "+num((y.OutOctets-x.OutOctets)*8e-6/dt,2)+L" Мбит/с\r\n";
        s+=L"Всего по счётчикам интерфейса   "+num((double(y.InOctets)+y.OutOctets)/1048576.,1)+L" МиБ\r\n\r\n";
    }
    s+=L"Установленные соединения TCP/IPv4   •   снимок по PID\r\n";
    auto list=processes();
    DWORD n=0;
    if(GetExtendedTcpTable(nullptr,&n,FALSE,AF_INET,TCP_TABLE_OWNER_PID_ALL,0)!=ERROR_INSUFFICIENT_BUFFER||n>33554432)return s+L"н/д";
    Bytes data(n);
    if(GetExtendedTcpTable(data.data(),&n,FALSE,AF_INET,TCP_TABLE_OWNER_PID_ALL,0)!=NO_ERROR)return s+L"н/д";
    auto table=reinterpret_cast<PMIB_TCPTABLE_OWNER_PID>(data.data()); map<DWORD,int> counts;
    for(DWORD i=0;i<table->dwNumEntries;i++){
        auto r=table->table[i];
        if(r.dwState==MIB_TCP_STATE_ESTAB)counts[r.dwOwningPid]++;
    }
    for(auto [pid,k]:counts){
        S name=L"н/д";
        for(auto& p:list)if(p.pid==pid)name=p.name;
        s+=name+L"    PID "+num(pid)+L"    × "+num(k)+L"\r\n";
    }
    return s+L"\r\nДля замера по процессам нажмите «По программам». Политики QoS и брандмауэра не менялись.";
}
inline S ping(S address){
    IN_ADDR dest{};
    if(InetPtonW(AF_INET,address.c_str(),&dest)!=1||!dest.S_un.S_addr||dest.S_un.S_un_b.s_b1>=224)return L"Введите IPv4-адрес одного узла.";
    HANDLE h=IcmpCreateFile();
    if(h==INVALID_HANDLE_VALUE)return L"ICMP недоступен.";
    vector<double> samples;vector<int> replies; int timeout=0;
    for(int i=0;i<10;i++){
        char data[]="GameShift"; Bytes reply(sizeof(ICMP_ECHO_REPLY)+64);
        DWORD n=IcmpSendEcho(h,dest.S_un.S_addr,data,sizeof(data),nullptr,reply.data(),DWORD(reply.size()),800);
        auto r=reinterpret_cast<PICMP_ECHO_REPLY>(reply.data());
        if(n&&r->Status==IP_SUCCESS&&r->Address==dest.S_un.S_addr)samples.push_back(r->RoundTripTime);
        else if(!n&&GetLastError()==IP_REQ_TIMED_OUT)timeout++;
        replies.push_back(n&&r->Status==IP_SUCCESS&&r->Address==dest.S_un.S_addr?int(r->RoundTripTime):-1);
        Sleep(150);
    }
    IcmpCloseHandle(h);
    if(samples.empty())return L"Нет ответов ICMP. Возможна фильтрация. Потери не определены.";
    S s=L"ICMP   •   ответов "+to_wstring(samples.size())+L" из 10\r\nСреднее время "+num(accumulate(samples.begin(),samples.end(),0.)/samples.size(),1)+L" мс    Пик "+num(*max_element(samples.begin(),samples.end()))+L" мс";
    if(auto stats=latency::describe(replies)){
        s+=L"\r\nМедиана   "+num(stats->median,1)+L" мс\r\nСредняя разница соседних ответов   ";
        s+=stats->variation?num(*stats->variation,1)+L" мс":L"нет соседних ответов";
    }
    if(samples.size()+timeout==10)s+=L"\r\nБез ответа за 800 мс   "+num(timeout*10)+L"%";
    return s+L"\r\nЭто проверка выбранного узла. Задержка игры может отличаться.";
}