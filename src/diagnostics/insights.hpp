#pragma once
#include <array>
#include <algorithm>
#include <optional>
#include <string>
#include <cmath>
#include <vector>
#include <numeric>
#include <cwctype>
#include <cstdint>

namespace insight {
using Text=std::wstring;
using Value=std::optional<double>;
constexpr int intervals=10;
using Trace=std::array<Value,intervals>;
enum Category { Disk, Crash, Hardware, Driver, App, LogCount };
using Logs=std::array<std::optional<unsigned>,LogCount>;
struct Capture {
    Trace cpu{},fallbackCpu{},thread{},memory{},fallbackMemory{},engine{},nvidia{},temperature{},nvTemp{};
    Logs logs{};
    std::optional<bool> battery;
    unsigned hz=0,maximum=0;
    bool game=false,hasNvidia=false,monitor=false,legacyMonitor=false;
    Value package;
    Text when;
};
inline bool percent(double v){return std::isfinite(v)&&v>=0&&v<=100;}
inline void peak(Value& saved,double v){
    if(percent(v)&&(!saved||v>*saved))saved=v;
}
inline void thermal(Value& saved,double v){
    if(std::isfinite(v)&&v>0&&v<=150&&(!saved||v>*saved))saved=v;
}
inline Value used(std::uint64_t total,std::uint64_t available){
    if(!total||available>total)return {};
    return 100.*double(total-available)/double(total);
}
inline Value busy(std::uint64_t idle,std::uint64_t total,std::uint64_t nextIdle,std::uint64_t nextTotal){
    if(nextTotal<=total||nextIdle<idle||nextIdle-idle>nextTotal-total)return {};
    return used(nextTotal-total,nextIdle-idle);
}
inline bool isPackage(const Text& id,const Text& name){
    if(name!=L"CPU Package"&&name!=L"Core (Tctl/Tdie)"&&name!=L"Core (Tdie)")return false;
    if(!id.starts_with(L"/intelcpu/")&&!id.starts_with(L"/amdcpu/"))return false;
    auto begin=id.find(L'/',1)+1;
    auto end=id.find_first_not_of(L"0123456789",begin);
    if(begin==end||end==Text::npos||id.compare(end,13,L"/temperature/")!=0)return false;
    return id.size()>end+13&&id.find_first_not_of(L"0123456789",end+13)==Text::npos;
}
inline bool logical(const Text& name){
    auto sep=name.find(L',');
    return sep!=Text::npos&&sep&&sep+1<name.size()&&
        name.find_first_not_of(L"0123456789")==sep&&name.find_first_not_of(L"0123456789",sep+1)==Text::npos;
}
inline bool engine3d(Text name){
    for(auto& c:name)c=wchar_t(std::towlower(c));
    auto hash=name.find(L'#');
    if(hash!=Text::npos)name.resize(hash);
    return name.ends_with(L"_engtype_3d");
}
struct Reading {
    Trace points{};
    int count=0,high=0;
    double mean=0,maximum=0;
    bool enough()const{return count>=8;}
    bool sustained()const{return enough()&&high>=7;}
};
inline Reading read(const Trace& source,double threshold,bool degrees=false){
    Reading r;
    for(int i=0;i<intervals;i++){
        const auto v=source[i];
        if(!v||!std::isfinite(*v)||(degrees?(*v<=0||*v>150):!percent(*v)))continue;
        r.points[i]=v;r.mean+=*v;r.maximum=std::max(r.maximum,*v);++r.count;
        if(*v>=threshold)++r.high;
    }
    if(r.count)r.mean/=r.count;
    return r;
}
struct Finding {Text title,fact,why,step;};
struct Review {
    Reading cpu,thread,ram,gpu,temp;
    bool cpuAlt=false,ramAlt=false,nv=false,nvTemp=false;
    int logTypes=0;
    unsigned records=0;
    bool capped=false;
    std::vector<Finding> checks;
    Text title,step,details,when,display,energy,events,context,cpuTemp;
};
inline Text number(double v){return std::to_wstring(int(std::round(v)));}
inline Text ratio(const Reading& r){
    return std::to_wstring(r.high)+L" из "+std::to_wstring(r.count);
}
inline Text line(const Text& name,const Reading& r,const Text& source,bool degrees=false){
    Text s=name+L"   •   "+source+L"\r\n";
    if(!r.count)return s+L"Нет данных.\r\n";
    Text unit=degrees?L" °C":L"%";
    return s+L"Среднее "+number(r.mean)+unit+L", максимум "+number(r.maximum)+unit+
        L", получено "+std::to_wstring(r.count)+L" из 10 проб."+(r.enough()?L"":L" Мало данных для вывода.")+L"\r\n";
}
inline Review review(const Capture& c){
    Review r;r.when=c.when;
    // Keep one source per series. Never average different GPU measurement methods together.
    auto pick=[](const Trace& first,const Trace& second,double limit,bool& other,bool degrees=false){
        auto a=read(first,limit,degrees),b=read(second,limit,degrees);
        other=!a.enough()&&b.count>a.count;
        return other?b:a;
    };
    r.cpu=pick(c.cpu,c.fallbackCpu,90,r.cpuAlt);
    r.ram=pick(c.memory,c.fallbackMemory,90,r.ramAlt);
    r.thread=read(c.thread,95);
    r.gpu=pick(c.engine,c.nvidia,95,r.nv);
    r.temp=pick(c.temperature,c.nvTemp,0,r.nvTemp,true);
    Value package;
    if(c.package)thermal(package,*c.package);
    r.cpuTemp=package?number(*package)+L" °C":L"Нет данных";
    r.context=c.game?L"Игра из профиля работала в начале и в конце замера.":L"Не удалось подтвердить, что одна и та же игра работала в начале и в конце замера.";
    r.energy=!c.battery?L"Нет данных":*c.battery?L"От батареи":L"От сети";
    bool known=c.hz>1&&c.maximum>=c.hz;
    bool higher=known&&c.maximum-c.hz>=5;
    r.display=c.hz<=1?L"Нет данных":std::to_wstring(c.hz)+L" Гц";
    if(higher)r.display+=L"  →  "+std::to_wstring(c.maximum)+L" Гц";
    const wchar_t* labels[]={L"Диск (7, 51, 153)",L"Системный сбой (1001)",L"WHEA",L"Видеодрайвер (4101)",L"Сбой приложения (1000)"};
    auto count=[](unsigned v){return v>=500?Text(L"500+"):std::to_wstring(v);};
    Text history;
    for(int i=0;i<LogCount;i++){
        if(c.logs[i]){++r.logTypes;r.records+=std::min(500u,*c.logs[i]);r.capped|=*c.logs[i]>=500;}
        history+=Text(labels[i])+L"   •   "+(c.logs[i]?count(*c.logs[i]):L"нет данных")+L"\r\n";
    }
    r.events=!r.logTypes?L"Нет данных":std::to_wstring(r.records)+(r.capped||r.logTypes<LogCount?L"+":L"")+L" за 7 дней";
    if(r.logTypes&&r.logTypes<LogCount)r.events=L"Часть данных";
    auto log=[&](Category id,Text title,Text why,Text step){
        if(c.logs[id].value_or(0))r.checks.push_back({title,Text(labels[id])+L" за 7 дней — "+count(*c.logs[id])+L".",why,step});
    };
    log(Disk,L"Есть события диска",L"Повторы операций могут задерживать загрузку ресурсов. Одного события мало для вывода о поломке.",L"Сверьте время событий диска с зависаниями и проверьте резервную копию.");
    log(Crash,L"Windows сообщила о сбое",L"Запись отражает сбой системы. Причину нужно искать по коду ошибки.",L"Сверьте дату и код сбоя в журнале Windows «Система».");
    log(Hardware,L"Есть события WHEA",L"Windows зарегистрировала аппаратное событие. По числу записей нельзя определить неисправную деталь.",L"Откройте журнал «Система» и проверьте время и описание события WHEA.");
    log(Driver,L"Видеодрайвер перезапускался",L"На это время изображение могло замереть.",L"Сверьте время события 4101 с зависанием и запишите версию драйвера.");
    if(r.ram.sustained())r.checks.push_back({L"Мало свободной памяти",L"Занято от 90% ОЗУ в "+ratio(r.ram)+L" проб.",
        L"Дополнительные обращения к диску могут замедлить игру. Само использование файла подкачки здесь не измерялось.",
        L"Сверьте расход памяти в «Процессах» и повторите замер без лишних вкладок."});
    if(r.cpu.sustained())r.checks.push_back({L"Высокая нагрузка на CPU",L"Общая загрузка от 90% в "+ratio(r.cpu)+L" проб.",
        L"При такой нагрузке у игры может оставаться меньше времени на подготовку кадра.",
        L"В «Процессах и службах» измерьте активность во время просадки."});
    else if(r.thread.sustained())r.checks.push_back({L"Высокая нагрузка на потоки",L"Хотя бы один логический процессор занят от 95% в "+ratio(r.thread)+L" проб.",
        L"В разных пробах это могут быть разные потоки. Средняя загрузка всего CPU способна скрывать такие пики.",
        L"Повторите сцену с меньшей дальностью прорисовки и сравните 1% Low."});
    if(r.gpu.sustained())r.checks.push_back({L"Высокая нагрузка на GPU",Text(r.nv?L"Загрузка NVIDIA":L"Загрузка одного из движков 3D")+L" от 95% в "+ratio(r.gpu)+L" проб.",
        L"Это может быть обычной работой игры. Проверьте, меняется ли FPS при меньшей нагрузке на графику.",
        L"Снизьте масштаб рендера в игре и сравните FPS на том же маршруте."});
    if(c.battery.value_or(false))r.checks.push_back({L"Питание от батареи",L"Windows сообщает о питании от батареи.",
        L"При переходе на батарею могут измениться ограничения мощности.",L"Повторите сцену с подключённым питанием и сравните FPS."});
    if(higher)r.checks.push_back({L"Доступна частота выше",L"Основной экран — "+r.display+L" при том же разрешении.",
        L"Более высокая частота может сделать движение плавнее. FPS игры при этом может остаться прежним.",
        L"Проверьте доступные режимы в дополнительных параметрах дисплея Windows."});
    log(App,L"Были сбои приложений",L"В журнале есть записи для программ на этом ПК. Связь с игрой не установлена.",L"Сверьте событие 1000 в журнале «Приложение» со временем вылета.");
    if(!r.checks.empty()){r.title=r.checks.front().title;r.step=r.checks.front().step;}
    else if(!r.cpu.enough()||!r.ram.enough()||!r.gpu.enough()||!r.thread.enough()||r.logTypes<LogCount){
        r.title=L"Получена часть данных";
        r.step=L"Откройте «Все выводы», чтобы проверить источники и пропуски.";
    }else{
        r.title=L"Явных признаков перегрузки нет";
        r.step=c.game?L"Проверьте 1% Low в той же сцене в разделе «Производительность».":L"Повторите проверку во время просадки FPS в игре.";
    }
    Text s=L"GameShift 1.0 RC1   •   Проверка компьютера   •   "+c.when+L"\r\n"+r.context+L"\r\n";
    s+=L"Показатели относятся ко всему компьютеру. Сравните их с моментом просадки FPS.\r\n\r\n";
    if(r.checks.empty())s+=r.title+L". "+r.step+L"\r\n\r\n";
    size_t index=0;
    for(const auto& f:r.checks)s+=std::to_wstring(++index)+L". "+f.title+L"\r\n"+f.fact+L" "+f.why+L"\r\nЧто сделать   •   "+f.step+L"\r\n\r\n";
    s+=L"ИЗМЕРЕНИЯ   •   10 интервалов примерно по секунде\r\n";
    s+=line(L"Процессор",r.cpu,r.cpuAlt?L"Windows PDH, общий счётчик":L"Windows GetSystemTimes");
    s+=line(L"Самый загруженный поток в каждой пробе",r.thread,L"Windows PDH");
    s+=line(L"Занято ОЗУ",r.ram,r.ramAlt?L"GetPerformanceInfo":L"GlobalMemoryStatusEx");
    s+=line(r.nv?L"GPU NVIDIA":L"Движок 3D",r.gpu,r.nv?L"NVML, максимум по доступным картам NVIDIA":L"Windows PDH, наибольшее значение среди процессов и движков 3D");
    s+=line(L"Температура GPU",r.temp,r.nvTemp?L"NVML, максимум по картам NVIDIA":L"Windows WDDM, максимум по доступным адаптерам",true);
    s+=L"Пики температуры и загрузки могут относиться к разным GPU. По одному числу нельзя подтвердить перегрев.\r\n";
    if(package)s+=Text(L"Температура CPU   •   ")+(c.legacyMonitor?L"Open Hardware Monitor":L"Libre Hardware Monitor")+
        L" через WMI, последнее показание при завершении проверки — "+r.cpuTemp+L". Если процессоров несколько, выбран максимум.\r\n";
    else s+=c.monitor?L"Температура CPU   •   Нет данных. Проверьте, что в мониторе доступен датчик CPU Package или Tdie и включена публикация через WMI.\r\n":
        L"Температура CPU   •   Нет данных. Если пользуетесь Libre Hardware Monitor или Open Hardware Monitor, запустите его с доступом к WMI и повторите проверку.\r\n";
    if(!r.cpu.enough()||!r.thread.enough())s+=L"Не все счётчики CPU доступны. Сверьте графики логических процессоров в диспетчере задач.\r\n";
    if(!r.ram.enough())s+=L"Windows вернула мало данных о памяти. Сверьте вкладку «Производительность» диспетчера задач.\r\n";
    if(!r.gpu.enough())s+=L"Мало показаний GPU. Запустите 3D-сцену и проверьте график 3D в диспетчере задач.\r\n";
    if(!r.temp.enough())s+=L"Драйвер не дал достаточно показаний температуры. Сверьте датчик в программе производителя.\r\n";
    if(c.hasNvidia&&r.nv)s+=line(L"Дополнительно • движок 3D",read(c.engine,95),L"Windows PDH");
    if(c.hasNvidia&&!r.nv)s+=line(L"Дополнительно • загрузка NVIDIA",read(c.nvidia,95),L"NVML");
    if(c.hasNvidia&&!r.nvTemp)s+=line(L"Дополнительно • температура NVIDIA",read(c.nvTemp,0,true),L"NVML",true);
    if(c.hasNvidia)s+=L"Обнаружен адаптер NVIDIA. Пробы NVML по загрузке и температуре — "+std::to_wstring(read(c.nvidia,95).count)+L" и "+std::to_wstring(read(c.nvTemp,0,true).count)+L" из 10.\r\n";
    s+=L"\r\nОСНОВНОЙ ЭКРАН   •   "+r.display+L"\r\n";
    if(!known)s+=L"Полный список режимов недоступен. Проверьте его в параметрах экрана.\r\n";
    s+=L"ПИТАНИЕ   •   "+r.energy+L"\r\n\r\nЖУРНАЛЫ WINDOWS   •   последние 7 дней\r\n"+history;
    s+=L"\r\nНаблюдения получены из Windows и драйверов. Возможные причины требуют проверки. Пороги GameShift служат подсказкой. Для вывода о нагрузке нужно 8 доступных проб и минимум 7 высоких из 10. Настройки не менялись.";
    r.details=std::move(s);return r;
}
}
