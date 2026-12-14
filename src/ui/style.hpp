#pragma once
#include "../core/windows.hpp"
#include <dwmapi.h>
#include <commctrl.h>
#include "board.hpp"
#include "services.hpp"
#include "performance.hpp"
#include "diagnostics.hpp"

inline HICON appIcon(int size){
    auto icon=LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,LR_SHARED);
    return icon?static_cast<HICON>(icon):LoadIconW(nullptr,IDI_APPLICATION);
}
inline LRESULT CALLBACK trackButton(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(msg==WM_MOUSEMOVE&&!GetPropW(h,L"GSOver")){
        TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,h,0};
        if(TrackMouseEvent(&ev)){
            SetPropW(h,L"GSOver",reinterpret_cast<HANDLE>(INT_PTR(1)));
            InvalidateRect(h,nullptr,FALSE);
        }
    }
    if(msg==WM_MOUSELEAVE||msg==WM_NCDESTROY){
        RemovePropW(h,L"GSOver");
        if(msg==WM_NCDESTROY)RemoveWindowSubclass(h,trackButton,1);
        else InvalidateRect(h,nullptr,FALSE);
    }
    if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}
    return DefSubclassProc(h,msg,w,l);
}
struct Style {
    Board board;
    array<ServiceTile,3> serviceRows;
    int origin=0,section=0,activeTab=-1;
    S screen,memory;
    PerformancePanel performance;
    DiagnosticsPanel diagnostics;
    HFONT font=nullptr;
    HBRUSH bg=nullptr,panel=nullptr;
    COLORREF fg{},base{},surface{},sub{},edge{},accent{},active{},hover{},mint{};
    bool dark=true,warning=false;
    S profile,tip,mode,state,processor,graphics,advice;
    bool expanded=false,pressure=false;
    struct GameRow { S path; bool excluded; bool running; };
    array<double,3> levels{-1,-1,-1};
    array<S,3> details;
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> write;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> pen;
    enum Face{Small,Normal,Button,Title,Big,Symbol,Mark,Emblem,Count};
    ComPtr<IDWriteTextFormat> faces[Count];
    int dpi=96;
    int px(int v)const{return MulDiv(v,dpi,96);}
    void clear(){
        if(font)DeleteObject(font);
        if(bg)DeleteObject(bg);
        if(panel)DeleteObject(panel);
    }
    ~Style(){clear();}
    void init(HWND w,bool night){
        clear();board.width=0;dpi=GetDpiForWindow(w);dark=night;
        fg=dark?RGB(242,244,255):RGB(30,31,57);
        base=dark?RGB(13,15,24):RGB(242,244,251);
        surface=dark?RGB(25,28,43):RGB(255,255,255);
        sub=dark?RGB(175,183,208):RGB(83,91,118);
        edge=dark?RGB(46,50,71):RGB(217,222,239);
        accent=dark?RGB(177,155,255):RGB(93,58,202);
        active=dark?RGB(49,40,85):RGB(228,221,255);
        hover=dark?RGB(36,40,60):RGB(231,235,249);
        mint=dark?RGB(80,226,195):RGB(0,119,106);
        BOOL dwm=dark;
        if(FAILED(DwmSetWindowAttribute(w,20,&dwm,sizeof(dwm))))DwmSetWindowAttribute(w,19,&dwm,sizeof(dwm));
        DwmSetWindowAttribute(w,35,&base,sizeof(base));
        SendMessageW(w,WM_SETICON,ICON_SMALL,LPARAM(appIcon(px(16))));
        SendMessageW(w,WM_SETICON,ICON_BIG,LPARAM(appIcon(px(32))));
        bg=CreateSolidBrush(base);panel=CreateSolidBrush(surface);
        font=CreateFontW(-px(15),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        if(!factory)D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf());
        if(!write)DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(write.GetAddressOf()));
        target.Reset();pen.Reset();
        if(!write)return;
        auto make=[&](Face id,float size,DWRITE_FONT_WEIGHT weight=DWRITE_FONT_WEIGHT_SEMI_BOLD){
            auto& f=faces[id];f.Reset();
            if(SUCCEEDED(write->CreateTextFormat(id==Symbol||id==Mark||id==Emblem?L"Segoe MDL2 Assets":L"Segoe UI",nullptr,weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"ru-RU",&f))){
                f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
                ComPtr<IDWriteInlineObject> dots;
                if(SUCCEEDED(write->CreateEllipsisTrimmingSign(f.Get(),&dots)))f->SetTrimming(&trim,dots.Get());
            }
        };
        make(Small,13);make(Normal,15,DWRITE_FONT_WEIGHT_NORMAL);make(Button,15);
        make(Title,23,DWRITE_FONT_WEIGHT_BOLD);make(Big,29,DWRITE_FONT_WEIGHT_BOLD);
        make(Symbol,17,DWRITE_FONT_WEIGHT_NORMAL);make(Mark,21,DWRITE_FONT_WEIGHT_NORMAL);make(Emblem,32,DWRITE_FONT_WEIGHT_NORMAL);
    }
    static D2D1_COLOR_F color(COLORREF c,float alpha=1){
        return D2D1::ColorF(GetRValue(c)/255.f,GetGValue(c)/255.f,GetBValue(c)/255.f,alpha);
    }
    auto ink(COLORREF c,float a=1){pen->SetColor(color(c,a));return pen.Get();}
    void box(float x,float y,float w,float h,float r,COLORREF c,float a=1){
        target->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x,y,x+w,y+h),r,r),ink(c,a));
    }
    void dot(float x,float y,float r,COLORREF c,float opacity=1){
        target->FillEllipse(D2D1::Ellipse({x,y},r,r),ink(c,opacity));
    }
    void label(const S& s,Face face,COLORREF c,float x,float y,float w,float h,bool center=false){
        auto f=faces[face].Get();if(!f||w<=0)return;
        f->SetTextAlignment(center?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_LEADING);
        target->DrawText(s.c_str(),UINT32(s.size()),f,D2D1::RectF(x,y,x+w,y+h),ink(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void gradient(float w,float h,COLORREF a,COLORREF b,bool ball=false){
        D2D1_GRADIENT_STOP stops[]={{0,color(a)},{1,color(b)}};
        ComPtr<ID2D1GradientStopCollection> range;
        ComPtr<ID2D1LinearGradientBrush> fill;
        if(SUCCEEDED(target->CreateGradientStopCollection(stops,2,&range))&&
           SUCCEEDED(target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0,0},{ball?w*.34f:w,h}),range.Get(),&fill))){
            if(ball)target->FillEllipse(D2D1::Ellipse({w/2,h/2},w/2,h/2),fill.Get());
            else target->FillRoundedRectangle(D2D1::RoundedRect({0,0,w,h},h>70?18.f:12.f,h>70?18.f:12.f),fill.Get());
        }
    }
    void hero(float w,float h,bool hot){
        const auto white=RGB(255,255,255);
        box(0,0,w,h,18,RGB(47,34,99));
        gradient(w,h,hot?RGB(54,41,109):RGB(34,29,73),hot?RGB(112,64,215):RGB(85,49,175));
        float x=w*.805f,y=h*.49f,r=min(h*.345f,w*.075f);
        for(int i=1;i<=62;i++){
            float sx=w*(.48f+(i*173%493)*.001f),sy=12+(h-24)*float(i*317%101)/101;
            dot(sx,sy,i%9?0.8f:1.6f,white,.23f+.11f*(i%6));
        }
        for(int i=18;i>0;--i)dot(x,y,r*(1+i*.047f),RGB(200,150,255),.025f);
        auto orbit=[&](float radius,float width,COLORREF c,float a){
            target->DrawEllipse(D2D1::Ellipse({x,y},r*radius,r*radius*.223f),ink(c,a),width);
        };
        auto tilt=D2D1::Matrix3x2F::Rotation(-20,{x,y});
        target->SetTransform(tilt);
        orbit(2.03f,1,white,.36f);orbit(1.77f,5,RGB(169,148,255),.64f);
        orbit(1.59f,2,RGB(99,254,231),.9f);
        dot(x-r*2.03f,y,3,RGB(124,255,242));
        target->SetTransform(D2D1::Matrix3x2F::Translation(x-r,y-r));
        gradient(2*r,2*r,RGB(178,255,249),RGB(130,83,255),true);
        dot(r,r,r,RGB(98,72,240),.13f);
        target->FillEllipse(D2D1::Ellipse({r*1.11f,r*1.12f},r*.86f,r*.85f),ink(RGB(53,29,143),.38f));
        target->SetTransform(tilt);
        // Redraw the near half in front of the planet. A rotated clip would
        // include part of the far side because Direct2D clips to its bounds.
        auto front=[&](float radius,float thickness,COLORREF c){
            ComPtr<ID2D1PathGeometry> path;
            ComPtr<ID2D1GeometrySink> sink;
            if(FAILED(factory->CreatePathGeometry(&path))||FAILED(path->Open(&sink)))return;
            const float a=r*radius,b=a*.223f;
            sink->BeginFigure({x+a,y},D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddArc(D2D1::ArcSegment({x-a,y},D2D1::SizeF(a,b),0,D2D1_SWEEP_DIRECTION_CLOCKWISE,D2D1_ARC_SIZE_SMALL));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            if(SUCCEEDED(sink->Close()))target->DrawGeometry(path.Get(),ink(c),thickness);
        };
        front(1.77f,5,RGB(216,201,255));front(1.59f,2,RGB(122,255,238));
        target->SetTransform(D2D1::Matrix3x2F::Identity());
        dot(x+r*1.53f,y-r*.69f,5,white);
        if(h<106){
            label(mode,Small,RGB(167,255,235),22,h/2-32,w*.6f,22);
            label(profile,Title,white,21,h/2-8,w*.6f,35);
            label(L"\uE76C",Symbol,white,w-36,0,30,h,true);
            return;
        }
        float top=h*.5f-50,tw=w*.60f;
        label(L"\uE7FC",Symbol,RGB(124,255,227),24,top,24,22);
        label(mode,Small,RGB(167,255,235),50,top,tw-26,22);
        label(profile,Big,white,24,top+21,tw,46);
        label(tip,Normal,RGB(231,227,255),25,top+70,tw,26);
        label(L"\uE76C",Symbol,white,w-36,0,30,h,true);
    }
    void cards(float w,float h){
        const wchar_t* names[]={L"Процессор",L"Оперативная память",L"GameShift · CPU"};
        COLORREF marks[]={accent,mint,dark?RGB(112,189,255):RGB(37,106,191)};
        float cw=(w-24)/3;
        for(int i=0;i<3;i++){
            float x=i*(cw+12),cy=h/2,r=min(23.f,h*.22f);
            box(x,0,cw,h,14,edge);box(x+1,1,cw-2,h-2,13,surface);
            auto value=levels[i];
            label(names[i],h>=132?Button:Small,sub,x+16,cy-43,cw-23,21);
            auto metric=value<0?S(L"—"):num(value,i==2?3:1)+L" %";
            replace(metric.begin(),metric.end(),L'.',L',');
            label(metric,cw>284?Big:Title,fg,x+16,cy-21,cw-77,38);
            label(details[i],Small,sub,x+16,cy+20,cw-24,23);
            float cx=x+cw-40;
            target->DrawEllipse(D2D1::Ellipse({cx,cy},r,r),ink(edge),4);
            if(value>0){
                auto p=D2D1::Point2F(cx,cy-r);
                int steps=int(ceil(min(value,100.)));
                for(int j=1;j<=steps;j++){
                    float a=float(min(value,100.)*j/steps*.062831853);
                    auto q=D2D1::Point2F(cx+r*sin(a),cy-r*cos(a));
                    target->DrawLine(p,q,ink(marks[i]),4);p=q;
                }
            }
            label(i==1?L"\uE950":i?L"\uE945":L"\uE9D9",Symbol,marks[i],cx-r,cy-r,r*2,r*2,true);
        }
    }
    void systemPanel(float w,float h,bool hot){
        box(0,0,w,h,14,hot?accent:edge);
        box(1,1,w-2,h-2,13,hot?hover:surface);
        int count=h>218?4:h>164?3:2;
        const float row=min(70.f,(h-8)/count),y=(h-count*row)/2;
        const wchar_t* icons[]={L"\uE950",L"\uE7F4",L"\uE9D9",L"\uE7F4"};
        const wchar_t* labels[]={L"Процессор",L"Видеокарта",L"Память",L"Экран"};
        const S* values[]={&processor,&graphics,&memory,&screen};
        for(int i=0;i<count;i++){
            float cy=y+row*(i+.5f);
            auto tone=i==1||i==3?mint:accent;
            box(16,cy-15,30,30,9,tone,.14f);
            label(icons[i],Symbol,tone,16,cy-15,30,30,true);
            label(labels[i],Small,sub,58,cy-14,105,28);
            label(*values[i],Button,fg,165,cy-14,w-207,28);
            if(i)box(58,cy-row/2,w-99,1,0,edge);
        }
        label(L"\uE76C",Symbol,sub,w-35,0,27,h,true);
    }
    void gameRow(float w,float h,const GameRow& game,bool selected){
        const auto file=fs::path(game.path);
        box(0,3,w,h-6,12,selected?accent:edge);
        box(1,4,w-2,h-8,11,selected?active:surface);
        const auto shade=selected?accent:sub;
        box(14,h/2-20,40,40,10,selected?surface:active);
        label(L"\uE7FC",Mark,accent,14,h/2-20,40,40,true);
        label(file.filename().wstring(),Button,fg,68,h/2-23,w-340,23);
        label(file.parent_path().wstring(),Small,sub,68,h/2+1,w-340,22);
        if(game.running){
            dot(w-248,h/2,4,mint);
            label(L"Запущена",Small,mint,w-237,0,86,h);
        }
        box(w-157,h/2-14,142,28,10,selected?surface:base);
        label(game.excluded?L"Только вручную":L"Общий режим",Small,shade,w-157,h/2-14,142,28,true);
    }
    void paint(UINT id,const S& title,float w,float h,bool chosen,bool hot){
        if(id>=160&&id<=162){serviceRows[id-160].paint(*this,int(id-160),w,h,hot);return;}
        if(id==150){board.paint(*this,w,h);return;}
        if(id==151){
            box(0,0,w,h,11,hot?active:surface);
            label(title==L"Текст"?L"\uE8A5":L"\uE80A",Symbol,accent,5,0,27,h,true);
            label(title,Small,hot?accent:fg,30,0,w-34,h,true);return;
        }
        if(id==152){
            box(0,0,w,h,12,surface);
            label(L"\uE774",Symbol,mint,9,0,35,h,true);
            label(L"IPv4",Button,fg,50,0,58,h);
            label(L"Адрес нужен только для проверки задержки",Small,sub,110,0,w-116,h);return;
        }
        if(id==153){
            label(L"Sasha Studios",Small,sub,12,0,w-95,h);
            box(w-77,h/2-13,74,26,9,active);
            label(L"1.0 RC1",Small,accent,w-77,h/2-13,74,26,true);return;
        }
        if(id==140){diagnostics.paint(*this,w,h);return;}
        if(id==130){performance.paint(*this,w,h);return;}
        if(id==90){label(title,Title,fg,51,0,w-51,h);return;}
        if(id==91){
            const auto caption=title.substr(0,title.find(L"     /"));
            label(caption,Title,fg,0,0,min(285.f,w),h);
            auto mark=warning?RGB(225,137,47):mint;
            float pill=clamp(40.f+float(state.size())*7.4f,154.f,max(154.f,w-270));
            float x=w-pill;
            box(x,h/2-16,pill,32,16,warning?mark:surface,warning?.15f:1.f);
            dot(x+16,h/2,4,mark);label(state,Small,warning?fg:sub,x+28,0,pill-35,h);return;
        }
        if(id==94){hero(w,h,hot);return;}
        if(id==95){cards(w,h);return;}
        if(id==96){
            label(L"Мой компьютер",Button,fg,1,0,136,h);
            label(advice,Small,pressure?(dark?RGB(255,184,111):RGB(155,67,0)):sub,144,0,w-150,h);
            return;
        }
        if(id==97){
            box(0,0,w,h,11,hot?active:surface);
            label(dark?L"\uE706":L"\uE708",Symbol,hot?accent:fg,0,0,w,h,true);return;
        }
        if(id==98){systemPanel(w,h,hot);return;}
        if(id==99){
            label(expanded?L"Свернуть   ↑":L"Подробнее   ↓",Small,hot?fg:accent,0,0,w,h,true);
            return;
        }
        if(id==122){
            box(0,0,w,h,12,surface);
            label(L"\uE7FC",Mark,accent,0,h/2-62,w,34,true);
            label(title,Title,fg,18,h/2-20,w-36,36,true);
            label(title==L"Нет совпадений"?L"Измените запрос или нажмите «Сбросить».":L"Нажмите «Добавить игру» и выберите её EXE-файл.",Normal,sub,16,h/2+24,w-32,26,true);return;
        }
        if(id==126){label(L"\uE721",Symbol,accent,0,0,w,h,true);return;}
        if(id==123){dot(8,h/2,4,mint);label(title,Small,sub,23,0,w-23,h);return;}
        if(id==124){label(title,Small,hot?fg:accent,1,0,w,h,true);return;}
        if(id==125){
            box(0,0,w,h,10,surface);
            label(L"\uE946",Symbol,accent,10,0,28,h,true);
            label(title,Small,sub,46,0,w-57,h);return;
        }
        if(id>=100&&id<110){
            static const wchar_t* symbols[]={L"\uE80F",L"\uE945",L"\uE9D9",L"\uE774",L"\uE9D5",L"\uE9D2",L"\uE7FC",L"\uE81C",L"\uE713",L"\uE946"};
            if(chosen||hot)box(0,0,w,h,10,chosen?active:hover);
            if(chosen)box(0,h/2-9,3,18,1.5f,accent);
            label(symbols[id-100],Symbol,chosen?accent:sub,10,0,32,h,true);
            label(title,chosen?Button:Normal,chosen?accent:fg,49,0,w-50,h);
            return;
        }
        if(id>=200&&id<=205&&(section==2||section==3||(section==4&&activeTab>0))){
            chosen=int(id)-200==activeTab;
            box(0,0,w,h,11,chosen?accent:edge);
            box(1,1,w-2,h-2,10,chosen?active:hot?hover:surface);
            if(chosen)box(w*.33f,h-4,w*.34f,3,1.5f,accent);
            label(title,w<170?Small:Button,chosen?accent:fg,4,0,w-8,h,true);
            return;
        }
        if(chosen)gradient(w,h,hot?RGB(148,102,255):RGB(127,80,250),RGB(89,53,218));
        else{box(0,0,w,h,12,hot?accent:edge);box(1,1,w-2,h-2,11,hot?hover:surface);}
        label(title,w<168?Small:Button,chosen?RGB(255,255,255):fg,4,0,w-8,h,true);
    }
    void draw(DRAWITEMSTRUCT& d,bool chosen,const GameRow* game=nullptr){
        wchar_t title[1024]{};GetWindowTextW(d.hwndItem,title,1024);
        if(!target&&factory){
            auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),float(dpi),float(dpi));
            factory->CreateDCRenderTarget(&props,&target);
        }
        bool painted=false;
        if(target&&faces[Button]&&SUCCEEDED(target->BindDC(d.hDC,&d.rcItem))&&SUCCEEDED(target->CreateSolidColorBrush(color(base),&pen))){
            auto size=target->GetSize();
            target->BeginDraw();target->Clear(color(base));
            if(game)gameRow(size.width,size.height,*game,(d.itemState&ODS_SELECTED)!=0);
            else if(d.CtlID!=121){
                paint(d.CtlID,title,size.width,size.height,chosen,GetPropW(d.hwndItem,L"GSOver")||(d.itemState&ODS_SELECTED));
                if(d.itemState&ODS_DISABLED&&d.CtlID!=90&&(d.CtlID<160||d.CtlID>162))box(0,0,size.width,size.height,0,base,.48f);
            }
            if((d.itemState&ODS_FOCUS)&&!(d.itemState&ODS_NOFOCUSRECT)&&
               !(SendMessageW(d.hwndItem,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS)){
                target->DrawRoundedRectangle(D2D1::RoundedRect({1.5f,1.5f,size.width-1.5f,size.height-1.5f},10,10),
                    ink(chosen?mint:accent,.9f),1.25f);
            }
            painted=SUCCEEDED(target->EndDraw());pen.Reset();
            if(!painted)target.Reset();
        }
        if(!painted){
            SetBkColor(d.hDC,chosen?active:base);SetTextColor(d.hDC,fg);
            ExtTextOutW(d.hDC,0,0,ETO_OPAQUE,&d.rcItem,nullptr,0,nullptr);
            DrawTextW(d.hDC,game?game->path.c_str():title,-1,&d.rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        }
        if(d.CtlID==90&&painted)DrawIconEx(d.hDC,px(5),(d.rcItem.bottom-px(36))/2,appIcon(px(36)),px(36),px(36),0,nullptr,DI_NORMAL);
        if(!painted&&(d.itemState&ODS_FOCUS))DrawFocusRect(d.hDC,&d.rcItem);
    }
};
