#pragma once
#include <bit>
#include "broker.hpp"
namespace svc {
inline S accessText(Access state){
    switch(state){
    case Access::ready:return L"Работает";
    case Access::absent:return L"Не установлена";
    case Access::stopped:return L"Остановлена";
    case Access::disabled:return L"Отключена";
    case Access::dependent:return L"Есть зависимости";
    case Access::unexpected:return L"Не подтверждена";
    case Access::transition:return L"Недоступна";
    case Access::unsupported:return L"Только просмотр";
    default:return L"Нет доступа";
    }
}
inline S resultText(Result code){
    switch(code){
    case Result::restored:return L"Восстановление завершено. Состояние служб проверено.";
    case Result::cancelled:return L"Операция отменена. Службы не изменены.";
    case Result::blocked:return L"Проверка прав, зависимостей или файла службы не пройдена. Обновите список.";
    case Result::repair:return L"Откройте «Игровые службы» и проверьте восстановление.";
    case Result::failed:return L"Остановка прервана. Применённые изменения отменены.";
    case Result::locked:return L"Службами уже управляет другой сеанс GameShift.";
    case Result::unavailable:return L"Не удалось сохранить или проверить журнал. Остановка заблокирована.";
    default:return L"Нет подтверждения результата. Проверьте службы и журнал.";
    }
}
struct Client {
    array<Probe,count> entries{};
    Record record{};
    Word selected=0;
    HANDLE broker=nullptr,undo=nullptr,game=nullptr;
    bool seen=false,closing=false,recovering=false,valid=true,owner=false,warning=false;
    S message;
    bool active()const{return broker!=nullptr;}
    bool blocked()const{return !valid||(!active()&&record.pending);}
    bool holding()const{return active()&&owner&&valid&&record.step==Step::holding&&!closing;}
    void read(){
        valid=readRecord(record);if(!valid)record={};
        owner=valid&&active()&&record.broker==GetProcessId(broker)&&record.launched==birth(broker);
    }
    void refresh(){
        read();entries=preview();
        for(Word i=0;i<count;i++)if(!entries[i].ready())selected&=~bit(i);
        if(blocked())selected=0;
    }
    bool canPick(Word i)const{return i<count&&entries[i].ready()&&!active()&&!blocked();}
    void toggle(Word i){
        if(!canPick(i))return;
        selected^=bit(i);message.clear();warning=false;
    }
    void release(){
        for(auto h:{broker,undo,game})if(h)CloseHandle(h);
        broker=undo=game=nullptr;seen=closing=recovering=owner=false;
    }
    ~Client(){release();}
    void stop(){
        if(active()&&!recovering&&!closing){closing=true;SetEvent(undo);}
    }
    void track(bool present){
        if(!active()||recovering)return;
        if(present&&!seen){SetEvent(game);seen=true;}
        if(!present&&seen)stop();
    }
    S heading()const{
        if(!valid)return L"Проверьте журнал служб";
        if(active()){
            if(closing||recovering||(owner&&record.step==Step::restoring))return L"Возвращаем службы";
            if(holding())return seen?L"Игровой режим активен":L"Ожидаем запуск игры";
            return L"Проверяем выбранные службы";
        }
        if(record.pending)return L"Нужна проверка служб";
        if(selected)return L"Выбрано служб — "+to_wstring(std::popcount(selected));
        if(!desktop())return L"Состояние служб Windows";
        if(none_of(entries.begin(),entries.end(),[](auto& p){return p.ready();}))return L"Нет доступных служб";
        return L"Какие службы остановить?";
    }
    S hint()const{
        if(!valid)return L"Нельзя прочитать журнал. Откройте «Текст» для инструкции.";
        if(active()){
            if(closing||recovering)return L"Дождитесь проверки результата. Повторный запуск заблокирован.";
            if(holding())return seen?L"Вернём службы после выхода из последней игры. Общий предел — 4 часа.":
                L"Запустите игру из профиля. Без игры службы вернутся через 15 минут.";
            return L"Проверьте список в окне подтверждения. Можно отменить операцию.";
        }
        if(record.pending)return L"Нажмите «Восстановить». Откройте «Текст», чтобы сверить список.";
        if(!message.empty())return message;
        if(!desktop())return L"Только просмотр. Для остановки нужна Windows 10 или 11 x64.";
        if(selected)return L"Нажмите «Остановить». Windows запросит права администратора.";
        if(none_of(entries.begin(),entries.end(),[](auto& p){return p.ready();}))
            return L"Проверьте статусы ниже. Включать службы специально не нужно.";
        return L"Отметьте только то, что не понадобится во время игры. Выбор действует один раз.";
    }
    S status(Word i)const{
        if((record.pending&bit(i))&&(!active()||owner)){
            if(holding()&&entries[i].access==Access::stopped)return L"На паузе";
            if(holding()&&entries[i].ready())return L"Уже работает";
            return active()?L"Проверка":L"Проверьте";
        }
        return selected&bit(i)?L"Выбрана":accessText(entries[i].access);
    }
    S history()const{
        if(!valid)return L"Журнал служб недоступен. Проверьте состояние в Windows.";
        if(!record.requested)return L"Игровые службы пока не менялись.";
        FILETIME ft{DWORD(record.updated),DWORD(record.updated>>32)},local{};
        SYSTEMTIME st{};wchar_t time[48]{};
        if(FileTimeToLocalFileTime(&ft,&local)&&FileTimeToSystemTime(&local,&st))
            swprintf_s(time,L"%02u.%02u.%04u %02u:%02u   ·   ",st.wDay,st.wMonth,st.wYear,st.wHour,st.wMinute);
        S state=record.pending?(holding()?L"На контроле":L"Возврат не подтверждён"):
            record.step==Step::aborted?L"Операция отменена":record.step==Step::done?L"Возврат подтверждён":L"План подготовлен";
        S result=S(time)+state+L"   ·   "+names(record.pending?record.pending:record.requested);
        if(record.error)result+=L"   ·   код "+to_wstring(record.error);
        return result;
    }
    S details()const{
        S s=heading()+L"\r\n"+hint()+L"\r\n\r\n";
        for(Word i=0;i<count;i++)s+=S(rules[i].name)+L" ("+rules[i].key+L")   ·   "+status(i)+L"\r\n"+rules[i].effect+L"\r\n\r\n";
        s+=L"Последняя операция\r\n"+history()+L"\r\n\r\nОстановка действует на весь компьютер. Тип запуска служб не меняется. "+
           L"Службы могут запуститься по запросу Windows. GameShift не останавливает их повторно.\r\n\r\n";
        s+=L"Проверьте, что выбранные службы не нужны другим пользователям. Закрытие GameShift или выход из последней распознанной игры запускает возврат. Без игры — через 15 минут, общий предел — 4 часа.\r\n\r\n";
        s+=L"При сбое откройте «Игровые службы» и нажмите «Восстановить». Если проверка не пройдена, откройте «Службы» в Windows и сверьте только отмеченные записи. Не меняйте тип запуска. При сомнениях обратитесь к администратору.";
        return s;
    }
    bool launch(HWND window,bool repair,bool playing){
        if(active()||!valid||(!repair&&(!selected||record.pending))||(repair&&!record.pending))return false;
        Word mask=selected;refresh();
        if(!valid||(!repair&&(mask!=selected||record.pending))||(repair&&!record.pending)){
            message=L"Список изменился. Ещё раз проверьте свой выбор.";return false;
        }
        GUID guid{};wchar_t token[40]{};
        auto self=trace::self();auto stamp=birth(GetCurrentProcess());
        if(!stamp||self.empty()||FAILED(CoCreateGuid(&guid))||!StringFromGUID2(guid,token,40))return false;
        auto event=[&](bool isGame){
            auto h=CreateEventW(nullptr,TRUE,FALSE,eventName(token,isGame).c_str());
            if(h&&GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(h);return HANDLE(nullptr);}
            return h;
        };
        undo=event(false);game=event(true);
        if(!undo||!game){release();message=L"Не удалось подготовить восстановление.";return false;}
        S args=L"--service-session "+to_wstring(GetCurrentProcessId())+L" "+to_wstring(stamp)+L" "+to_wstring(repair?0:mask)+L" "+token;
        SHELLEXECUTEINFOW start{sizeof(start)};
        start.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
        start.hwnd=window;start.lpVerb=L"runas";start.lpFile=self.c_str();start.lpParameters=args.c_str();start.nShow=SW_SHOWNORMAL;
        if(!ShellExecuteExW(&start)||!start.hProcess){
            auto error=GetLastError();release();
            message=error==ERROR_CANCELLED?L"Запрос прав отменён. Ничего не изменилось.":L"Не удалось запустить помощник. Код Windows "+to_wstring(error);
            return false;
        }
        broker=start.hProcess;recovering=repair;selected=0;message.clear();warning=false;
        track(playing);return true;
    }
    bool poll(){
        if(!active())return false;
        if(WaitForSingleObject(broker,0)==WAIT_TIMEOUT){
            bool previous=holding();auto state=record.step;auto mask=record.pending;
            read();
            if(previous==holding()&&state==record.step&&mask==record.pending)return false;
            entries=preview();return true;
        }
        DWORD code=DWORD(Result::badRequest);
        if(!GetExitCodeProcess(broker,&code))code=DWORD(Result::badRequest);
        release();refresh();message=resultText(Result(code));
        warning=blocked()||(code!=DWORD(Result::restored)&&code!=DWORD(Result::cancelled));
        return true;
    }
};
}
