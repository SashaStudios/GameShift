using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32;

class HardwareCheck {
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool GetLogicalProcessorInformationEx(int type,IntPtr data,ref int length);
    [DllImport("kernel32.dll")]
    static extern uint GetSystemFirmwareTable(uint sig,uint id,byte[] buf,uint size);
    static string Read(byte[] b,int at,int len,int index) {
        if(index==0)return "н/д";
        int pos=at+len;
        for(int i=1;pos<b.Length&&b[pos]!=0;i++){
            int next=Array.IndexOf(b,(byte)0,pos);
            if(next<0)break;
            if(i==index)return Encoding.ASCII.GetString(b,pos,next-pos).Trim();
            pos=next+1;
        }
        return "н/д";
    }
    static void Ram(){
        const uint sig=0x52534D42;
        uint n=GetSystemFirmwareTable(sig,0,null,0);
        if(n<8||n>16777216){Console.WriteLine("SMBIOS недоступен");return;}
        byte[] b=new byte[n];
        if(GetSystemFirmwareTable(sig,0,b,n)!=n)return;
        for(int p=8;p+4<=n;){
            int len=b[p+1];
            if(len<4||p+len>n||b[p]==127)break;
            if(b[p]==17&&len>=34){
                int size=BitConverter.ToUInt16(b,p+12);
                int type=b[p+18],rate=BitConverter.ToUInt16(b,p+32);
                if(size==32767&&len>=32)size=BitConverter.ToInt32(b,p+28)&0x7fffffff;
                if(size>0)Console.WriteLine("{0}    {1} {2}    {3}    {4}    {5}",
                    Read(b,p,len,b[p+16]),Read(b,p,len,b[p+23]),Read(b,p,len,b[p+26]),
                    type==26?"DDR4":type==34?"DDR5":"Тип н/д",
                    size==65535||size==32767?"Объём н/д":((BitConverter.ToUInt16(b,p+12)&32768)!=0?(size&32767)/1024.0:size)+" МиБ",
                    rate==0||rate==65535?"Скорость н/д":rate+" МТ/с");
            }
            p+=len;
            while(p+1<n&&(b[p]!=0||b[p+1]!=0))p++;
            p+=2;
        }
    }
    static void Cache(){
        int n=0;GetLogicalProcessorInformationEx(2,IntPtr.Zero,ref n);
        if(n<=0||n>16777216)return;
        IntPtr raw=Marshal.AllocHGlobal(n);
        try{
            if(!GetLogicalProcessorInformationEx(2,raw,ref n))return;
            for(int i=0;i+8<=n;){
                int len=Marshal.ReadInt32(raw,i+4);
                if(len<8||len>n-i)break;
                if(len>=56&&Marshal.ReadByte(raw,i+8)==3){
                    ulong mask=(ulong)Marshal.ReadInt64(raw,i+40);
                    var cores=new List<int>();
                    for(int j=0;j<64;j++)if((mask&(1UL<<j))!=0)cores.Add(j);
                    Console.WriteLine("L3    {0} МиБ    группа {1}    потоки {2}",Marshal.ReadInt32(raw,i+12)/1048576.0,Marshal.ReadInt16(raw,i+48),string.Join(", ",cores));
                }
                i+=len;
            }
        }finally{Marshal.FreeHGlobal(raw);}
    }
    static void Main(string[] args){
        Console.OutputEncoding=new UTF8Encoding(false);
        Console.WriteLine("GameShift    /    Sasha Studios    /    Проверка оборудования x64\n");
        string path=@"HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\";
        Console.WriteLine(Registry.GetValue(path+@"CentralProcessor\0","ProcessorNameString","н/д"));
        Console.WriteLine("{0}   {1}    BIOS {2}",Registry.GetValue(path+"BIOS","BaseBoardManufacturer","н/д"),Registry.GetValue(path+"BIOS","BaseBoardProduct","н/д"),Registry.GetValue(path+"BIOS","BIOSVersion","н/д"));
        Cache();Ram();
        Console.WriteLine("\nСведения Windows и SMBIOS. Группа L3 не подтверждает номер CCD.\nНастройки не менялись. Передачи данных нет.");
        if(args.Length==0&&!Console.IsInputRedirected){Console.WriteLine("Нажмите Enter для выхода.");Console.ReadLine();}
    }
}