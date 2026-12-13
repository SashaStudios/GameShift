#pragma once
#include "style.hpp"
#include "../profiles/filter.hpp"

// Native list and edit controls retain keyboard navigation, selection and copying.
struct ProfileView {
    HWND window{},search{},list{},empty{},caption{},reset{};
    uint64_t live=0;
    void init(HWND w){
        window=w;
        search=GetDlgItem(w,120);list=GetDlgItem(w,121);empty=GetDlgItem(w,122);
        caption=GetDlgItem(w,123);reset=GetDlgItem(w,124);
        SendMessageW(search,EM_SETLIMITTEXT,256,0);
        SendMessageW(search,EM_SETCUEBANNER,TRUE,LPARAM(L"Поиск по игре или папке"));
    }
    int selected(const Settings& prefs)const{
        const LRESULT row=SendMessageW(list,LB_GETCURSEL,0,0);
        if(row==LB_ERR)return -1;
        const LRESULT id=SendMessageW(list,LB_GETITEMDATA,row,0);
        return id>=0&&size_t(id)<prefs.games.size()?int(id):-1;
    }
    void draw(DRAWITEMSTRUCT& d,Style& theme,const Settings& prefs){
        if(d.itemID==UINT(-1)||d.itemData>=prefs.games.size()){
            FillRect(d.hDC,&d.rcItem,theme.bg);return;
        }
        const size_t i=d.itemData;
        Style::GameRow game{prefs.games[i],prefs.excluded(i),(live&(1ull<<i))!=0};
        theme.draw(d,(d.itemState&ODS_SELECTED)!=0,&game);
    }
    void activity(uint64_t mask){
        if(live!=mask){
            live=mask;
            if(IsWindowVisible(list))InvalidateRect(list,nullptr,FALSE);
        }
    }
    void selection(const Settings& prefs){
        int id=selected(prefs);
        EnableWindow(GetDlgItem(window,201),id>=0);
        EnableWindow(GetDlgItem(window,203),id>=0);
        SetDlgItemTextW(window,203,id>=0&&prefs.excluded(id)?L"Снять исключение":L"Только вручную");
        SetDlgItemTextW(window,202,prefs.automatic?L"Выключить авто":L"Включить авто");
        S message=id<0?L"Добавьте EXE самой игры. Если запускаете её через лаунчер, выберите файл игрового процесса.":prefs.games[id];
        if(id>=0)message+=prefs.excluded(id)?L"\r\nИсключена из автоматического режима.":prefs.automatic?
            L"\r\nДля этой игры включён автоматический режим.":L"\r\nСейчас действует ручной режим. Можно включить автоматический для всех игр без исключений.";
        SetDlgItemTextW(window,92,message.c_str());
    }
    void refresh(const Settings& prefs,int preferred=-1){
        if(preferred<0)preferred=selected(prefs);
        wchar_t input[257]{};GetWindowTextW(search,input,257);
        auto ids=profiles::matches(prefs,input);
        SendMessageW(list,WM_SETREDRAW,FALSE,0);
        SendMessageW(list,LB_RESETCONTENT,0,0);
        int choose=0;
        for(size_t id:ids){
            auto row=SendMessageW(list,LB_ADDSTRING,0,LPARAM(prefs.games[id].c_str()));
            if(row<0)continue;
            if(SendMessageW(list,LB_SETITEMDATA,row,LPARAM(id))==LB_ERR){
                SendMessageW(list,LB_DELETESTRING,row,0);continue;
            }
            if(int(id)==preferred)choose=int(row);
        }
        auto count=SendMessageW(list,LB_GETCOUNT,0,0);
        if(count>0)SendMessageW(list,LB_SETCURSEL,choose,0);
        SendMessageW(list,WM_SETREDRAW,TRUE,0);
        ShowWindow(list,count>0?SW_SHOW:SW_HIDE);
        ShowWindow(empty,count>0?SW_HIDE:SW_SHOW);
        SetWindowTextW(empty,prefs.games.empty()?L"Пока нет игр":L"Нет совпадений");
        S status=prefs.automatic?L"Автоматический режим":L"Ручной режим";
        status+=L"    •    Игры  "+to_wstring(count)+L" из "+to_wstring(prefs.games.size());
        SetWindowTextW(caption,status.c_str());
        EnableWindow(reset,input[0]!=0);
        InvalidateRect(list,nullptr,TRUE);
        selection(prefs);
    }
    void layout(const Style& theme,bool visible,int x,int width,int height){
        auto px=[&](int v){return theme.px(v);};
        auto place=[&](HWND control,int l,int y,int w,int h,bool show){
            SendMessageW(control,WM_SETFONT,WPARAM(theme.font),FALSE);
            MoveWindow(control,l,y,w,h,FALSE);
            ShowWindow(control,visible&&show?SW_SHOW:SW_HIDE);
        };
        bool any=SendMessageW(list,LB_GETCOUNT,0,0)>0;
        int start=x+width-px(302);
        place(GetDlgItem(window,126),start-px(58),px(132),px(55),px(38),true);
        place(caption,x,px(132),width-px(364),px(38),true);
        place(search,start,px(137),px(214),px(27),true);
        SendMessageW(search,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(8),px(8)));
        place(reset,x+width-px(86),px(132),px(86),px(38),true);
        SendMessageW(list,LB_SETITEMHEIGHT,0,px(75));
        place(list,x,px(180),width,max(px(94),height-px(284)),any);
        place(empty,x,px(180),width,max(px(94),height-px(284)),!any);
    }
};
