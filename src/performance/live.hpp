#pragma once
#include "../recovery/trace.hpp"
#include "../profiles/games.hpp"
#include "events.hpp"
#include <atomic>
namespace trace {
inline atomic_bool cancel=false;
struct Reader {
    capture::Stream stream;
    DWORD game=0;
    static void WINAPI receive(EVENT_RECORD* row) noexcept {
        auto& self=*static_cast<Reader*>(row->UserContext);
        if(self.stream.invalid)return;
        try{self.consume(*row);}catch(...){self.stream.invalid=true;}
    }
    void consume(const EVENT_RECORD& e){
        auto& h=e.EventHeader;
        auto event=h.EventDescriptor.Id;
        if(h.EventDescriptor.Version!=0||!e.UserData)return;
        auto data=static_cast<const BYTE*>(e.UserData);
        auto u32=[&](size_t at){uint32_t x;memcpy(&x,data+at,4);return x;};
        if(!game&&IsEqualGUID(h.ProviderId,net)&&e.UserDataLength>=8){
            stream.network(event,u32(0),u32(4));
        }else if(game&&h.ProcessId==game&&IsEqualGUID(h.ProviderId,dxgi)){
            if(event==42){
                size_t width=(h.Flags&EVENT_HEADER_FLAG_32_BIT_HEADER)?4:8;
                if(e.UserDataLength<width+8){stream.invalid=true;return;}
                uint64_t chain=0;memcpy(&chain,data,width);
                stream.begin(h.ThreadId,chain,h.TimeStamp.QuadPart,u32(width+4));
            }else if(event==43&&e.UserDataLength>=4)stream.finish(h.ThreadId,u32(0));
        }
    }
};
inline S error(DWORD code){
    if(code==ERROR_ACCESS_DENIED)return L"Windows не разрешила запись ETW. Права не повышались. Для кадров доступен импорт CSV.";
    return L"Нет достоверного результата ETW. Код Windows "+to_wstring(code)+L". Проверьте доступность поставщика и потери событий.";
}
struct Recording { S path; optional<lab::Sample> sample; };
inline S measure(const Settings& prefs,bool frames,Recording& recording){
    auto before=processes();Reader reader;S gameName;
    if(frames){
        for(auto& p:before)if(!detect(prefs,{p}).empty()){
            if(reader.game)return L"Для измерения оставьте один активный процесс из игровых профилей.";
            reader.game=p.pid;gameName=p.name;recording.path=p.path;
        }
        if(!reader.game)return L"Добавьте EXE игры в профили и запустите её.";
    }
    Controller control;
    if(auto code=control.start(frames))return error(code);
    EVENT_TRACE_LOGFILEW log{};
    log.LoggerName=control.name.data();
    log.ProcessTraceMode=PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_EVENT_RECORD|PROCESS_TRACE_MODE_RAW_TIMESTAMP;
    log.EventRecordCallback=Reader::receive;log.Context=&reader;
    TRACEHANDLE session=OpenTraceW(&log);
    if(session==INVALID_PROCESSTRACE_HANDLE)return error(GetLastError());
    LARGE_INTEGER hz{},start{},end{};
    QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&start);
    auto worker=async(launch::async,[session]()mutable{return ProcessTrace(&session,1,nullptr,nullptr);});
    for(int i=0;i<(frames?600:50)&&!cancel;i++){
        if(WaitForSingleObject(control.child,100)!=WAIT_TIMEOUT)break;
    }
    QueryPerformanceCounter(&end);
    auto code=control.finish();
    if(worker.wait_for(chrono::seconds(3))!=future_status::ready){
        CloseTrace(session);worker.wait();return error(ERROR_TIMEOUT);
    }
    auto rc=worker.get();CloseTrace(session);
    if(cancel)return L"Измерение отменено.";
    if(code||rc||reader.stream.invalid||log.EventsLost||hz.QuadPart<=0)return error(code?code:rc?rc:ERROR_INVALID_DATA);
    auto after=processes();
    auto identify=[&](DWORD pid)->S{
        for(auto& p:before)if(p.pid==pid)
            for(auto& q:after)if(q.pid==pid&&p.stamp==q.stamp&&p.path==q.path)return p.name;
        return {};
    };
    if(frames){
        if(identify(reader.game).empty())return L"Игра завершилась или процесс изменился. Замер отклонён.";
        auto sample=reader.stream.metrics(double(hz.QuadPart));
        if(!sample)return L"Нужна одна цепочка DXGI и минимум 1000 корректных интервалов. Возможны другая графическая API, несколько окон или недостаток кадров.";
        recording.sample=sample;
        auto r=*sample;
        return gameName+L"    •    DXGI Present    "+num(r.seconds,1)+L" с\r\n\r\nСредний FPS    "+num(r.fps,2)+L"\r\n1% Low    "+num(r.low,2)+L"\r\n0,1% Low    "+num(r.rare,2)+L"\r\nМедиана    "+num(r.median,2)+L" мс\r\np95    "+num(r.p95,2)+L" мс\r\np99    "+num(r.p99,2)+L" мс\r\nДлинные кадры    "+to_wstring(r.stalls)+L"\r\n\r\nУчтены успешные вызовы Present. Число фактически показанных кадров может отличаться.";
    }
    double dt=double(end.QuadPart-start.QuadPart)/double(hz.QuadPart);
    if(dt<4.8||reader.stream.bytes.empty())return L"Нет доступных событий TCP/UDP за интервал. Скорости не определены.";
    S out=L"TCP и UDP    •    "+num(dt,2)+L" с    •    приём / отдача / всего\r\n";
    vector<pair<DWORD,capture::Volume>> rows(reader.stream.bytes.begin(),reader.stream.bytes.end());
    sort(rows.begin(),rows.end(),[](auto& a,auto& b){return a.second.rx+a.second.tx>b.second.rx+b.second.tx;});
    for(auto& [pid,v]:rows){
        S name=identify(pid);
        if(name.empty())name=L"Процесс не подтверждён";
        out+=L"\r\n"+name+L"    PID "+to_wstring(pid)+L"\r\n"+num(double(v.rx)*8e-6/dt,3)+L" / "+num(double(v.tx)*8e-6/dt,3)+L" Мбит/с    •    "+num(double(v.rx+v.tx)/1048576.,3)+L" МиБ\r\n";
    }
    return out;
}
}