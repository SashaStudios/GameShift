#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include <utility>

// Keep the original, selectable report separate from the visual presentation.
namespace sheet {
using Text=std::wstring;
enum Kind { Cover, Card, Heading, Tile, Entry, Note };
struct Row {
    Kind kind;
    Text title,body,badge,icon;
    int tone=0,command=0;
    float x=0,y=0,width=0,height=0,first=0;
};
inline Text trim(const Text& s){
    auto n=s.find_first_not_of(L" \t\n\r");
    return n==Text::npos?Text{}:s.substr(n,s.find_last_not_of(L" \t\n\r")-n+1);
}
inline std::vector<Text> lines(const Text& s){
    std::vector<Text> out;
    for(size_t pos=0;pos<s.size();){
        auto end=s.find(L'\n',pos);
        auto line=trim(s.substr(pos,end-pos));
        if(!line.empty())out.push_back(std::move(line));
        if(end==Text::npos)break;
        pos=end+1;
    }
    return out;
}
inline std::pair<Text,Text> cut(const Text& s,const Text& split){
    auto p=s.find(split);
    if(p==Text::npos)return {s,{}};
    return {trim(s.substr(0,p)),trim(s.substr(p+split.size()))};
}
inline Text readable(Text s){
    if(s==L"н/д")return L"Нет данных";
    Text out;
    for(size_t i=0;i<s.size();){
        if(s[i]!=L' '){out+=s[i++];continue;}
        auto j=s.find_first_not_of(L' ',i);
        if(j==Text::npos)break;
        bool separator=Text(L"•·/→").find(s[j])!=Text::npos||
            (!out.empty()&&Text(L"•·/→").find(out.back())!=Text::npos);
        if(!out.empty())out+=(j-i==1||separator)?L" ":L"   ·   ";
        i=j;
    }
    return out;
}
inline Text decimal(Text s){
    std::replace(s.begin(),s.end(),L'.',L',');
    return s;
}
inline Text clockLabel(const Text& s){
    if(s.size()!=19||s[4]!=L'-'||s[7]!=L'-'||s[10]!=L' ')return s;
    return s.substr(8,2)+L"."+s.substr(5,2)+L"."+s.substr(0,4)+L"   ·   "+s.substr(11);
}
inline Text threadLabel(const Text& s){
    if(s==L"_Total")return L"Все потоки";
    auto [group,id]=cut(s,L",");
    if(group.empty()||id.empty()||group.find_first_not_of(L"0123456789")!=Text::npos)return s;
    if(id==L"_Total")return L"Группа "+group+L"   ·   все потоки";
    if(id.find_first_not_of(L"0123456789")!=Text::npos)return s;
    return L"Группа "+group+L"   ·   поток "+id;
}
struct Model {
    std::vector<Row> rows;
    void add(Kind kind,Text title,Text body={},Text badge={},Text icon={},int tone=0,int command=0){
        rows.push_back({kind,std::move(title),std::move(body),std::move(badge),std::move(icon),tone,command});
    }
    void cover(Text title,Text subtitle,Text eyebrow,Text icon,int tone=0){
        add(Cover,std::move(title),std::move(subtitle),std::move(eyebrow),std::move(icon),tone);
    }
    void card(Text title,Text body,Text icon,int tone=0,int command=0){
        add(Card,std::move(title),std::move(body),{},std::move(icon),tone,command);
    }
    void tile(Text title,Text value,Text icon,int tone=0){
        add(Tile,std::move(title),std::move(value),{},std::move(icon),tone);
    }
    void note(Text text){add(Note,{},std::move(text),{},L"\uE946",2);}
    void process(const Text& raw,int mode){
        auto all=lines(raw);
        if(all.size()<2){note(raw);return;}
        const wchar_t* name[]={L"Память приложений",L"Службы Windows",L"Планировщик задач",L"Активность за 3 секунды"};
        const wchar_t* tips[]={L"Сначала показаны самые требовательные процессы. Справа указан объём памяти.",L"Здесь можно проверить, какие службы сейчас работают.",L"Отображаются доступные задания и их текущее состояние.",L"Доля процессорного времени, чтение и запись в МиБ/с."};
        cover(name[mode],tips[mode],L"СИСТЕМА    /    ТОЛЬКО ПРОСМОТР",L"\uE9D9",1);
        for(size_t i=mode==3?2:1;i<all.size();i++){
            auto [field,rest]=cut(all[i],L"    ");
            if(rest.empty()){note(all[i]);continue;}
            if(!mode){
                auto [id,title]=cut(rest,L"      ");
                if(title.empty()){note(all[i]);continue;}
                add(Entry,title,L"PID  "+id,readable(field),L"\uE8A5",0);
            }else if(mode==3){
                auto [speed,title]=cut(rest,L"     ");
                if(title.empty()){note(all[i]);continue;}
                add(Entry,title,decimal(speed)+L" МиБ/с",decimal(field),L"\uE9D9",2);
            }else{
                bool running=field==L"Работает"||field==L"Выполняется";
                add(Entry,rest,{},readable(field),mode==1?L"\uE713":L"\uE823",running?1:4);
            }
        }
    }
    void connectionList(const Text& raw){
        auto all=lines(raw);
        if(all.size()<4||!raw.starts_with(L"Соединения по программам")){note(raw);return;}
        cover(L"Подключения приложений",L"TCP показывает открытые соединения. В UDP входят и неактивные точки.",clockLabel(cut(all[0],L"•").second),L"\uE774",2);
        add(Heading,L"Приложение",L"TCP и UDP   /   IPv4 и IPv6");
        for(size_t i=4;i<all.size();i++){
            auto [title,values]=cut(all[i],L"    •    ");
            auto [tcp,udp]=cut(values,L"    •    ");
            if(udp.empty()){note(all[i]);continue;}
            add(Entry,title,L"TCP   "+tcp+L"      UDP   "+udp,{},L"\uE8A5",title.starts_with(L"Игра ")?1:2);
        }
    }
    void diagnostics(const Text& raw,int mode){
        auto all=lines(raw);
        if(all.size()<2){note(raw);return;}
        if(mode==1){
            cover(L"Оборудование",L"Компоненты компьютера и параметры, которые видит Windows.",L"КОНФИГУРАЦИЯ ПК",L"\uE950");
            card(L"Процессор",all[0],L"\uE950");
        }else if(mode==2){
            cover(L"События Windows",L"Сверьте дату сбоя с записями в журналах Windows.",L"ПОСЛЕДНИЕ 7 ДНЕЙ",L"\uE81C",2);
        }else if(mode==3){
            cover(L"Нагрузка по потокам",L"Для каждого логического процессора указаны группа и номер потока.",L"ЗАМЕР    /    2 СЕКУНДЫ",L"\uE9D9",1);
        }else{
            cover(L"Результаты проверки",all[1],clockLabel(cut(cut(all[0],L"•").second,L"•").second),L"\uE9D5",1);
        }
        for(size_t i=mode?1:2;i<all.size();i++){
            auto& s=all[i];
            if(mode==2||mode==3){
                auto [field,value]=cut(s,L"    ");
                if(!value.empty()){
                    bool warning=mode==2&&value!=L"0"&&value!=L"н/д";
                    if(mode==3){field=threadLabel(field);value=decimal(value);}
                    add(Entry,field,{},readable(value),mode==2?L"\uE81C":L"\uE950",warning?3:value==L"н/д"?4:1);
                }else if(s.starts_with(L"Движки GPU"))add(Heading,readable(s));
                else note(readable(s));
                continue;
            }
            if(!mode&&s.find_first_not_of(L"0123456789")==s.find(L". ")&&s.find(L". ")!=Text::npos&&i+2<all.size()&&all[i+2].starts_with(L"Что сделать")){
                card(s,all[i+1],L"\uE7BA",3);
                card(L"Что проверить",cut(all[i+2],L"•").second,L"\uE73E",1);
                i+=2;continue;
            }
            auto [title,value]=cut(s,L"   •   ");
            if(!value.empty()){
                if(!mode&&i+1<all.size()&&(all[i+1].starts_with(L"Среднее ")||all[i+1]==L"Нет данных.")){
                    auto detail=all[++i];
                    card(title,detail+L"  "+value,L"\uE9D9",2);
                }else if(mode==1&&(title==L"Плата"||title==L"ОЗУ"||title==L"Процессор"||title==L"Видео"||(title==L"BIOS"&&value.starts_with(L"версия")))){
                    add(Heading,title+L"   ·   "+value);
                }else if(title==L"ИЗМЕРЕНИЯ"||title==L"ЖУРНАЛЫ WINDOWS")add(Heading,title+L"   ·   "+value);
                else card(title,readable(value),L"\uE946",2);
            }else if(s.starts_with(L"Ядер ")){
                auto [cores,threads]=cut(s,L"     Потоков   ");
                tile(L"Физические ядра",cut(cores,L"   ").second,L"\uE950",0);
                tile(L"Логические процессоры",threads,L"\uE9D9",1);
            }
            else note(readable(s));
        }
    }
    void lab(const Text& raw){
        auto all=lines(raw);
        if(all.empty())return;
        cover(L"Журнал замеров",readable(all[0]),L"ПРОИЗВОДИТЕЛЬНОСТЬ",L"\uE9D2",1);
        for(size_t i=1;i<all.size();i++){
            auto& s=all[i];
            if(s.starts_with(L"1. ")||s.starts_with(L"2. ")||s.starts_with(L"3. ")){
                const wchar_t* step[]={L"Подготовка",L"Запись",L"Сравнение"};
                int n=s[0]-L'1';
                card(step[n],s.substr(3),n==0?L"\uE7FC":n==1?L"\uE823":L"\uE9D9",n);
            }else if(s==L"ДО"||s==L"ПОСЛЕ"||s.starts_with(L"Медианы"))add(Heading,readable(s));
            else if(s.starts_with(L"№ ")&&i+1<all.size()&&all[i+1].starts_with(L"Медиана")){
                auto detail=readable(all[++i]);
                card(readable(s),detail,L"\uE9D9",1);
            }else if(s.find(L" → ")!=Text::npos){
                auto [title,body]=cut(s,L"    ");
                card(title,body,L"\uE9D2",0);
            }else note(readable(s));
        }
    }
    void history(const Text& raw){
        auto [log,info]=cut(raw,L"Фоновая задача   •   последняя операция");
        bool empty=log==L"Изменений пока не было.";
        bool problem=log.starts_with(L"Не удалось");
        cover(problem?L"Проверьте журнал":empty?L"Изменений пока нет":L"Последние действия",
            problem?log:empty?L"Здесь появятся записи о смене и восстановлении приоритета GameShift.":L"Свежие записи сверху. Время указано по часам компьютера.",
            L"ЖУРНАЛ    /    GAMESHIFT",L"\uE81C",problem?3:0);
        if(!info.empty())card(L"Фоновая задача",info,L"\uE8A5",2);
        if(empty||problem)return;
        auto items=lines(log);
        for(auto it=items.rbegin();it!=items.rend();++it){
            auto [stamp,result]=cut(*it,L"    GameShift    ");
            if(result.empty()){note(*it);continue;}
            int tone=result==L"Восстановлено"?1:result==L"Сбой отката"||result==L"Конфликт"?3:0;
            add(Entry,result,{},stamp,L"\uE823",tone);
        }
    }
    void network(const Text& raw,int mode){
        if(mode==3){connectionList(raw);return;}
        auto all=lines(raw);
        if(all.size()<2){note(raw);return;}
        if(mode==1){
            cover(L"Задержка сети",all[0],L"ПРОВЕРКА    /    ICMP",L"\uE774",2);
            for(size_t i=1;i<all.size();++i){
                auto& line=all[i];
                auto [average,peak]=cut(line,L"    Пик ");
                if(!peak.empty()&&average.starts_with(L"Среднее время ")){
                    tile(L"Среднее время",decimal(cut(average,L"Среднее время ").second),L"\uE823",1);
                    tile(L"Максимум",decimal(peak),L"\uE9D9",2);
                }else if(auto p=cut(line,L"   ");!p.second.empty())tile(p.first,decimal(p.second),L"\uE774",0);
                else note(line);
            }
            return;
        }
        cover(mode==2?L"Трафик по программам":L"Скорость передачи",all[0],L"ИНТЕРНЕТ    /    ИЗМЕРЕНИЕ",L"\uE774",2);
        for(size_t i=1;i<all.size();i++){
            auto& s=all[i];
            if(mode==0&&i+1<all.size()&&(all[i+1].starts_with(L"Приём ")||all[i+1].starts_with(L"Скорости "))){
                auto speeds=decimal(all[++i]);
                if(i+1<all.size()&&all[i+1].starts_with(L"Всего "))speeds+=L"\n"+decimal(all[++i]);
                card(s,speeds,L"\uE774",1);
            }else if(mode==2&&i+1<all.size()&&s.find(L"    PID ")!=Text::npos){
                auto v=decimal(all[++i]);card(s,v,L"\uE8A5",2);
            }else if(s.starts_with(L"Установленные "))add(Heading,s);
            else if(auto p=cut(s,L"    × ");!p.second.empty())add(Entry,p.first,{},L"× "+p.second,L"\uE8A5",2);
            else note(readable(s));
        }
    }
};
}
