#pragma once
#include "../core/windows.hpp"
struct ServiceTile {
    S title,hint,status;
    bool enabled=false,chosen=false,review=false;
    template<class T> void paint(T& t,int index,float w,float h,bool hot)const{
        const wchar_t* icons[]={L"\uE721",L"\uE707",L"\uE8B2"};
        const COLORREF colors[]={t.accent,t.mint,t.dark?RGB(113,194,255):RGB(17,103,184)};
        auto tone=colors[index];
        auto tag=review?(t.dark?RGB(255,198,125):RGB(160,84,8)):chosen?t.mint:enabled?t.accent:t.sub;
        t.box(0,0,w,h,14,chosen?t.mint:enabled&&hot?t.accent:t.edge);
        t.box(1,1,w-2,h-2,13,hot&&enabled?t.hover:t.surface);
        if(chosen)t.box(1,1,w-2,h-2,13,t.mint,.06f);
        const float cy=h/2,x=69;
        t.box(15,cy-20,40,40,12,tone,.14f);
        t.label(icons[index],T::Mark,tone,15,cy-20,40,40,true);
        const bool tight=h<91||w<735;
        t.label(title,T::Button,t.fg,x,cy-(tight?30:32),w-270,24);
        auto face=tight?T::Small:T::Normal;
        auto fmt=t.faces[face].Get();
        if(fmt)fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        t.label(hint,face,t.sub,x,cy-6,w-255,tight?38.f:44.f);
        if(fmt)fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        t.box(w-178,cy-14,126,28,12,tag,.105f);
        t.label(status,T::Small,tag,w-178,cy-14,126,28,true);
        if(enabled||chosen){
            t.box(w-39,cy-11,22,22,6,chosen?t.mint:t.sub);
            if(chosen)t.label(L"\uE73E",T::Symbol,t.base,w-39,cy-11,22,22,true);
            else t.box(w-37.5f,cy-9.5f,19,19,4.5f,t.surface);
        }else t.label(L"\uE72E",T::Symbol,t.sub,w-41,cy-13,26,26,true);
    }
};
