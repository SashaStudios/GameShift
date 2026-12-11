#pragma once
#include "../core/windows.hpp"
struct Style {
    HFONT font=nullptr;
    HBRUSH bg=nullptr,panel=nullptr;
    COLORREF fg{},base{},surface{};
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> write;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<IDWriteTextFormat> text,brand;
    int dpi=96;
    int px(int v)const{return MulDiv(v,dpi,96);}
    void clear(){
        if(font)DeleteObject(font);
        if(bg)DeleteObject(bg);
        if(panel)DeleteObject(panel);
    }
    ~Style(){clear();}
    void init(HWND w,bool dark){
        clear();dpi=GetDpiForWindow(w);
        fg=dark?RGB(230,237,251):RGB(24,36,60);
        base=dark?RGB(14,20,33):RGB(238,243,250);
        surface=dark?RGB(26,36,55):RGB(255,255,255);
        bg=CreateSolidBrush(base);panel=CreateSolidBrush(surface);
        font=CreateFontW(-px(16),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        if(!factory)D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf());
        if(!write)DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(write.GetAddressOf()));
        target.Reset();text.Reset();brand.Reset();
        if(!write)return;
        auto make=[&](float size,ComPtr<IDWriteTextFormat>& format){
            if(SUCCEEDED(write->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"ru-RU",&format))){
                format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        };
        make(15,text);make(24,brand);
    }
    static D2D1_COLOR_F color(COLORREF c){
        return D2D1::ColorF(GetRValue(c)/255.f,GetGValue(c)/255.f,GetBValue(c)/255.f);
    }
    void draw(DRAWITEMSTRUCT& d,bool chosen){
        wchar_t label[128]{};GetWindowTextW(d.hwndItem,label,128);
        bool logo=d.CtlID==90,accent=chosen||(d.itemState&ODS_SELECTED);
        auto paper=accent?RGB(61,81,210):logo?base:surface;
        auto ink=accent?RGB(255,255,255):fg;
        if(!target&&factory){
            auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),float(dpi),float(dpi));
            factory->CreateDCRenderTarget(&props,&target);
        }
        ComPtr<ID2D1SolidColorBrush> brush;
        if(target&&brand&&text&&SUCCEEDED(target->BindDC(d.hDC,&d.rcItem))&&SUCCEEDED(target->CreateSolidColorBrush(color(paper),&brush))){
            auto size=target->GetSize();
            auto box=D2D1::RectF(0,0,size.width,size.height);
            target->BeginDraw();target->Clear(color(base));
            target->FillRoundedRectangle(D2D1::RoundedRect(box,8,8),brush.Get());
            brush->SetColor(color(ink));
            target->DrawText(label,UINT32(wcslen(label)),logo?brand.Get():text.Get(),box,brush.Get());
            if(FAILED(target->EndDraw()))target.Reset();
        }else{
            SetBkColor(d.hDC,paper);SetTextColor(d.hDC,ink);
            ExtTextOutW(d.hDC,0,0,ETO_OPAQUE,&d.rcItem,nullptr,0,nullptr);
            DrawTextW(d.hDC,label,-1,&d.rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
        if(d.itemState&ODS_FOCUS)DrawFocusRect(d.hDC,&d.rcItem);
    }
};