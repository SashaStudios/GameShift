#pragma once
#include "../performance/compare.hpp"
#include "../core/windows.hpp"

// Model changes only at the end of an import, capture, removal or confirmation.
struct PerformancePanel {
    lab::Snapshot data;
    S source,message;
    bool details=false,busy=false;
    void reset(const lab::Series& series,bool confirmed,S status={}){
        data=lab::snapshot(series,confirmed);
        source=series.livePath.empty()?(series.game.empty()?L"":L"PresentMon"):L"DXGI";
        message=move(status);busy=false;
    }
    S hint()const{return message.empty()?lab::guidance(data):message;}
    template<class T> void paint(T& t,float w,float h)const{
        const bool compact=h<440;
        const float gap=compact?10.f:14.f,ch=compact?70.f:93.f;
        const float cw=(w-gap)/2,top=ch+gap;
        const auto warm=t.dark?RGB(255,143,160):RGB(178,39,72);
        const auto warn=t.dark?RGB(252,196,100):RGB(146,78,4);
        const auto state=data.state;
        using State=lab::Series::State;
        auto panel=[&](float x,float y,float width,float height){
            t.box(x,y,width,height,14,t.edge);
            t.box(x+1,y+1,width-2,height-2,13,t.surface);
        };
        size_t goal=max<size_t>({3,data.count[0],data.count[1]});
        for(int i=0;i<2;i++){
            auto mark=i?t.mint:t.accent;
            float x=i*(cw+gap);
            panel(x,0,cw,ch);
            t.box(x+1,1,cw-2,ch-2,13,mark,.055f);
            t.dot(x+20,compact?21.f:25.f,4,mark);
            t.label(i?L"После":L"До",T::Button,t.fg,x+32,5,85,compact?31.f:40.f);
            S count=to_wstring(data.count[i])+L" / "+to_wstring(goal);
            t.label(count,T::Button,mark,x+cw-90,5,78,compact?31.f:40.f,true);
            for(size_t j=0;j<3;++j){
                float bar=(cw-46)/3;
                float fill=clamp(float(data.count[i])/float(goal)*3-float(j),0.f,1.f);
                float left=x+17+j*(bar+6),y=compact?36.f:47.f;
                t.box(left,y,bar,5,2.5f,t.edge);
                if(fill>0)t.box(left,y,bar*fill,5,2.5f,mark);
            }
            auto r=data.durations[i];
            S meta=data.count[i]?source+L"    •    "+lab::fmt(r.minimum,1)+
                 (r.minimum==r.maximum?L"":L" – "+lab::fmt(r.maximum,1))+L" с":L"Нет записей";
            t.label(meta,T::Small,t.sub,x+17,ch-30,cw-28,28);
        }
        float bottom=h-(compact?35.f:44.f);
        float tableH=bottom-top;
        panel(0,top,w,tableH);
        if(state==State::empty||state==State::invalid){
            float band=tableH/3;
            const wchar_t* titles[]={L"Подготовьте сцену",L"Соберите две серии",L"Проверьте разницу"};
            const wchar_t* hints[]={L"Запустите игру из профиля. Выберите один маршрут и прогрейте игру.",
                L"Чередуйте «До» и «После». Подойдут записи DXGI или файлы PresentMon.",
                L"Сверьте FPS, просадки и длинные кадры. Сохраните результат в отчёт."};
            for(int i=0;i<3;i++){
                float y=top+band*(i+.5f);
                if(i)t.box(22,y-band/2,w-44,1,0,t.edge);
                auto mark=i==1?t.mint:t.accent;
                t.box(21,y-20,40,40,12,mark,.14f);
                t.label(to_wstring(i+1),T::Button,mark,21,y-20,40,40,true);
                t.label(titles[i],T::Button,t.fg,80,y-24,w-97,23);
                t.label(hints[i],compact?T::Small:T::Normal,t.sub,80,y,w-96,24);
            }
        }else{
            const float header=compact?29.f:36.f;
            float step=(tableH-header-4)/7;
            auto column=[&](S title,float x,float width,COLORREF color){
                t.label(title,T::Small,color,x,top,width,header,true);
            };
            t.label(L"Медианы",T::Small,t.sub,17,top,163,header);
            column(L"До",w*.455f,w*.12f,t.accent);
            column(L"После",w*.575f,w*.12f,t.mint);
            column(L"Разница",w*.695f,w*.15f,t.sub);
            column(L"Оценка",w*.845f,w*.15f,t.sub);
            for(size_t i=0;i<lab::metrics.size();++i){
                auto row=data.rows[i];
                float y=top+header+step*i,cy=y+step/2;
                t.box(14,y,w-28,1,0,t.edge);
                auto face=compact?T::Small:T::Button;
                t.label(lab::metrics[i].label,face,t.fg,17,y,129,step);
                const double scale=max(row.before.middle,row.after.middle);
                float bars=w*.45f-152;
                for(int k=0;k<2;k++){
                    double value=k?row.after.middle:row.before.middle;
                    auto mark=k?t.mint:t.accent;
                    float by=cy+(k?2.f:-7.f);
                    if(data.compared)t.box(149,by,bars,5,2.5f,t.edge);
                    if(data.compared&&scale>0&&value>0)t.box(149,by,float(value/scale)*bars,5,2.5f,mark);
                    t.label(data.count[k]?lab::fmt(value):L"—",face,t.fg,w*(k?.575f:.455f),y,w*.12f,step,true);
                }
                auto ink=row.direction>0?t.mint:row.direction<0?warm:t.sub;
                t.label(data.compared?lab::difference(row):L"—",T::Small,ink,w*.695f,y,w*.15f,step,true);
                S note=!data.compared?L"—":row.direction>0?L"Лучше":row.direction<0?L"Хуже":L"Разброс";
                if(data.compared&&!row.direction&&row.before.minimum==row.after.maximum&&row.before.maximum==row.after.minimum)note=L"Ровно";
                if(data.compared)t.box(w*.855f,cy-11,w*.13f,22,9,ink,.11f);
                t.label(note,T::Small,ink,w*.845f,y,w*.15f,step,true);
            }
        }
        auto hintColor=busy?t.mint:!message.empty()||state==State::duration?warn:t.sub;
        t.label(L"\uE946",T::Symbol,hintColor,0,bottom,28,h-bottom,true);
        t.label(hint(),T::Small,hintColor,33,bottom,w-36,h-bottom);
    }
};
