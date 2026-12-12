#include "../src/network/connections.hpp"
#include <iostream>
int main(){
    WSADATA ws{};
    if(WSAStartup(MAKEWORD(2,2),&ws)!=0)return 1;
    auto sock=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    if(sock==INVALID_SOCKET)return 2;
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(::bind(sock,reinterpret_cast<const sockaddr*>(&addr),sizeof(addr))!=0)return 3;
    connections::Counters data;
    data.scan();
    closesocket(sock);WSACleanup();
    if(!data.available[2]||!data.rows[GetCurrentProcessId()][2])return 4;
    auto bad=[](void* p,DWORD* size)->DWORD{
        *size=sizeof(MIB_UDPTABLE_OWNER_PID);
        if(!p)return ERROR_INSUFFICIENT_BUFFER;
        static_cast<MIB_UDPTABLE_OWNER_PID*>(p)->dwNumEntries=MAXDWORD;
        return NO_ERROR;
    };
    if(data.read<MIB_UDPTABLE_OWNER_PID>(2,bad,[](auto&){return true;}))return 5;
    int calls=0;
    auto retry=[&](void*,DWORD* size)->DWORD{*size=512;calls++;return ERROR_INSUFFICIENT_BUFFER;};
    if(data.read<MIB_UDPTABLE_OWNER_PID>(2,retry,[](auto&){return true;})||calls!=4)return 6;
}
