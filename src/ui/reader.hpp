#pragma once
#include "style.hpp"
#include <windowsx.h>

// The hidden EDIT retains the unabridged text for native selection and copying.
inline LRESULT CALLBACK readCards(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR context){
    auto& style=*reinterpret_cast<Style*>(context);
    auto& board=style.board;
    auto repaint=[&]{InvalidateRect(h,nullptr,FALSE);};
    auto scrollTo=[&](float v){
        v=clamp(v,0.f,board.limit());
        if(v!=board.scroll){board.scroll=v;board.hot=-1;repaint();}
    };
    auto invoke=[&](int i){
        if(i<0||i>=int(board.rows.size()))return;
        auto owner=GetParent(h);
        int id=board.rows[i].command;
        if(id==93){SetFocus(GetDlgItem(owner,id));return;}
        auto control=GetDlgItem(owner,id);
        if(control&&IsWindowVisible(control)&&IsWindowEnabled(control))
            SendMessageW(owner,WM_COMMAND,MAKEWPARAM(id,BN_CLICKED),LPARAM(control));
    };
    float x=GET_X_LPARAM(l)*96.f/style.dpi,y=GET_Y_LPARAM(l)*96.f/style.dpi;
    switch(msg){
    case WM_MOUSEWHEEL:
        scrollTo(board.scroll-GET_WHEEL_DELTA_WPARAM(w)*110.f/WHEEL_DELTA);return 0;
    case WM_GETDLGCODE:
        if(l&&reinterpret_cast<MSG*>(l)->message==WM_KEYDOWN&&(w==VK_RETURN||w==VK_SPACE||w==VK_PRIOR||w==VK_NEXT||w==VK_HOME||w==VK_END))return DLGC_WANTMESSAGE;
        return DLGC_WANTARROWS|DLGC_WANTCHARS;
    case WM_KEYDOWN:
        if((w=='C'||w=='A')&&(GetKeyState(VK_CONTROL)&0x8000)){
            HWND parent=GetParent(h),edit=GetDlgItem(parent,92);
            if(w=='A')SendMessageW(parent,WM_COMMAND,151,0);
            SendMessageW(edit,EM_SETSEL,0,-1);
            if(w=='C')SendMessageW(edit,WM_COPY,0,0);
            return 0;
        }
        switch(w){
        case VK_RETURN:case VK_SPACE:invoke(board.focus);return 0;
        case VK_UP:case VK_DOWN:{
            int direction=w==VK_UP?-1:1;
            if(board.next(direction)<0)scrollTo(board.scroll+56*direction);
            repaint();return 0;
        }
        case VK_HOME:scrollTo(0);return 0;
        case VK_END:scrollTo(board.limit());return 0;
        case VK_PRIOR:case VK_NEXT:scrollTo(board.scroll+(w==VK_PRIOR?-1:1)*max(40.f,board.viewport-40));return 0;
        }
        break;
    case WM_SETFOCUS:
        if(!board.dragging){board.focus=-1;board.next(1);repaint();}
        return 0;
    case WM_KILLFOCUS:board.keyboard=false;board.focus=-1;repaint();return 0;
    case WM_MOUSEMOVE:{
        if(board.dragging){
            scrollTo((y-board.grab)*board.limit()/max(1.f,board.viewport-board.thumb()));return 0;
        }
        TRACKMOUSEEVENT event{sizeof(event),TME_LEAVE,h,0};TrackMouseEvent(&event);
        auto i=board.at(x,y);
        if(i!=board.hot){board.hot=i;repaint();}
        SetCursor(LoadCursorW(nullptr,i<0?IDC_ARROW:IDC_HAND));return 0;
    }
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(nullptr,board.hot<0?IDC_ARROW:IDC_HAND));return TRUE;
    case WM_MOUSELEAVE:board.hot=-1;repaint();return 0;
    case WM_LBUTTONDOWN:{
        bool thumb=board.limit()>0&&x>=board.width-14;
        float old=board.scroll;
        SetFocus(h);board.scroll=old;board.keyboard=false;
        if(thumb){
            if(y<board.thumbY()||y>board.thumbY()+board.thumb())scrollTo(old+(y<board.thumbY()?-1:1)*board.viewport*.8f);
            else{board.dragging=true;board.grab=y-board.thumbY();SetCapture(h);}
        }else{
            board.focus=board.down=board.at(x,y);if(board.down>=0)SetCapture(h);
        }
        repaint();return 0;
    }
    case WM_CAPTURECHANGED:board.dragging=false;board.down=-1;repaint();return 0;
    case WM_LBUTTONUP:{
        auto hit=board.down;
        if(GetCapture()==h)ReleaseCapture();
        if(hit>=0&&board.at(x,y)==hit)invoke(hit);
        return 0;
    }
    case WM_NCDESTROY:RemoveWindowSubclass(h,readCards,1);break;
    }
    return DefSubclassProc(h,msg,w,l);
}
