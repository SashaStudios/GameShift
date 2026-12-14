#pragma once
#include "../profiles/games.hpp"

namespace connections {
struct Counters {
    // Только количество соединений и привязок. Адреса и порты не сохраняются.
    map<DWORD,array<unsigned,4>> rows;
    array<bool,4> available{};
    template<class Table,class Query,class Accept>
    bool read(size_t slot,Query query,Accept accept){
        DWORD size=0;
        if(query(nullptr,&size)!=ERROR_INSUFFICIENT_BUFFER)return false;
        for(int attempt=0;attempt<3;++attempt){
            if(size<sizeof(DWORD)||size>16u*1024*1024)return false;
            Bytes data(size);
            auto rc=query(data.data(),&size);
            if(rc==ERROR_INSUFFICIENT_BUFFER)continue;
            if(rc!=NO_ERROR)return false;
            auto* table=reinterpret_cast<const Table*>(data.data());
            if(data.size()<offsetof(Table,table)||table->dwNumEntries>
               (data.size()-offsetof(Table,table))/sizeof(table->table[0]))return false;
            for(DWORD i=0;i<table->dwNumEntries;i++){
                const auto& row=table->table[i];
                if(row.dwOwningPid&&accept(row))++rows[row.dwOwningPid][slot];
            }
            return true;
        }
        return false;
    }
    void scan(){
        rows.clear();
        auto tcp=[](ULONG family){return [family](void* p,DWORD* n){
            return GetExtendedTcpTable(p,n,FALSE,family,TCP_TABLE_OWNER_PID_ALL,0);
        };};
        auto udp=[](ULONG family){return [family](void* p,DWORD* n){
            return GetExtendedUdpTable(p,n,FALSE,family,UDP_TABLE_OWNER_PID,0);
        };};
        auto connected=[](const auto& row){return row.dwState==MIB_TCP_STATE_ESTAB;};
        auto all=[](const auto&){return true;};
        available[0]=read<MIB_TCPTABLE_OWNER_PID>(0,tcp(AF_INET),connected);
        available[1]=read<MIB_TCP6TABLE_OWNER_PID>(1,tcp(AF_INET6),connected);
        available[2]=read<MIB_UDPTABLE_OWNER_PID>(2,udp(AF_INET),all);
        available[3]=read<MIB_UDP6TABLE_OWNER_PID>(3,udp(AF_INET6),all);
    }
};
inline S report(const Settings& prefs){
    auto before=processes();
    Counters counters;counters.scan();
    auto after=processes();
    if(none_of(counters.available.begin(),counters.available.end(),[](bool b){return b;}))
        return L"Windows не предоставила сведения о соединениях.";
    S result=L"Соединения по программам   •   "+timeNow()+
        L"\r\nTCP — установленные соединения. UDP — открытые локальные точки, включая неактивные."
        L"\r\nЧисло соединений не показывает скорость. Для скорости нажмите «По программам».\r\n"
        L"Приложение    •    TCP IPv4 / IPv6    •    UDP IPv4 / IPv6\r\n";
    map<DWORD,const Proc*> prior;
    for(auto& p:before)prior[p.pid]=&p;
    S games,others;
    for(auto& [pid,counts]:counters.rows){
        auto it=prior.find(pid);
        auto end=find_if(after.begin(),after.end(),[&](const Proc& p){return p.pid==pid;});
        bool same=it!=prior.end()&&end!=after.end()&&end->stamp==it->second->stamp&&end->path==it->second->path;
        bool game=same&&!detect(prefs,{*end}).empty();
        S row=game?L"Игра   •   ":L"";
        row+=same?end->name:L"Процесс не подтверждён";
        row+=L"   ("+to_wstring(pid)+L")";
        for(size_t i=0;i<4;i++){
            row+=i%2?L" / ":L"    •    ";
            row+=counters.available[i]?to_wstring(counts[i]):L"н/д";
        }
        (game?games:others)+=row+L"\r\n";
    }
    return result+L"\r\n"+games+others+(counters.rows.empty()?L"Нет доступных записей.":L"");
}
}
