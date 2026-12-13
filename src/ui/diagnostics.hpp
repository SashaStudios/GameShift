#pragma once
#include "../diagnostics/insights.hpp"
#include "../core/windows.hpp"

struct DiagnosticsPanel {
    optional<insight::Review> last;
    bool busy=false,stopping=false,details=false,raw=false;
    int completed=0;
    S message;
    bool textMode()const{return raw||details;}
    S heading()const{
        if(busy)return stopping?L"Завершаем проверку":completed<insight::intervals?L"Измеряем нагрузку":L"Проверяем события Windows";
        if(last)return last->title;
        return L"Почему игра тормозит?";
    }
    S hint()const{
        if(busy)return stopping?L"Дождитесь остановки сбора данных.":L"Вернитесь в игру и повторите момент, в котором заметили просадку FPS.";
        if(!message.empty())return message;
        if(last)return last->step;
        return L"Нажмите «Начать проверку» и вернитесь в игру на 10 секунд. Настройки останутся прежними.";
    }
    template<class T> void paint(T& t,float w,float h)const{
        const bool compact=h<430;
        const auto white=RGB(255,255,255),aqua=RGB(115,255,227),lavender=RGB(207,198,255);
        const bool ready=last.has_value()&&!busy;
        const bool flagged=ready&&!last->checks.empty();
        const float gap=compact?10.f:14.f;
        const float top=clamp(h*.32f,108.f,168.f),card=clamp(h*.31f,110.f,161.f);
        t.box(0,0,w,top,18,RGB(43,34,99));
        t.gradient(w,top,RGB(36,29,80),RGB(76,46,165));
        const auto radius=min(top*.35f,w*.082f),cx=w-radius-40,cy=top*.5f;
        auto line=[&](float x1,float y1,float x2,float y2,COLORREF color,float stroke,float opacity){
            t.target->DrawLine(D2D1::Point2F(x1,y1),D2D1::Point2F(x2,y2),t.ink(color,opacity),stroke);
        };
        for(int j=0;j<35;j++){
            float x=w*.66f+float((j*107)%291)*.001f*w;
            t.dot(x,9+(top-18)*float((j*97)%67)/67,j%7==0?1.4f:.7f,white,.32f);
        }
        for(int j=14;j>0;j--)t.dot(cx,cy,radius*(1.f+j*.036f),RGB(166,143,255),.027f);
        t.dot(cx,cy,radius,RGB(30,24,82),.58f);
        for(float factor:{.74f,1.f,1.21f}){
            auto r=radius*factor;
            t.target->DrawEllipse(D2D1::Ellipse({cx,cy},r,r),t.ink(lavender,factor==1.f?.66f:.23f),1.f);
        }
        for(int j=0;j<60;j++){
            float a=j*.10471976f,x=sin(a),y=-cos(a);
            float end=radius*(j%5?1.10f:1.17f);
            line(cx+x*radius,cy+y*radius,cx+x*end,cy+y*end,aqua,j%5?1.f:2.f,(busy&&j>=completed*6)?.2f:.84f);
        }
        constexpr float pulse[][2]={{-1.24f,0},{-.53f,0},{-.40f,-.18f},{-.25f,.14f},{-.06f,-.57f},{.13f,.48f},{.30f,-.12f},{.45f,0},{1.24f,0}};
        for(int j=1;j<9;j++)for(int pass=0;pass<2;pass++)
            line(cx+pulse[j-1][0]*radius,cy+pulse[j-1][1]*radius,cx+pulse[j][0]*radius,cy+pulse[j][1]*radius,aqua,pass?2.5f:8.f,pass?1.f:.12f);
        t.dot(cx+1.24f*radius,cy,3,aqua);
        S tag=L"ДИАГНОСТИКА   /   ТОЛЬКО ЧТЕНИЕ";
        if(busy)tag=L"ЗАМЕР   •   "+to_wstring(completed)+L" ИЗ 10";
        if(ready)tag=L"ПРОВЕРКА   •   "+last->when.substr(min<size_t>(11,last->when.size()))+L"     /     "+(flagged?L"РЕКОМЕНДАЦИЙ   "+to_wstring(last->checks.size()):L"СВОДКА");
        float y=(top-(compact?94.f:108.f))*.5f,tw=w-2.6f*radius-76;
        t.dot(23,y+11,4,flagged?RGB(255,201,123):aqua);
        t.label(tag,T::Small,flagged?RGB(255,219,152):aqua,35,y,tw-14,21);
        t.label(heading(),compact?T::Title:T::Big,white,19,y+19,tw,compact?33.f:43.f);
        auto face=compact?T::Small:T::Normal;
        auto fmt=t.faces[face].Get();
        if(fmt)fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        t.label(hint(),face,RGB(231,229,255),20,y+(compact?50.f:62.f),tw,compact?40.f:44.f);
        if(fmt)fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        if(busy){
            t.box(20,top-7,tw,3,1,t.base,.45f);
            if(completed)t.box(20,top-7,tw*completed/10.f,3,1,aqua);
        }
        float cw=(w-2*gap)/3,by=top+gap;
        const COLORREF colors[]={t.accent,t.mint,t.dark?RGB(119,191,255):RGB(30,103,185)};
        auto box=[&](float x,float yy,float width,float hh){
            t.box(x,yy,width,hh,14,t.edge);t.box(x+1,yy+1,width-2,hh-2,13,t.surface);
        };
        for(int i=0;i<3;i++){
            float x=i*(cw+gap);
            box(x,by,cw,card);
            auto c=colors[i];
            auto m=ready?(i==0?&last->cpu:i==1?&last->gpu:&last->ram):nullptr;
            const auto title=i==0?L"Процессор":i==1?(ready&&last->nv?L"GPU • NVIDIA":L"Видеокарта · 3D"):L"Память";
            t.label(title,T::Button,t.fg,x+15,by+7,cw-47,24);
            t.label(i==0?L"\uE950":i==1?L"\uE7F4":L"\uE9D9",T::Symbol,c,x+cw-39,by+7,29,24,true);
            bool valid=m&&m->count;
            S value=valid?insight::number(m->mean)+L" %":L"—";
            t.label(value,compact?T::Title:T::Big,valid?c:t.sub,x+14,by+31,cw-20,compact?33.f:40.f);
            S legend=valid?(m->enough()?L"Пик  "+insight::number(m->maximum)+L"%":S(L"Мало проб")):ready?L"Нет данных":busy?L"Замер…":L"Среднее";
            if(i==0&&ready&&last->cpuTemp!=L"Нет данных")legend=last->cpuTemp;
            t.label(legend,T::Small,t.sub,x+cw-95,by+35,90,compact?28.f:36.f,true);
            float bottom=by+card-14,span=card-(compact?82.f:91.f);
            for(int j=0;j<3;j++)line(x+15,bottom-span*j/2,x+cw-15,bottom-span*j/2,t.edge,1,.73f);
            if(!valid)continue;
            bool join=false;
            float oldX=0,oldY=0;
            for(int j=0;j<insight::intervals;++j){
                auto point=m->points[j];
                if(!point){join=false;continue;}
                float xx=x+15+(cw-30)*j/9,yy=bottom-float(*point)*span/100.f;
                if(join){
                    for(int k=0;k<28;k++){
                        float f=k/28.f,xx1=oldX+(xx-oldX)*f,yy1=oldY+(yy-oldY)*f;
                        line(xx1,yy1,xx1,bottom,c,(xx-oldX)/28.f+.3f,.085f);
                    }
                    line(oldX,oldY,xx,yy,c,2.1f,1);
                }
                t.dot(xx,yy,j==9?3.3f:2.f,c);
                oldX=xx;oldY=yy;join=true;
            }
        }
        float offset=by+card+gap,hh=h-offset;
        if(hh<30)return;
        box(0,offset,w,hh);
        t.box(16,offset+hh/2,w-32,1,0,t.edge);
        t.box(w/2,offset+10,1,hh-20,0,t.edge);
        const wchar_t* names[]={L"Основной экран",L"Температура GPU",L"Питание",L"События Windows"};
        const wchar_t* icons[]={L"\uE7F4",L"\uE9D2",L"\uE945",L"\uE81C"};
        for(int i=0;i<4;i++){
            float x=(i%2)*w/2+14,yy=offset+hh*(i/2+.5f)/2;
            S value=L"—";
            if(ready){
                if(!i)value=last->display;
                if(i==1)value=last->temp.count?insight::number(last->temp.maximum)+L" °C  •  пик":L"Нет данных";
                if(i==2)value=last->energy;
                if(i==3)value=last->events;
            }
            t.box(x,yy-14,28,28,8,t.active);
            t.label(icons[i],T::Symbol,t.accent,x,yy-14,28,28,true);
            t.label(names[i],T::Small,t.sub,x+38,yy-15,137,30);
            t.label(value,w<715?T::Small:T::Button,t.fg,x+173,yy-15,w/2-200,30,true);
        }
    }
};
