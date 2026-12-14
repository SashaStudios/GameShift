#include "../network/connections.hpp"
#include "../performance/html.hpp"
#include "../performance/import.hpp"
#include "../recovery/worker.hpp"
#include "../performance/background.hpp"
#include "profiles.hpp"
#include "reader.hpp"
#include "../performance/live.hpp"
#include "../services/tasks.hpp"
#include "../services/client.hpp"
#include "../hardware/inventory.hpp"
#include "../network/monitor.hpp"
#include "../diagnostics/scan.hpp"
#include "../performance/frames.hpp"
#include "../performance/load.hpp"
#include "../feedback/report.hpp"
#include "../recovery/session.hpp"

namespace {
const wchar_t* pages[]={L"Главная",L"Оптимизация",L"Процессы и службы",L"Интернет",L"Диагностика",L"Производительность",L"Игровые профили",L"История изменений",L"Настройки",L"О программе"};
vector<vector<S>> actions={
    {L"Оптимизировать",L"Проверить компьютер",L"Восстановить",L"Игровые службы"},
    {L"Безопасный режим",L"Фоновая задача",L"Восстановить",L"Игровые службы"},
    {L"Память",L"Службы",L"Планировщик",L"Нагрузка за 3 с",L"Игровые службы"},
    {L"Измерить трафик",L"Проверить IPv4",L"По программам",L"Соединения"},
    {L"Начать проверку",L"Оборудование",L"События Windows",L"По потокам"},
    {L"До • CSV",L"После • CSV",L"Сравнить",L"Сбросить",L"FPS • 60 с",L"Экспорт CSV"},
    {L"Добавить игру",L"Удалить профиль",L"Включить авто",L"Только вручную"},
    {L"Обновить",L"Восстановить",L"Игровые службы"},
    {L"Сменить тему",L"Открыть папку",L"Ресурсы GameShift"},
    {L"GitHub",L"Сообщить о сбое",L"Предложить идею",L"Версии",L"Отчёт"}
};
constexpr UINT trayEvent=WM_APP+10;
HWND win,body,field,statusBar;
Style theme;
svc::Client serviceMode;
bool servicePage=false;
int returnPage=0;
const vector<S> serviceActions{L"Остановить",L"Обновить",L"Восстановить",L"Назад"};
ProfileView libraryView;
SelfPriority priority;
worker::Session task;
Transaction<SelfPriority> session{priority};
Settings settings;
bool prefsOK=false,autoStarted=false,autoPresent=false,suppressed=false,trayOK=false;
int page=0,jobPage=-1;
S games,video,loadText,summary,notice,plan=L"Безопасный режим\r\n\r\nПриоритет GameShift изменится с «Обычный» на «Ниже обычного». Окно может отвечать медленнее. После выхода из последней игры исходный приоритет восстановится.\r\n\r\nЭтот план не меняет другие программы, службы или сетевые настройки.";
Load meter;
lab::Series series;
insight::Progress checkProgress;
optional<insight::Review> pendingReview;
bool checking=false;
future<S> job;
array<S,10> results;
bool tracing=false;
trace::Recording recording;
int liveGroup=0;
optional<lab::Series> imported;
UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
array<int,10> tabs{-1,-1,0,-1,-1,-1,-1,-1,-1,-1};
bool plainText=false;
HWND reader=nullptr;
void buildBoard(const S& raw){
    auto& b=theme.board;
    b.clearPage();
    int mode=tabs[page];
    if(raw.empty())return;
    if(raw==L"Идёт проверка…"||raw==L"Ожидание ответов ICMP…"||raw==L"Измерение трафика по процессам…"){
        b.cover(raw,L"Можно перейти в другой раздел. Результат появится здесь.",L"СБОР ДАННЫХ",L"\uE823",2);
    }else if(servicePage){
        bool concern=serviceMode.blocked()||serviceMode.warning;
        b.cover(serviceMode.heading(),serviceMode.hint(),serviceMode.active()?L"СЛУЖБЫ    /    КОНТРОЛЬ ВОЗВРАТА":L"ВРЕМЕННАЯ ОСТАНОВКА    /    ДО ВЫХОДА ИЗ ИГРЫ",
                L"\uE945",concern?3:serviceMode.holding()?1:0);
    }else switch(page){
    case 0:{
        b.tile(L"Процессор",theme.processor,L"\uE950");
        auto gpu=sheet::lines(video);
        for(auto& item:gpu){
            auto [adapter,capacity]=sheet::cut(item,L"   •   выделено ");
            if(adapter.starts_with(L"Видео   н/д"))adapter=L"Нет данных";
            if(!capacity.empty()&&capacity!=L"0 МиБ")adapter+=L"  ·  "+capacity;
            b.tile(L"Видеокарта",adapter,L"\uE7F4",1);
        }
        b.tile(L"Память, доступная системе",theme.memory,L"\uE9D9",2);
        b.tile(L"Основной экран",theme.screen,L"\uE7F4",0);
        if(theme.diagnostics.last){
            auto& d=*theme.diagnostics.last;
            b.card(d.title,d.step,L"\uE9D5",1,104);
        }else b.card(L"Диагностика компьютера",L"Проверьте нагрузку, температуру и события Windows во время игры.",L"\uE9D5",1,104);
        break;
    }
    case 1:
        b.cover(L"Ресурсы во время игры",L"Управляйте приоритетом приложений и работой выбранных служб.",L"ОПТИМИЗАЦИЯ    /    С ПОДТВЕРЖДЕНИЕМ",L"\uE945");
        b.card(L"Безопасный режим",L"Снижает приоритет только у GameShift. Его окно может отвечать медленнее. Приоритет игры и служб останется прежним.",L"\uE73E",1,200);
        b.card(L"Фоновая задача",task.status()+L" В ручном режиме можно временно снизить приоритет одной операции 7-Zip или HandBrake.",L"\uE8A5",2,201);
        b.card(L"Игровые службы",L"Выберите службы для временной остановки. Настройки запуска останутся прежними.",L"\uE713",0,203);
        b.card(L"Восстановить приоритет и службы",L"Завершите текущий сеанс вручную или выйдите из игры. Результат появится в истории.",L"\uE81C",0,202);
        break;
    case 2:b.process(raw,mode);break;
    case 3:
        if(mode>=0){b.network(raw,mode);break;}
        b.cover(L"Как работает сеть?",L"Проверьте скорость передачи данных и время ответа выбранного узла.",L"ПОДКЛЮЧЕНИЕ    /    ИЗМЕРЕНИЯ",L"\uE774",2);
        b.card(L"Приём и передача",L"Посмотрите текущую скорость на каждом активном сетевом адаптере.",L"\uE896",1,200);
        b.card(L"Задержка и потери",L"Введите IPv4-адрес и нажмите Enter, чтобы отправить 10 запросов.",L"\uE823",0,93);
        b.card(L"Трафик приложений",L"За 5 секунд измерьте трафик каждой программы.",L"\uE9D9",2,202);
        b.card(L"Соединения",L"Посмотрите подключения TCP и открытые точки UDP по программам.",L"\uE8A5",0,203);
        break;
    case 4:b.diagnostics(raw,theme.diagnostics.raw?mode:0);break;
    case 5:b.lab(raw);break;
    case 6:{
        auto items=sheet::lines(raw);
        if(items.size()==1)b.note(items[0]);
        else if(items.size()>=2)b.card(items[0],items[1],L"\uE7FC",1);
        break;
    }
    case 7:{
        auto [log,serviceLog]=sheet::cut(raw,L"\r\n\r\nИгровые службы\r\n");
        b.history(log);
        b.card(L"Игровые службы",serviceLog,L"\uE713",serviceMode.blocked()?3:1,202);
        if(b.rows.size()>3)rotate(b.rows.begin()+1,b.rows.end()-1,b.rows.end());
        break;
    }
    case 8:{
        b.cover(L"Оформление и работа в фоне",L"Настройки сохраняются в вашем профиле Windows.",L"ПАРАМЕТРЫ    /    GAMESHIFT",L"\uE713");
        if(mode==2){
            auto lines=sheet::lines(raw);
            if(lines.size()>=3){
                b.card(L"Нагрузка GameShift",lines[0],L"\uE9D9",1);
                for(size_t i=1;i<lines.size();i++)b.note(sheet::readable(lines[i]));
            }else b.note(raw);
        }
        b.card(settings.dark?L"Тёмная тема":L"Светлая тема",settings.dark?L"Переключиться на светлое оформление.":L"Переключиться на тёмное оформление.",settings.dark?L"\uE708":L"\uE706",0,200);
        b.card(L"Игровые профили",settings.automatic?L"Автоматический режим. Выберите игры для ручного запуска.":L"Ручной режим. Откройте профили, чтобы включить автозапуск.",L"\uE7FC",1,106);
        b.card(L"Папка GameShift",L"Откройте папку с настройками, журналом и сохранёнными отчётами.",L"\uE8B7",2,201);
        b.card(L"Сворачивание и выход",L"Сверните окно в трей или закройте его, чтобы завершить сеанс.",L"\uE737",4);
        break;
    }
    case 9:
        b.cover(L"GameShift",L"Игровые профили, диагностика компьютера и сравнение FPS.",L"SASHA STUDIOS    /    1.0 RC1",L"\uE7FC");
        b.card(L"Конфиденциальность",L"Автоматической отправки данных нет. Просмотрите отчёт перед сохранением. В нём нет имён игр и путей к файлам.",L"\uE72E",1,204);
        b.card(L"Обратная связь",L"Сообщения об ошибках и предложения на GitHub видны всем. Не прикладывайте личные данные.",L"\uE8BD",2,201);
        b.card(L"Версии программы",L"Открыть страницу выпусков на GitHub. Установка обновлений вручную.",L"\uE895",0,203);
        break;
    }
    InvalidateRect(reader,nullptr,FALSE);
}
LRESULT CALLBACK reportChanged(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(h,reportChanged,1);
    auto result=DefSubclassProc(h,msg,w,l);
    if(msg==WM_SETTEXT&&result&&reader)buildBoard(l?reinterpret_cast<const wchar_t*>(l):L"");
    return result;
}
void overview(){
    MEMORYSTATUSEX data{sizeof(data)};
    theme.memory=L"Нет данных";
    if(GlobalMemoryStatusEx(&data)&&data.ullTotalPhys){
        theme.memory=num(data.ullTotalPhys/1073741824.,1)+L" ГиБ";
        replace(theme.memory.begin(),theme.memory.end(),L'.',L',');
    }
    DEVMODEW now{};now.dmSize=sizeof(now);
    theme.screen=L"Нет данных";
    if(EnumDisplaySettingsW(nullptr,ENUM_CURRENT_SETTINGS,&now)){
        theme.screen=num(now.dmPelsWidth)+L" × "+num(now.dmPelsHeight);
        if(now.dmDisplayFrequency>1)theme.screen+=L"  ·  "+num(now.dmDisplayFrequency)+L" Гц";
    }
}

void show(S);
void displayResult(S result){
    results[page]=move(result);
    show(results[page]);
}
NOTIFYICONDATAW tray{sizeof(tray)};
void info(S s){MessageBoxW(win,s.c_str(),L"GameShift",MB_OK|MB_ICONINFORMATION);}
bool ask(S s){return MessageBoxW(win,s.c_str(),L"GameShift",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;}
void show(S s){SetWindowTextW(body,s.c_str());}
void updateText(int id,const S& text){
    HWND c=GetDlgItem(win,id);
    wchar_t previous[512]{};
    GetWindowTextW(c,previous,512);
    if(text!=previous){
        SetWindowTextW(c,text.c_str());InvalidateRect(c,nullptr,FALSE);
    }
}
void refresh(){
    if(IsIconic(win))return;
    S state=!priority.valid||session.blocked||task.blocked?L"Оптимизация заблокирована. Откройте историю.":task.active()?task.status():session.active?L"Приоритет GameShift снижен":L"Без изменений";
    if(!prefsOK)state+=L"   •   Настройки не прочитаны";
    if(serviceMode.blocked())state=L"Проверьте службы";
    else if(serviceMode.active())state=serviceMode.holding()?L"Службы на паузе":L"Контроль служб";
    theme.state=state.size()>30?S(!prefsOK?L"Проверьте настройки":task.active()?L"Задача в фоне":L"Проверьте историю"):state;theme.warning=!priority.valid||session.blocked||task.blocked||!prefsOK||serviceMode.blocked();
    updateText(91,S(servicePage?L"Игровые службы":pages[page])+L"     /     "+state);
    if(page==0){
        bool empty=settings.games.empty();
        theme.mode=settings.automatic?L"АВТОМАТИЧЕСКИЙ РЕЖИМ":L"РУЧНОЙ РЕЖИМ";
        theme.profile=games.empty()?(empty?L"Добавьте первую игру":L"Ожидание игры"):games;
        theme.tip=empty?L"Открыть игровые профили  →":games.empty()?L"Игр в профилях   ·   "+to_wstring(settings.games.size())+L"     Открыть  →":L"Игра запущена   •   Все профили  →";
        theme.levels={meter.system,meter.ram,meter.app};
        theme.details={L"Загрузка всех ядер",meter.used,L"Память  •  "+meter.working};
        for(auto& text:theme.details)replace(text.begin(),text.end(),L'.',L',');
        theme.pressure=meter.ram>=90||!notice.empty();
        theme.advice=!notice.empty()?notice:meter.ram>=90?L"Мало памяти. Проверьте фоновые приложения.":theme.diagnostics.last?(theme.expanded?L"Последняя проверка   ·   "+theme.diagnostics.last->when.substr(min<size_t>(11,theme.diagnostics.last->when.size())):theme.diagnostics.last->title):summary.empty()?L"":L"Результаты проверки в разделе «Диагностика»";
        updateText(96,L"Мой компьютер   "+theme.advice);
        updateText(94,theme.mode+L"   "+theme.profile+L"   "+theme.tip);
        SetDlgItemTextW(win,95,loadText.c_str());

        InvalidateRect(GetDlgItem(win,95),nullptr,FALSE);
        static S previous;
        S data=L"Процессор   ·   "+theme.processor+L"\r\nВидеокарта   ·   "+video+
            L"Память, доступная системе   ·   "+theme.memory+L"\r\nОсновной экран   ·   "+theme.screen+
            (summary.empty()?L"\r\n\r\nДля проверки нагрузки нажмите «Проверить компьютер».":L"\r\n\r\n"+summary);
        if(previous!=data||!GetWindowTextLengthW(body)){show(data);previous=data;}
    }
}
template<class F> void schedule(F fn){
    if(job.valid()){info(L"Дождитесь окончания предыдущей проверки.");return;}
    jobPage=page;displayResult(L"Идёт проверка…");
    job=async(launch::async,[fn](){
        auto hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(FAILED(hr))return S(L"Служба COM недоступна.");
        S result;
        try{result=fn();}catch(...){result=L"Не удалось получить данные.";}
        CoUninitialize();return result;
    });
}
void savePrefs(Settings next){
    if(!prefsOK||!saveFile(next.path,next.json())){info(L"Настройки не сохранены. Проверьте доступ к папке GameShift.");return;}
    settings=next;
}
S taskDetails(){
    return plan+L"\r\n\r\nРУЧНОЙ РЕЖИМ\r\n\r\n"+task.status()+
        L"\r\n\r\nВо время игры нажмите «Фоновая задача». Можно временно снизить приоритет одной операции 7-Zip (7zG.exe) или HandBrake (HandBrake.Worker.exe) из Program Files. Другие процессы исключены. Отключите автоматический режим в профилях перед ручной настройкой.\r\n\r\nВ разделе «Игровые службы» можно временно остановить выбранные службы для всех пользователей компьютера. Кнопка «Восстановить» в разделе «Оптимизация» возвращает исходный приоритет и запускает возврат служб.";
}
void checkTask(){
    if(task.active()&&(games.empty()||!task.healthy())){
        task.stop();
        if(page==1&&!servicePage)show(taskDetails());
        if(task.blocked)info(task.status());
    }
}
void scan(){
    auto list=processes(&settings);
    games=detect(settings,list);
    libraryView.activity(profiles::running(settings,list));
    bool available=settings.automatic&&!detect(settings,list,true).empty();
    checkTask();
    if(games.empty()){suppressed=false;notice.clear();}
    if(session.active&&!session.blocked&&(games.empty()||(autoStarted&&!available)))session.restore();
    if(!session.active)autoStarted=false;
    if(!serviceMode.blocked()&&available&&!autoPresent&&!task.active()&&!task.blocked&&!suppressed&&!session.active&&!session.blocked){
        autoStarted=session.start(true);
        if(!autoStarted){suppressed=true;notice=L"Автозапуск пропущен. Проверьте историю.";}
    }
    autoPresent=available;
    refresh();
}
void stop(){
    serviceMode.stop();
    suppressed=true;
    if(task.active())task.stop();
    else if(task.blocked)task.inspect();
    if(task.blocked)info(task.status());
    if(page==1&&!servicePage)show(taskDetails());
    if(!session.restore())info(L"Восстановление не подтверждено. Проверьте журнал и закройте GameShift. Приоритет действует только до выхода из процесса.");
    refresh();
}
void start(){
    scan();
    if(serviceMode.blocked()){info(serviceMode.hint());return;}
    if(task.active()||task.blocked||session.active||session.blocked||!priority.valid){info(L"Откройте историю и проверьте, восстановлен ли исходный приоритет.");return;}
    if(games.empty()){info(L"Добавьте исполняемый файл игры в профили и запустите её.");return;}
    auto before=games;
    if(!ask(games+L"\r\n\r\n"+plan+L"\r\n\r\nПрименить?"))return;
    if(detect(settings,processes())!=before){info(L"Список игр изменился. Повторите проверку.");return;}
    autoStarted=false;
    if(!session.start(true))info(L"Операция не подтверждена. Проверьте журнал и исходный приоритет.");
    refresh();
}
bool eligible(const Proc& candidate,const vector<Proc>& list){
    if(!detect(settings,{candidate}).empty())return false;
    for(auto& other:list){
        if(other.pid==candidate.parent&&!detect(settings,{other}).empty())return false;
        if(other.parent==candidate.pid)return false;
    }
    return true;
}
void chooseTask(){
    if(serviceMode.blocked()){info(serviceMode.hint());return;}
    scan();
    if(!prefsOK||!priority.valid||task.blocked||session.blocked||task.active()||session.active||settings.automatic){
        info(L"Проверьте историю, восстановите текущую сессию и отключите автоматический режим в игровых профилях.");return;
    }
    if(games.empty()){info(L"Добавьте игру в профили и запустите её.");return;}
    auto list=processes();
    vector<worker::Target> options;
    HMENU menu=CreatePopupMenu();
    if(!menu)return;
    for(unsigned kind:{1u,2u}){
        auto path=worker::supported(kind);
        for(auto& p:list){
            if(path.empty()||_wcsicmp(path.c_str(),p.path.c_str())||!eligible(p,list))continue;
            worker::Target t{p.pid,p.stamp,kind};
            trace::Handle h(t.open());
            if(!t.matches(h.value)||!t.background()||GetPriorityClass(h.value)!=NORMAL_PRIORITY_CLASS)continue;
            S label=p.name+L"   •   PID "+to_wstring(p.pid);
            if(AppendMenuW(menu,MF_STRING,options.size()+1,label.c_str()))options.push_back(t);
        }
    }
    if(options.empty()){
        DestroyMenu(menu);
        info(L"Нет подходящих задач. Нужна работающая операция 7-Zip или HandBrake из Program Files с обычным приоритетом, без дочерних процессов и прав администратора. Запускайте GameShift обычным способом.");return;
    }
    RECT pos{};GetWindowRect(GetDlgItem(win,201),&pos);
    auto selected=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,pos.left,pos.bottom,0,win,nullptr);
    DestroyMenu(menu);
    if(selected<=0||size_t(selected)>options.size())return;
    auto t=options[selected-1];
    auto before=games;
    if(!ask(L"Игры: "+before+L"\r\n\r\n"+worker::supported(t.kind)+L"   PID "+to_wstring(t.pid)+
        L"\r\n\r\nСнизить приоритет с обычного до «Ниже обычного»? Задача продолжит работу, но может выполняться дольше. После выхода из последней игры или закрытия GameShift приоритет вернётся. Для аварийного отката запустится второй процесс GameShift. Подтверждение действует только на этот запуск."))return;
    auto now=processes();
    if(before!=detect(settings,now)||none_of(now.begin(),now.end(),[&](auto& p){
        return p.pid==t.pid&&p.stamp==t.stamp&&eligible(p,now);
    })){info(L"Состав процессов изменился. Повторите выбор.");return;}
    if(!task.start(t,true))info(task.blocked?task.status():L"Задача недоступна или восстановитель не готов. Приоритет не подтверждён.");
    scan();show(taskDetails());
}
void layout(){
    RECT r;GetClientRect(win,&r);auto px=[](int v){return theme.px(v);};
    int height=int(r.bottom);
    theme.origin=max(0,(int(r.right)-px(1580))/2);
    int left=theme.origin+px(254),width=max(100,int(r.right)-theme.origin-left-px(26));
    theme.section=page;
    theme.activeTab=page==4&&!theme.diagnostics.raw?-1:tabs[page];
    const bool hasBoard=page==0?theme.expanded:page==4?theme.diagnostics.textMode():page==5?theme.performance.details:true;
    if(!hasBoard)plainText=false;
    auto place=[](int id,int x,int y,int w,int h){
        HWND c=GetDlgItem(win,id);SendMessageW(c,WM_SETFONT,WPARAM(theme.font),FALSE);
        MoveWindow(c,x,y,w,max(1,h),FALSE);
    };
    place(90,theme.origin+px(15),px(10),px(222),px(58));
    bool showBrand=height>=px(663);
    int step=clamp((height-px(103))/10,px(36),px(52));
    for(int i=0;i<10;i++){
        int y=px(81)+step*i+(i>=8?px(12):0);
        if(i>=8&&showBrand)y=height-px(67)-(10-i)*step;
        place(100+i,theme.origin+px(14),y,px(216),step-px(4));
    }
    place(153,theme.origin+px(18),height-px(58),px(201),px(42));
    ShowWindow(GetDlgItem(win,153),showBrand?SW_SHOW:SW_HIDE);
    place(91,left,px(13),width-px(hasBoard?172:54),px(53));
    place(151,left+width-px(161),px(20),px(109),px(40));
    updateText(151,plainText?L"Карточки":L"Текст");
    ShowWindow(GetDlgItem(win,151),hasBoard?SW_SHOW:SW_HIDE);
    place(97,left+width-px(40),px(20),px(40),px(40));
    updateText(97,settings.dark?L"Светлая тема":L"Тёмная тема");
    actions[0][0]=settings.games.empty()?L"Добавить игру":L"Оптимизировать";
    auto& diag=theme.diagnostics;
    actions[4][0]=diag.busy?(diag.stopping?L"Останавливаем…":L"Остановить"):diag.last?L"Проверить снова":L"Начать проверку";
    actions[8][0]=settings.dark?L"Светлая тема":L"Тёмная тема";
    const auto& commands=servicePage?serviceActions:actions[page];
    int n=int(commands.size());
    int cols=n;
    int top=px(78),banner=theme.expanded?clamp(height/6,px(82),px(164)):clamp(height/4,px(116),px(286));
    place(94,left,top,width,banner);
    if(!page)top+=banner+px(14);
    for(int i=0;i<6;i++){
        auto c=GetDlgItem(win,200+i);
        if(i<n){
            EnableWindow(c,TRUE);
            SetWindowTextW(c,commands[i].c_str());
            int pitch=width+px(10),col=i%cols;
            place(200+i,left+col*pitch/cols,top+px(52*(i/cols)),(col+1)*pitch/cols-col*pitch/cols-px(10),px(43));
        }
        ShowWindow(c,i<n?SW_SHOW:SW_HIDE);
    }
    if(servicePage){
        EnableWindow(GetDlgItem(win,200),!serviceMode.active()&&!serviceMode.blocked()&&serviceMode.selected!=0);
        EnableWindow(GetDlgItem(win,202),serviceMode.active()?(!serviceMode.closing&&!serviceMode.recovering):
            serviceMode.valid&&serviceMode.record.pending!=0);
    }
    ShowWindow(field,page==3?SW_SHOW:SW_HIDE);
    place(152,left,px(134),width-px(196),px(42));
    ShowWindow(GetDlgItem(win,152),page==3?SW_SHOW:SW_HIDE);
    place(93,left+width-px(184),px(144),px(184),px(23));
    SendMessageW(field,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(10),px(10)));
    int y=top+px(56+52*((n-1)/cols));
    if(!page){
        int cards=clamp(height/(theme.expanded?6:5),px(96),px(192));
        y=top+px(61);
        place(95,left,y,width,cards);
        y+=cards+px(9);
        place(96,left,y,width-px(115),px(37));
        place(99,left+width-px(112),y,px(112),px(37));
        updateText(99,theme.expanded?L"Свернуть":L"Подробнее");
        y+=px(37);
        place(98,left,y,width,min(px(311),height-y-px(20)));
    }
    for(int id:{94,95,96,99})ShowWindow(GetDlgItem(win,id),page?SW_HIDE:SW_SHOW);
    ShowWindow(GetDlgItem(win,98),page==0&&!theme.expanded?SW_SHOW:SW_HIDE);

    libraryView.layout(theme,page==6,left,width,height);
    const bool labPage=page==5;
    auto& view=theme.performance;
    if(labPage){
        int footer=height-px(60);
        place(130,left,y,width,footer-y-px(4));
        const int pitch=width+px(10);
        for(int i=0;i<3;i++)place(131+i,left+i*pitch/3,footer,(i+1)*pitch/3-i*pitch/3-px(10),px(40));
        updateText(130,view.hint());
        updateText(131,view.details?L"Показать график":L"Все замеры");
        bool any=!series.runs[0].empty()||!series.runs[1].empty();
        EnableWindow(GetDlgItem(win,132),any&&!view.busy);
        EnableWindow(GetDlgItem(win,133),view.data.compared&&!view.busy);
        EnableWindow(GetDlgItem(win,205),any&&!view.busy);
        EnableWindow(GetDlgItem(win,203),any&&!view.busy);
        EnableWindow(GetDlgItem(win,202),view.data.state==lab::Series::State::ready&&!view.busy);

    }
    for(int id:{130,131,132,133})ShowWindow(GetDlgItem(win,id),labPage&&(id!=130||!view.details)?SW_SHOW:SW_HIDE);
    if(page==4){
        int footer=height-px(60);
        place(140,left,y,width,footer-y-px(4));
        const int pitch=width+px(10);
        for(int i=0;i<3;i++)place(141+i,left+i*pitch/3,footer,(i+1)*pitch/3-i*pitch/3-px(10),px(40));
        updateText(140,diag.heading()+L"   "+diag.hint());
        updateText(141,diag.textMode()?L"К сводке":L"Все выводы");
        updateText(142,diag.details&&plainText?L"Сохранить TXT":L"Отчёт TXT");
        EnableWindow(GetDlgItem(win,141),!diag.busy&&(diag.raw||diag.last.has_value()));
        EnableWindow(GetDlgItem(win,142),!diag.busy&&diag.last.has_value()&&!diag.raw);
        EnableWindow(GetDlgItem(win,200),!diag.stopping);
        for(int id=201;id<=203;id++)EnableWindow(GetDlgItem(win,id),!diag.busy);

    }
    for(int id:{140,141,142,143})ShowWindow(GetDlgItem(win,id),page==4&&(id!=140||!diag.textMode())?SW_SHOW:SW_HIDE);
    if(page==6){
        y=height-px(100);
        libraryView.selection(settings);
    }else if(page==3)y+=px(54);
    const int bottom=height-px((labPage||page==4)?70:20);
    place(92,left,y,width,bottom-y);
    int heroHeight=clamp((bottom-y)*3/10,px(132),px(194));
    place(150,left,y,width,servicePage?heroHeight:bottom-y);
    for(svc::Word i=0;i<svc::count;i++){
        int id=160+int(i);
        auto control=GetDlgItem(win,id);
        if(servicePage){
            auto& row=theme.serviceRows[i];
            row.title=svc::rules[i].name;row.hint=svc::rules[i].effect;row.status=serviceMode.status(i);
            row.chosen=(serviceMode.selected&svc::bit(i))!=0;
            row.enabled=serviceMode.canPick(i);row.review=(serviceMode.record.pending&svc::bit(i))!=0;
            updateText(id,row.title+L"   ·   "+row.status+L"   ·   "+row.hint);
            int pitch=bottom-y-heroHeight,gap=px(10);
            place(id,left,y+heroHeight+pitch*int(i)/3+gap,width,pitch*int(i+1)/3-pitch*int(i)/3-gap);
            EnableWindow(control,row.enabled);
        }
        ShowWindow(control,servicePage&&!plainText?SW_SHOW:SW_HIDE);
    }
    ShowWindow(body,hasBoard&&plainText?SW_SHOW:SW_HIDE);
    ShowWindow(reader,hasBoard&&!plainText?SW_SHOW:SW_HIDE);
    RECT textBox{px(16),px(10),width-px(16)-GetSystemMetricsForDpi(SM_CXVSCROLL,theme.dpi),bottom-y-px(8)};
    SendMessageW(body,EM_SETRECTNP,0,LPARAM(&textBox));
    RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
void selectPage(int,bool=false);
void swapTheme(){
    auto next=settings;next.dark=!next.dark;
    savePrefs(next);
    theme.init(win,settings.dark);layout();if(page==8)selectPage(8);
}
S stats(){
    S s=series.livePath.empty()?L"PresentMon   •   время между вызовами Present в миллисекундах\r\n":L"Замеры DXGI за 60 секунд   •   успешные вызовы Present\r\n";
    s+=L"\r\nЗаписано до изменения — "+to_wstring(series.runs[0].size())+L", после — "+to_wstring(series.runs[1].size())+L". Нужно минимум по три замера.\r\n";
    if(series.runs[0].empty()&&series.runs[1].empty())
        return s+L"\r\n1. Добавьте игру в профили и пройдите выбранную сцену один раз.\r\n\r\n2. Нажмите «FPS • 60 с» или загрузите запись PresentMon. Чередуйте замеры до и после изменения.\r\n\r\n3. Нажмите «Сравнить». Сохраните таблицу через «Экспорт CSV» до выхода из программы.";
    for(int i=0;i<2;i++){
        s+=i?L"\r\nПОСЛЕ\r\n":L"\r\nДО\r\n";
        size_t number=0;
        for(auto r:series.runs[i])s+=L"№ "+to_wstring(++number)+L"     "+num(r.seconds,1)+L" с    "+num(r.fps,2)+L" FPS    1% Low "+num(r.low,1)+L"    0,1% Low "+num(r.rare,1)+L"\r\nМедиана "+num(r.median,2)+L" мс    p95 "+num(r.p95,2)+L"    p99 "+num(r.p99,2)+L"    Длинных кадров "+to_wstring(r.stalls)+L"\r\n";
    }
    if(!series.livePath.empty())return s+L"\r\nЧередуйте замеры до и после в одной сцене. Нужно минимум по три записи каждой группы. Для импорта CSV сначала сбросьте серию.";
    return s+L"\r\nЗагрузите по три разных записи для каждой серии. Выберите один процесс и одну цепочку вывода в каждом CSV. Длительности должны отличаться не более чем на 5%.";
}
void selectPage(int i,bool openServices){
    servicePage=openServices;
    if(servicePage){serviceMode.message.clear();serviceMode.warning=false;serviceMode.refresh();}
    if(i==7)serviceMode.read();

    plainText=false;page=i;
    if(!i){overview();show(L"");}
    layout();refresh();
    if(!IsWindowVisible(GetFocus())&&IsWindowVisible(win))SetFocus(GetDlgItem(win,100+page));
    if(servicePage){show(serviceMode.details());return;}
    if(page==4&&!theme.diagnostics.raw){
        const auto& diag=theme.diagnostics;
        show(diag.last?diag.last->details:diag.hint());return;
    }
    if(!results[page].empty()){show(results[page]);return;}
    switch(page){
    case 1:show(taskDetails());break;
    case 2:if(job.valid())show(L"Дождитесь завершения проверки.");else schedule(background);break;
    case 3:show(L"Введите IPv4 выбранного узла в поле выше. Кнопка проверки отправит 10 запросов ICMP. Для локального измерения трафика адрес не требуется. «Соединения» показывает TCP и UDP по приложениям для IPv4 и IPv6. «По программам» измеряет скорость, если Windows разрешает сбор событий.");break;
    case 4:show(summary.empty()?L"Выберите проверку. Параметры оборудования останутся без изменений.":summary);break;
    case 5:show(stats());break;
    case 6:libraryView.refresh(settings);break;
    case 7:show(priority.history()+L"\r\n\r\nФоновая задача   •   последняя операция\r\n"+task.status()+L"\r\n\r\nИгровые службы\r\n"+serviceMode.history());SendMessageW(body,EM_SETSEL,WPARAM(-1),-1);SendMessageW(body,WM_VSCROLL,SB_BOTTOM,0);break;
    case 8:show(S(settings.dark?L"Тёмная тема\r\n":L"Светлая тема\r\n")+L"Оформление\r\nДля смены темы нажмите на солнце или луну в правом верхнем углу.\r\n\r\nПоведение окна\r\nСверните GameShift, чтобы оставить его в трее. Закрытие окна завершает сессию.\r\n\r\nИгровые профили\r\nВыберите игру в разделе «Игровые профили», чтобы задать исключение для автоматического режима.");break;
    case 9:show(L"Сборка для проверки. История изменений доступна на GitHub. Кнопка «Версии» открывает страницу выпусков без установки.\r\n\r\nКонфиденциальность\r\nТелеметрии нет. Отчёт сохраняется локально после просмотра. Формы GitHub публичны. Не публикуйте личные данные, пути и полные журналы.");break;
    }
}
S comparison(){
    const auto& view=theme.performance.data;
    S out=lab::guidance(view)+L"\r\n\r\nМедианы и диапазоны   •   до → после\r\n";
    auto format=[](lab::Series::Range r){
        return lab::fmt(r.middle)+L" ["+lab::fmt(r.minimum)+L" – "+lab::fmt(r.maximum)+L"]";
    };
    for(size_t i=0;i<view.rows.size();++i){
        const auto& row=view.rows[i];
        out+=S(lab::metrics[i].label)+L"    "+format(row.before)+L" → "+format(row.after)+L"    ("+lab::difference(row)+L")\r\n";
    }
    return out+L"\r\nДля FPS и Low больше — лучше. Для времени кадра и количества длинных кадров меньше — лучше. «Разброс» означает, что диапазоны пересекаются. «Ровно» означает одинаковые значения во всех записях. Рост с нуля не имеет процентной оценки. Разница сама по себе не доказывает эффект оптимизации.\r\n\r\n"+stats();
}
void labChanged(bool confirmed=false,S status={}){
    auto& view=theme.performance;
    view.reset(series,confirmed,status);view.details=false;
    results[5]=view.data.compared?comparison():stats();
    if(page==5){layout();show(results[5]);}
}
void labBusy(const S& text){
    auto& view=theme.performance;
    view.busy=true;view.message=text;view.details=false;
    displayResult(text);
    layout();
}
void saveResults(bool html){
    auto data=html?lab::htmlReport(series,theme.performance.data.compared):lab::exportRuns(series);
    if(data.empty()){info(html?L"Сначала сравните серии замеров.":L"Сначала запишите FPS или импортируйте CSV.");return;}
    if(!ask(html?L"Сохранить сравнение и графики в HTML? Отчёт не содержит названий игр и путей.":
        L"Сохранить все замеры в CSV для Excel? В таблицу войдут источник, группа и числовые результаты без названий игр и путей."))return;
    GUID guid{};wchar_t id[40]{};
    if(FAILED(CoCreateGuid(&guid))||!StringFromGUID2(guid,id,40)){info(L"Не удалось подготовить имя файла.");return;}
    auto dest=home()/(S(L"GameShift-")+id+(html?L".html":L".csv"));
    if(!saveFile(dest,data)){info(L"Не удалось сохранить файл. Проверьте доступ и место на диске.");return;}
    if(ask(L"Файл сохранён.\r\n"+dest.wstring()+L"\r\n\r\nОткрыть папку?"))ShellExecuteW(win,L"open",home().c_str(),nullptr,nullptr,SW_SHOW);
}
void removeSample(){
    auto menu=CreatePopupMenu();if(!menu)return;
    vector<pair<int,size_t>> rows;
    vector<S> labels;
    for(int g=0;g<2;g++){
        if(g&&!rows.empty()&&!series.runs[1].empty())AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        for(size_t j=0;j<series.runs[g].size();++j){
            const auto r=series.runs[g][j];
            rows.emplace_back(g,j);
            labels.push_back(S(g?L"После":L"До")+L"  № "+to_wstring(j+1)+L"      "+lab::fmt(r.seconds)+L" с      "+lab::fmt(r.fps)+L" FPS");
            AppendMenuW(menu,MF_STRING,rows.size(),labels.back().c_str());
        }
    }
    RECT pos{};GetWindowRect(GetDlgItem(win,132),&pos);
    auto answer=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_BOTTOMALIGN,pos.left,pos.top,0,win,nullptr);
    DestroyMenu(menu);
    if(answer<=0||size_t(answer)>rows.size())return;
    auto [g,j]=rows[answer-1];
    if(ask(labels[answer-1]+L"\r\n\r\nУбрать только этот замер из серии? Исходные файлы останутся на диске. Прямой замер DXGI можно сохранить через экспорт до удаления.")&&series.removeRun(g,j))labChanged();
}
S resourceCheck(){
    auto before=GetTickCount64();
    struct Counters{uint64_t cpu=0,ram=0;};
    auto sample=[]()->optional<map<uint64_t,Counters>>{
        map<uint64_t,Counters> result;
        Settings filter;filter.games={trace::self()};
        for(auto& p:processes(&filter)){
            if(detect(filter,{p}).empty())continue;
            trace::Handle h(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ,FALSE,p.pid));
            FILETIME start,end,kernel,user;
            PROCESS_MEMORY_COUNTERS pm{sizeof(pm)};
            if(!h.value||!GetProcessTimes(h.value,&start,&end,&kernel,&user)||ticks(start)!=p.stamp||
               !GetProcessMemoryInfo(h.value,&pm,sizeof(pm))||result.count(p.stamp))return {};
            result.emplace(p.stamp,Counters{ticks(kernel)+ticks(user),pm.WorkingSetSize});
        }
        if(result.empty())return {};
        return result;
    };
    auto a=sample();Sleep(3000);auto b=sample();
    auto elapsed=GetTickCount64()-before;
    if(!elapsed||!a||!b||a->size()!=b->size())return L"Не удалось сравнить процессы GameShift. Повторите замер при стабильном составе процессов.";
    uint64_t cpuTime=0,ram=0;
    for(auto& [id,v]:*b){
        auto it=a->find(id);
        if(it==a->end()||v.cpu<it->second.cpu)return L"Состав процессов изменился. Повторите замер.";
        cpuTime+=v.cpu-it->second.cpu;ram+=v.ram;
    }
    auto count=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    if(!count)return L"Не удалось определить число потоков CPU.";
    return L"GameShift   •   процессы из одной папки   "+to_wstring(b->size())+
        L"\r\n\r\nСредняя нагрузка на процессор за "+num(elapsed/1000.,1)+L" с   "+num(double(cpuTime)/elapsed/count/100.,3)+
        L"%\r\nСумма рабочих наборов на конец замера   "+num(ram/1048576.,1)+
        L" МиБ\r\n\r\nОбщие страницы памяти могут учитываться несколько раз. Короткий замер включает работу самой проверки. Для проверки в трее нужен длительный тест.";
}
void startInspection(){
    if(job.valid()){info(L"Дождитесь окончания текущей проверки.");return;}
    auto& diag=theme.diagnostics;
    diag.raw=false;diag.details=false;diag.message.clear();diag.completed=0;
    diag.busy=true;diag.stopping=false;
    checkProgress.start();pendingReview.reset();
    jobPage=4;checking=true;
    show(diag.hint());layout();
    SetTimer(win,7,250,nullptr);
    try{
        job=async(launch::async,[prefs=settings]()->S{
            pendingReview=insight::inspect(prefs,checkProgress);
            return {};
        });
    }catch(...){
        KillTimer(win,7);checking=false;jobPage=-1;diag.busy=false;
        diag.message=L"Не удалось начать проверку. Повторите попытку.";layout();
    }
}
void finishInspection(){
    KillTimer(win,7);
    auto& diag=theme.diagnostics;
    if(pendingReview&&!checkProgress.stop){
        diag.last=move(pendingReview);
        diag.message.clear();
        summary=diag.last->title+L"\r\n"+diag.last->step+L"\r\n"+diag.last->when;
    }else{
        diag.message=checkProgress.stop?L"Проверка отменена.":L"Проверку завершить не удалось.";
        if(diag.last)diag.message+=L" Показаны данные предыдущей проверки.";
    }
    pendingReview.reset();
    diag.busy=false;diag.stopping=false;checking=false;
    if(page==4){layout();show(diag.last?diag.last->details:diag.hint());}
    if(page==0)refresh();
}
void diagnosisAction(int id){
    auto& diag=theme.diagnostics;
    if(id==143){selectPage(5);return;}
    if(diag.busy)return;
    if(id==141){
        if(diag.textMode()){diag.raw=false;diag.details=false;}
        else if(diag.last)diag.details=true;
    }else if(id==142&&diag.last&&!diag.raw){
        if(!diag.details){diag.details=true;plainText=true;}
        else{
            if(!plainText){plainText=true;layout();return;}
            if(ask(L"Сохранить показанный текст в папке GameShift? Данные останутся на этом компьютере.")){
                if(!exportReport(diag.last->details))info(L"Не удалось сохранить отчёт.");
                else if(ask(L"Отчёт сохранён. Открыть папку?"))ShellExecuteW(win,L"open",home().c_str(),nullptr,nullptr,SW_SHOW);
            }
            return;
        }
    }
    layout();show(diag.last?diag.last->details:diag.hint());
}
void refreshServices(){
    if(servicePage){show(serviceMode.details());layout();}
    else if(page==7)selectPage(7);
    refresh();
}
void updateServices(){
    if(!serviceMode.active())return;
    bool seen=serviceMode.seen,stopping=serviceMode.closing;
    serviceMode.track(!games.empty());
    if(serviceMode.poll()||seen!=serviceMode.seen||stopping!=serviceMode.closing){
        refreshServices();
        if(!serviceMode.active()&&serviceMode.warning&&IsWindowVisible(win)&&!IsIconic(win))
            info(serviceMode.message);
    }
}
void action(int i){
    if(servicePage){
        if(i==3){selectPage(returnPage);return;}
        if(i==1){serviceMode.message.clear();serviceMode.warning=false;serviceMode.refresh();}
        else if(i==2&&serviceMode.active())serviceMode.stop();
        else if(i==0||i==2){
            if(i==0&&(!priority.valid||session.blocked||task.blocked||!prefsOK)){
                info(L"Перед остановкой проверьте историю изменений и настройки.");return;
            }
            games=detect(settings,processes(&settings));
            if(!serviceMode.launch(win,i==2,!games.empty())&&serviceMode.message.empty())
                serviceMode.message=L"Не удалось начать операцию. Обновите список.";
        }
        refreshServices();return;
    }
    if(((page==0||page==1)&&i==3)||(page==2&&i==4)||(page==7&&i==2)){
        returnPage=page;selectPage(1,true);
        SetFocus(GetDlgItem(win,201));return;
    }
    if((page==0&&i==2)||(page==1&&i==2)||(page==7&&i==1)){
        if(serviceMode.blocked()){if(session.active||task.active())stop();returnPage=page;selectPage(1,true);return;}
    }
    if(page==4&&checking&&i==0){
        checkProgress.stop=true;theme.diagnostics.stopping=true;layout();return;
    }
    if(tracing&&page==jobPage&&((page==5&&i==4)||(page==3&&i==2))){
        trace::cancel=true;if(page==5)labBusy(L"Останавливаю замер…");else displayResult(L"Останавливаю замер…");return;
    }
    if(job.valid()&&page>=2&&page<=5){info(L"Дождитесь окончания проверки.");return;}
    if(page==2||page==3||(page==4&&i>0)||(page==8&&i==2)){
        if(job.valid()){info(L"Дождитесь окончания текущего замера.");return;}
        if(!(page==3&&i==2)){tabs[page]=i;plainText=false;layout();}
    }
    if((page==3&&i==2)||(page==5&&i==4)){
        if(job.valid()){info(L"Дождитесь окончания другого замера.");return;}
        bool frames=page==5;
        if(frames){
            if(!series.game.empty()){info(L"Для замера DXGI сначала сбросьте серию CSV.");return;}
            int choice=MessageBoxW(win,L"Замер длится 60 секунд. После выбора переключитесь в игру.\r\n\r\nДа — записать в «До».\r\nНет — записать в «После».\r\nОтмена — вернуться без записи.",L"К какой серии добавить замер?",MB_YESNOCANCEL|MB_DEFBUTTON3|MB_ICONQUESTION);
            if(choice!=IDYES&&choice!=IDNO)return;
            liveGroup=choice==IDYES?0:1;
        }else if(!ask(L"Измерить трафик процессов за 5 секунд? Содержимое пакетов и адреса не сохраняются."))return;
        if(!frames){tabs[3]=2;plainText=false;}
        recording={};
        trace::cancel=false;jobPage=page;tracing=true;
        actions[page][i]=L"Остановить";layout();
        if(frames)labBusy(L"Идёт запись DXGI. Переключитесь в игру на 60 секунд.");
        else displayResult(L"Измерение трафика по процессам…");
        job=async(launch::async,[prefs=settings,frames]()->S{
            try{return trace::measure(prefs,frames,recording);}catch(...){return L"Не удалось выполнить измерение.";}
        });return;
    }
    if(page==0&&i==0&&settings.games.empty()){
        selectPage(6);action(0);return;
    }
    if(page==0||page==1||page==7){
        if(page==1&&i==1)chooseTask();
        else if(page==7&&i==0)selectPage(7);
        else if(i==0)start();
        else if(page==0&&i==1){selectPage(4);startInspection();}
        else {stop();if(page==7)selectPage(7);}
    }else if(page==2&&i==3)schedule([prefs=settings]{return activityReport(prefs);});
    else if(page==2)schedule(i==0?background:i==1?services:taskList);
    else if(page==3){
        if(i==3)schedule([prefs=settings]{return connections::report(prefs);});
        else if(!i)schedule(traffic);
        else if(!job.valid()){
            wchar_t address[64]{};GetWindowTextW(field,address,64);
            jobPage=page;displayResult(L"Ожидание ответов ICMP…");job=async(launch::async,ping,S(address));
        }
    }else if(page==4){
        if(!i)startInspection();
        else{
            auto& diag=theme.diagnostics;
            diag.raw=true;diag.details=false;
            layout();schedule(i==1?hardware:i==2?doctor:counters);
        }
    }
    else if(page==5){
        if(i==5){saveResults(false);return;}
        if(i<2){
            if(!series.livePath.empty()){info(L"Для импорта CSV сначала сбросьте серию DXGI.");return;}
            auto files=lab::chooseCsv(win,i);if(files.empty())return;
            jobPage=page;labBusy(L"Читаю файлы PresentMon…");
            job=async(launch::async,[files=move(files),i,next=series]()mutable -> S{
                auto error=lab::importCsv(files,i,next);
                if(!error.empty())return error;
                imported=move(next);return {};
            });
            return;
        }
        if(i==2){
            if(!series.delta()){info(lab::guidance(theme.performance.data));return;}
            labChanged(ask(L"Игра, сцена, разрешение, настройки, драйвер, питание и условия совпадали?"));
            return;
        }
        if(i==3){
            if((!series.game.empty()||!series.livePath.empty())&&!ask(L"Сбросить обе серии? Исходные CSV останутся на диске."))return;
            series={};labChanged();return;
        }
    }else if(page==6){
        if(task.active()){info(L"Сначала восстановите приоритет фоновой задачи.");return;}
        Settings next=settings;
        int preferred=libraryView.selected(settings);
        if(i==0){
            auto file=chooseGame(win);
            if(file.empty())return;
            if(next.games.size()>=64||_wcsicmp(fs::path(file).extension().c_str(),L".exe")||any_of(next.games.begin(),next.games.end(),[&](auto& p){return !_wcsicmp(p.c_str(),file.c_str());})){info(L"Выберите новый EXE. Лимит — 64 профиля.");return;}
            if(next.automatic)next.manual|=1ull<<next.games.size();
            preferred=int(next.games.size());
            next.games.push_back(file);
        }else if(i==1||i==3){
            int j=preferred;if(j<0||size_t(j)>=next.games.size())return;
            S prompt=i==1?L"Убрать игру из списка? Файл останется на диске.":next.excluded(j)?L"Разрешить автоматический режим для этой игры?":L"Оставить для этой игры только ручной режим?";
            if(!ask(prompt+L"\r\n"+next.games[j]))return;
            if(i==1)next.eraseGame(j);else next.manual^=1ull<<j;
        }else{
            if(!next.automatic&&!ask(plan+L"\r\n\r\nПрименять этот план при запуске игр из текущего списка, кроме исключений?"))return;
            next.automatic=!next.automatic;
        }
        savePrefs(next);
        if(i==2&&!settings.automatic)stop();
        autoPresent=false;scan();
        if(i==0)SetWindowTextW(libraryView.search,L"");
        libraryView.refresh(settings,preferred);
        if(libraryView.selected(settings)>=0)SetFocus(libraryView.list);
        else SetFocus(GetDlgItem(win,200));
    }else if(page==8){
        if(!i)swapTheme();
        else if(i==2)schedule(resourceCheck);
        else if(home().is_absolute())ShellExecuteW(win,L"open",home().c_str(),nullptr,nullptr,SW_SHOW);
    }else if(page==9){
        if(i==4){
            auto text=report(!priority.valid||session.blocked||task.blocked,session.active||task.active());
            if(ask(text+L"\r\n\r\nСохранить этот отчёт в папке GameShift?"))info(exportReport(text)?L"Отчёт сохранён. Папка доступна в настройках.":L"Ошибка записи отчёта.");
        }else{
            S url=L"https://github.com/SashaStudios/GameShift";
            const wchar_t* suffix[]={L"",L"/issues/new?title=Bug%201.0-RC1",L"/issues/new?title=Idea%201.0-RC1",L"/releases"};
            ShellExecuteW(win,L"open",(url+suffix[i]).c_str(),nullptr,nullptr,SW_SHOW);
        }
    }
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(taskbarCreated&&msg==taskbarCreated&&tray.hWnd==h){
        trayOK=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
        if(!trayOK&&!IsWindowVisible(h))ShowWindow(h,SW_RESTORE);
        return 0;
    }
    switch(msg){
    case WM_CREATE:{
        win=h;theme.init(win,settings.dark);
        auto child=[&](int id,const wchar_t* type,const wchar_t* title,DWORD flags){
            auto c=CreateWindowExW(0,type,title,WS_CHILD|WS_VISIBLE|flags,0,0,1,1,h,HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
            if((flags&BS_TYPEMASK)==BS_OWNERDRAW&&wcscmp(type,L"BUTTON")==0)SetWindowSubclass(c,trackButton,1,0);
            return c;
        };
        child(90,L"BUTTON",L"GameShift",BS_OWNERDRAW|WS_DISABLED);
        for(int i=0;i<10;i++)child(100+i,L"BUTTON",pages[i],BS_OWNERDRAW|WS_TABSTOP);
        for(int i=0;i<6;i++)child(200+i,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP);
        statusBar=child(91,L"STATIC",L"",SS_OWNERDRAW);
        child(97,L"BUTTON",L"Сменить тему",BS_OWNERDRAW|WS_TABSTOP);
        child(98,L"BUTTON",L"Оборудование",BS_OWNERDRAW|WS_TABSTOP);
        child(99,L"BUTTON",L"Подробнее",BS_OWNERDRAW|WS_TABSTOP);
        child(120,L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL);
        child(124,L"BUTTON",L"Сбросить",BS_OWNERDRAW|WS_TABSTOP);
        child(121,L"LISTBOX",L"",WS_TABSTOP|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|WS_VSCROLL);
        child(122,L"STATIC",L"Пока нет игр",SS_OWNERDRAW);
        child(123,L"STATIC",L"",SS_OWNERDRAW);
        for(int i=0;i<3;i++)child(160+i,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP);
        child(151,L"BUTTON",L"Текст",BS_OWNERDRAW|WS_TABSTOP);
        child(152,L"STATIC",L"IPv4",SS_OWNERDRAW);
        child(153,L"STATIC",L"Sasha Studios",SS_OWNERDRAW);
        child(126,L"STATIC",L"Поиск",SS_OWNERDRAW);
        child(130,L"STATIC",L"",SS_OWNERDRAW);
        child(131,L"BUTTON",L"Все замеры",BS_OWNERDRAW|WS_TABSTOP);
        child(132,L"BUTTON",L"Убрать замер",BS_OWNERDRAW|WS_TABSTOP);
        child(133,L"BUTTON",L"Отчёт HTML",BS_OWNERDRAW|WS_TABSTOP);
        child(140,L"STATIC",L"",SS_OWNERDRAW);
        child(141,L"BUTTON",L"Все выводы",BS_OWNERDRAW|WS_TABSTOP);
        child(142,L"BUTTON",L"Отчёт TXT",BS_OWNERDRAW|WS_TABSTOP);
        child(143,L"BUTTON",L"К замерам FPS",BS_OWNERDRAW|WS_TABSTOP);
        libraryView.init(h);
        child(94,L"BUTTON",L"Игровые профили",BS_OWNERDRAW|WS_TABSTOP);
        child(95,L"STATIC",L"",SS_OWNERDRAW);
        child(96,L"STATIC",L"Мой компьютер",SS_OWNERDRAW);
        field=child(93,L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL);
        body=child(92,L"EDIT",L"",WS_TABSTOP|ES_READONLY|ES_MULTILINE|WS_VSCROLL|ES_AUTOVSCROLL);
        reader=child(150,L"STATIC",L"Карточки. Стрелки для навигации, Enter для выбора, Ctrl+C для копирования",SS_OWNERDRAW|SS_NOTIFY|WS_TABSTOP);
        SetWindowSubclass(reader,readCards,1,reinterpret_cast<DWORD_PTR>(&theme));
        SetWindowSubclass(body,reportChanged,1,0);
        SendMessageW(field,EM_SETLIMITTEXT,15,0);
        SendMessageW(field,EM_SETCUEBANNER,TRUE,LPARAM(L"Введите IPv4-адрес"));
        SendMessageW(body,EM_SETLIMITTEXT,1048576,0);
        tray.hWnd=h;tray.uID=1;tray.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;tray.uCallbackMessage=trayEvent;
        tray.hIcon=appIcon(theme.px(16));wcscpy_s(tray.szTip,L"GameShift");
        trayOK=Shell_NotifyIconW(NIM_ADD,&tray);
        video=adapters();
        theme.processor=sheet::trim(cpu());
        if(theme.processor.empty()||theme.processor==L"н/д")theme.processor=L"Нет данных";
        theme.graphics=video.substr(0,video.find(L"\r\n"));
        auto split=theme.graphics.find(L"   •   выделено ");
        if(split!=S::npos)theme.graphics.erase(split);
        if(theme.graphics==L"Видео   н/д")theme.graphics=L"Нет данных";
        if(video.find(L"\r\n")+2<video.size())theme.graphics+=L"   •   ещё в подробностях";
        SetDlgItemTextW(win,98,(theme.processor+L"   "+theme.graphics).c_str());
        loadText=meter.sample();scan();selectPage(0);SetTimer(h,1,2000,nullptr);return 0;
    }
    case WM_TIMER:
        if(wp==7){
            if(!checking)return 0;
            auto& diag=theme.diagnostics;
            auto count=checkProgress.samples.load();
            if(diag.completed!=count){
                diag.completed=count;
                if(page==4&&IsWindowVisible(win)&&!IsIconic(win)){
                    updateText(140,diag.heading()+L"   "+diag.hint());
                    InvalidateRect(GetDlgItem(win,140),nullptr,FALSE);
                }
            }
            if(!job.valid()||job.wait_for(chrono::seconds(0))!=future_status::ready)return 0;
        }
        if(job.valid()&&job.wait_for(chrono::seconds(0))==future_status::ready){
            S s;
            try{s=job.get();}catch(...){s=L"Проверка завершилась с ошибкой. Повторите замер.";}
            if(tracing){
                actions[3][2]=L"По программам";actions[5][4]=L"FPS • 60 с";
            }
            if(checking)finishInspection();
            else if(jobPage==5){
                bool accepted=false;
                if(imported){series=move(*imported);imported.reset();accepted=true;}
                if(tracing&&recording.sample){
                    accepted=series.addLive(liveGroup,recording.path,*recording.sample);
                    if(!accepted)s=L"В серию не добавлено. Проверьте путь игры и длительность записи (57–63 с).";
                }
                if(accepted)labChanged();
                else{
                    auto& view=theme.performance;
                    view.busy=false;view.message=L"Замер не добавлен. Причина в подробностях.";
                    view.details=true;
                    results[5]=s+L"\r\n\r\n"+(view.data.compared?comparison():stats());
                    if(page==5){layout();show(results[5]);}
                }
            }else{
                results[jobPage]=s;
                if(jobPage==4&&!theme.diagnostics.last)summary=s.substr(0,2000);
                if(jobPage==page&&(page!=4||theme.diagnostics.raw))show(s);
                if(tracing)layout();
            }
            tracing=false;
            jobPage=-1;
        }
        if(!IsIconic(h)&&IsWindowVisible(h)&&page==0)loadText=meter.sample();
        if(!settings.games.empty()&&(serviceMode.active()||settings.automatic||session.active||task.active()||(!IsIconic(h)&&IsWindowVisible(h)&&(page==0||page==6))))scan();
        else if(IsWindowVisible(h)&&page==0)refresh();
        if(wp==1)updateServices();
        return 0;
    case WM_DISPLAYCHANGE:if(body){overview();if(page==0)refresh();}break;
    case WM_MOUSEWHEEL:
        if(reader&&IsWindowVisible(reader))return SendMessageW(reader,msg,wp,lp);
        break;
    case WM_MEASUREITEM:{
        auto& item=*reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
        if(item.CtlID==121){item.itemHeight=theme.px(75);return TRUE;}
        break;
    }
    case WM_COMMAND:
        if((LOWORD(wp)==120||LOWORD(wp)==93)&&(HIWORD(wp)==EN_SETFOCUS||HIWORD(wp)==EN_KILLFOCUS)){
            InvalidateRect(win,nullptr,TRUE);return 0;
        }
        if(page==6&&LOWORD(wp)==120&&HIWORD(wp)==EN_CHANGE){libraryView.refresh(settings);return 0;}
        if(page==6&&LOWORD(wp)==121&&HIWORD(wp)==LBN_SELCHANGE){libraryView.selection(settings);return 0;}
        if(HIWORD(wp)==BN_CLICKED){
            int id=LOWORD(wp);
            if(id>=160&&id<=162&&servicePage&&!plainText){
                serviceMode.toggle(svc::Word(id-160));refreshServices();return 0;
            }
            if(id==94&&page==0){selectPage(6);SetFocus(GetDlgItem(win,200));}
            if(id==97)swapTheme();
            if(id==151&&IsWindowVisible(GetDlgItem(win,151))){
                plainText=!plainText;layout();SetFocus(plainText?body:reader);
            }
            if(page==4&&id>=141&&id<=143)diagnosisAction(id);
            if(page==5&&id==131){theme.performance.details=!theme.performance.details;layout();}
            if(page==5&&id==132&&!theme.performance.busy)removeSample();
            if(page==5&&id==133&&!theme.performance.busy)saveResults(true);
            if(page==0&&(id==98||id==99)){theme.expanded=!theme.expanded;theme.board.scroll=0;layout();refresh();SetFocus(GetDlgItem(win,99));}
            if(page==6&&id==124){SetWindowTextW(libraryView.search,L"");SetFocus(libraryView.search);}
            if(id>=100&&id<110)selectPage(id-100);
            if(id>=200&&id<200+int(actions[page].size()))action(id-200);
        }return 0;
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d.CtlID==121)libraryView.draw(d,theme,settings);else theme.draw(d,d.CtlID==UINT(100+page)||d.CtlID==((page==5&&theme.performance.data.state==lab::Series::State::ready)?202u:200u));return TRUE;}
    case WM_ERASEBKGND:{RECT r;GetClientRect(h,&r);FillRect(HDC(wp),&r,theme.bg);
        auto rail=theme.origin+theme.px(239);
        RECT divider{rail,theme.px(16),rail+1,r.bottom-theme.px(16)};
        if(page==3||page==6){
            auto edit=GetDlgItem(h,page==3?93:120);
            RECT area{};GetWindowRect(edit,&area);
            MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&area),2);
            InflateRect(&area,theme.px(6),theme.px(6));
            auto dc=HDC(wp);
            auto line=CreatePen(PS_SOLID,1,GetFocus()==edit?theme.accent:theme.edge);
            auto old=SelectObject(dc,line),brush=SelectObject(dc,theme.panel);
            RoundRect(dc,area.left,area.top,area.right,area.bottom,theme.px(19),theme.px(19));
            SelectObject(dc,brush);SelectObject(dc,old);DeleteObject(line);
        }
        SetDCBrushColor(HDC(wp),theme.edge);FillRect(HDC(wp),&divider,(HBRUSH)GetStockObject(DC_BRUSH));return TRUE;}
    case WM_CTLCOLORLISTBOX:SetBkColor(HDC(wp),theme.base);return LRESULT(theme.bg);
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:{
        bool plain=HWND(lp)==statusBar;SetTextColor(HDC(wp),theme.fg);SetBkColor(HDC(wp),plain?theme.base:theme.surface);
        return LRESULT(plain?theme.bg:theme.panel);
    }
    case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={theme.px(970),theme.px(590)};return 0;
    case WM_DPICHANGED:{
        auto r=reinterpret_cast<RECT*>(lp);theme.init(h,settings.dark);
        tray.hIcon=appIcon(theme.px(16));if(trayOK)Shell_NotifyIconW(NIM_MODIFY,&tray);
        SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);layout();return 0;
    }
    case WM_SIZE:
        if(wp==SIZE_MINIMIZED){
            if(trayOK)ShowWindow(h,SW_HIDE);
            theme.target.Reset();
        }else if(body)layout();
        return 0;
    case trayEvent:
        if(lp==WM_LBUTTONUP||lp==WM_RBUTTONUP){ShowWindow(h,SW_RESTORE);SetForegroundWindow(h);}
        return 0;
    case WM_CLOSE:serviceMode.stop();checkProgress.stop=true;trace::cancel=true;if(task.active()&&!task.stop())info(task.status());if(!session.restore())info(L"Откат не подтверждён. Приоритет GameShift прекратит действовать после завершения процесса. При следующем запуске проверьте историю.");DestroyWindow(h);return 0;
    case WM_DESTROY:Shell_NotifyIconW(NIM_DELETE,&tray);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int){
    if(args&&S(args).starts_with(L"--service-session ")){
        SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
        return int(svc::run(args));
    }
    if(args&&S(args).starts_with(L"--restore-worker "))return worker::guard(args);
    if(args&&*args)return trace::guard(args);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HANDLE lock=CreateMutexW(nullptr,FALSE,L"Local\\SashaStudios.GameShift.Preview");
    if(!lock||GetLastError()==ERROR_ALREADY_EXISTS){
        auto old=FindWindowW(L"GSPreview",nullptr);if(old){ShowWindow(old,SW_RESTORE);SetForegroundWindow(old);}return 1;
    }
    auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    WSADATA data{};WSAStartup(MAKEWORD(2,2),&data);
    error_code ec; if(!home().empty())fs::create_directories(home(),ec);
    prefsOK=!ec&&settings.load();priority.open();task.inspect();serviceMode.read();
    WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=instance;c.lpszClassName=L"GSPreview";
    c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hIcon=appIcon(32);
    if(!RegisterClassW(&c))return 2;
    int d=GetDpiForSystem();
    auto h=CreateWindowW(c.lpszClassName,L"GameShift   •   Sasha Studios   /   1.0 RC1",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT, min(MulDiv(1120,d,96),GetSystemMetrics(SM_CXSCREEN)),min(MulDiv(740,d,96),GetSystemMetrics(SM_CYSCREEN)),nullptr,nullptr,instance,nullptr);
    if(!h)return 3;
    ShowWindow(h,SW_SHOW);refresh();
    MSG m{};
    while(GetMessageW(&m,nullptr,0,0)>0){
        if(page==3&&m.hwnd==field&&m.message==WM_KEYDOWN&&m.wParam==VK_RETURN){action(1);continue;}
        if(page==6&&m.message==WM_KEYDOWN&&m.wParam=='F'&&(GetKeyState(VK_CONTROL)&0x8000)){
            SetFocus(libraryView.search);SendMessageW(libraryView.search,EM_SETSEL,0,-1);continue;
        }
        if(!IsDialogMessageW(h,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
    }
    if(job.valid())job.wait();
    WSACleanup();if(SUCCEEDED(hr))CoUninitialize();CloseHandle(lock);
    return 0;
}