#pragma once
#include "../core/windows.hpp"
#include "sheet.hpp"

// Only visible cards are drawn. Reflow runs when text, theme or width changes.
struct Board : sheet::Model {
    float width=0,viewport=0,extent=0,scroll=0,grab=0;
    int hot=-1,down=-1,focus=-1;
    bool dragging=false,keyboard=false;
    void clearPage(){
        rows.clear();width=scroll=extent=0;hot=down=focus=-1;
        dragging=keyboard=false;
    }
    float limit()const{return max(0.f,extent-viewport);}
    float thumb()const{return min(viewport,max(32.f,viewport*viewport/max(1.f,extent)));}
    float thumbY()const{return scroll*(viewport-thumb())/max(1.f,limit());}
    int at(float x,float y)const{
        for(size_t i=0;i<rows.size();++i){
            auto& r=rows[i];
            if(r.y>scroll+y)break;
            if(r.command&&x>=r.x&&x<r.x+r.width&&scroll+y<r.y+r.height)return int(i);
        }
        return -1;
    }
    int next(int direction){
        for(int n=focus<0?(direction<0?int(rows.size())-1:0):focus+direction;n>=0&&n<int(rows.size());n+=direction){
            if(rows[n].command){
                auto& r=rows[n];
                if(r.y<scroll)scroll=r.y;
                else if(r.y+r.height>scroll+viewport)scroll=r.y+r.height-viewport;
                focus=n;keyboard=true;
                return n;
            }
        }
        return -1;
    }
    template<class T> static float textHeight(T& t,const S& value,typename T::Face face,float w){
        if(value.empty())return 0;
        auto fmt=t.faces[face].Get();
        ComPtr<IDWriteTextLayout> layout;
        DWRITE_TEXT_METRICS m{};
        if(fmt&&SUCCEEDED(t.write->CreateTextLayout(value.c_str(),UINT32(value.size()),fmt,max(w,1.f),1000000,&layout))){
            DWRITE_TRIMMING noTrim{DWRITE_TRIMMING_GRANULARITY_NONE,0,0};
            layout->SetTrimming(&noTrim,nullptr);
            layout->SetWordWrapping(DWRITE_WORD_WRAPPING_EMERGENCY_BREAK);
            if(SUCCEEDED(layout->GetMetrics(&m)))return ceil(m.height)+2;
        }
        return 24;
    }
    template<class T> void arrange(T& t,float w,float h){
        using namespace sheet;
        if(width==w&&viewport==h)return;
        viewport=h;width=w;
        const float gap=h<235?7.f:10.f;
        const bool menu=rows.size()>=4&&rows.size()<=5&&rows[0].kind==Cover&&
            all_of(rows.begin()+1,rows.end(),[](auto& row){return row.kind==Card;});
        const bool dashboard=rows.size()>=4&&rows[0].kind==Tile;
        const float cover=rows.size()==1&&rows[0].kind==Cover?h:clamp(h*(menu&&rows.size()==5?.225f:.255f),99.f,150.f);
        float cardH=clamp(h*.186f,69.f,108.f);
        if(menu)cardH=clamp(floor((h-cover)/float(rows.size()-1)-gap),69.f,129.f);
        if(dashboard)cardH=clamp(floor((h-2*gap)/3),67.f,128.f);
        auto pack=[&](float space){
            float cursor=0;
            for(size_t i=0;i<rows.size();++i){
                auto& r=rows[i];
                r.x=0;r.y=cursor;r.width=space;
                if(r.kind==Tile){
                    bool pair=i+1<rows.size()&&rows[i+1].kind==Tile;
                    auto place=[&](Row& cell,float x){
                        cell.width=pair?(space-gap)/2:space;cell.x=x;cell.y=cursor;
                        cell.height=max(h<225?62.f:dashboard?cardH:77.f,40+textHeight(t,cell.body,T::Button,cell.width-78));
                    };
                    place(r,0);
                    if(pair){
                        auto& other=rows[++i];place(other,r.width+gap);
                        r.height=other.height=max(r.height,other.height);
                    }
                }else if(r.kind==Cover){
                    r.first=textHeight(t,r.title,T::Title,space-187);
                    r.height=max(cover,r.first+textHeight(t,r.body,T::Normal,space-187)+54);
                }else if(r.kind==Heading){
                    r.height=max(29.f,textHeight(t,r.title,T::Button,space-(r.body.empty()?12:250))+6);
                }else if(r.kind==Note){
                    r.height=max(48.f,textHeight(t,r.body,T::Normal,space-70)+22);
                }else if(r.kind==Entry){
                    r.first=textHeight(t,r.title,T::Button,space-74-(r.body.empty()?0.f:180.f)-(r.badge.empty()?0.f:185.f));
                    if(!r.body.empty())r.first=max(r.first,textHeight(t,r.body,T::Small,176));
                    r.height=max(46.f,r.first+14);
                }else{
                    float available=space-(r.command?108:84);
                    r.first=textHeight(t,r.title,T::Button,available);
                    r.height=max(cardH,r.first+textHeight(t,r.body,T::Normal,available)+23);
                }
                cursor+=r.height+(r.kind==Entry?5.f:gap);
            }
            return rows.empty()?0.f:rows.back().y+rows.back().height;
        };
        extent=pack(w);
        if(extent>h)extent=pack(w-14);
        scroll=clamp(scroll,0.f,limit());
    }
    template<class T> void paint(T& t,float w,float h){
        using namespace sheet;
        arrange(t,w,h);
        const COLORREF palette[]={t.accent,t.mint,t.dark?RGB(113,194,255):RGB(17,103,184),
            t.dark?RGB(255,193,119):RGB(153,77,0),t.sub};
        auto multiline=[&](const S& s,typename T::Face f,COLORREF c,float x,float y,float ww,float hh){
            auto face=t.faces[f].Get();if(!face||s.empty())return;
            ComPtr<IDWriteTextLayout> layout;
            if(ww<=0||hh<=0||FAILED(t.write->CreateTextLayout(s.c_str(),UINT32(s.size()),face,ww,hh,&layout)))return;
            DWRITE_TRIMMING noTrim{DWRITE_TRIMMING_GRANULARITY_NONE,0,0};
            layout->SetTrimming(&noTrim,nullptr);
            layout->SetWordWrapping(DWRITE_WORD_WRAPPING_EMERGENCY_BREAK);
            layout->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            t.target->DrawTextLayout({x,y},layout.Get(),t.ink(c),D2D1_DRAW_TEXT_OPTIONS_CLIP);
        };
        auto begin=lower_bound(rows.begin(),rows.end(),scroll,[](const Row& r,float y){return r.y+r.height<y;});
        for(auto it=begin;it!=rows.end()&&it->y<scroll+h;++it){
            auto& r=*it;
            float x=r.x,y=r.y-scroll,ww=r.width,hh=r.height,cy=y+hh*.5f;
            int index=int(it-rows.begin());
            auto accent=palette[r.tone];
            bool highlight=r.command&&(index==hot||(index==focus&&keyboard));
            if(r.kind==Cover){
                const auto white=RGB(255,255,255),ice=RGB(129,255,231);
                const auto end=r.tone==1?RGB(12,97,111):r.tone==2?RGB(44,73,160):r.tone==3?RGB(132,56,81):RGB(83,46,177);
                t.target->SetTransform(D2D1::Matrix3x2F::Translation(0,y));
                t.box(0,0,ww,hh,18,RGB(39,33,90));t.gradient(ww,hh,RGB(33,29,74),end);
                float cx=ww-82,mid=hh/2,radius=min(37.f,hh*.31f);
                for(int k=0;k<39;k++){
                    float xx=ww-22-((k*179)%339)*.001f*ww;
                    t.dot(xx,9+(hh-18)*float((k*83)%97)/97,k%6?0.8f:1.5f,white,.26f);
                }
                for(int k=13;k>=1;--k)t.dot(cx,mid,radius*(1+k*.068f),ice,.017f);
                for(int k=0;k<3;k++){
                    float rad=radius*(1+.28f*k);
                    t.target->DrawEllipse(D2D1::Ellipse({cx,mid},rad,rad),t.ink(white,.45f-k*.15f),1);
                }
                t.dot(cx,mid,radius,RGB(21,20,70),.65f);
                t.dot(cx+radius*1.024f,mid-radius*.768f,3.5f,ice);
                t.dot(cx-radius*1.248f,mid+radius*.936f,2.5f,white);
                t.label(r.icon,T::Emblem,ice,cx-27,mid-27,54,54,true);
                t.target->SetTransform(D2D1::Matrix3x2F::Identity());
                float subH=textHeight(t,r.body,T::Normal,ww-187);
                float top=cy-(r.first+subH+30)*.5f;
                t.dot(24,top+10,3.5f,ice);
                t.label(r.badge,T::Small,ice,36,top,ww-202,20);
                multiline(r.title,T::Title,white,20,top+23,ww-187,r.first);
                multiline(r.body,T::Normal,RGB(233,233,255),21,top+29+r.first,ww-187,subH);
                continue;
            }
            if(r.kind==Heading){
                multiline(r.title,T::Button,t.fg,4,y,ww-(r.body.empty()?12:250),hh);
                t.label(r.body,T::Small,t.sub,ww-242,y,240,hh,true);
                continue;
            }
            float radius=r.kind==Entry?10.f:14.f;
            t.box(x,y,ww,hh,radius,highlight?accent:t.edge);
            t.box(x+1,y+1,ww-2,hh-2,radius-1,highlight?t.hover:t.surface);
            const float iconSize=r.kind==Entry?28.f:r.kind==Note?0.f:38.f;
            float left=x+(r.kind==Entry?11:15);
            if(iconSize)t.box(left,cy-iconSize/2,iconSize,iconSize,iconSize*.29f,accent,.125f);
            t.label(r.icon,iconSize>30?T::Mark:T::Symbol,accent,left,cy-19,iconSize?iconSize:22,38,true);
            if(r.kind==Tile){
                float subH=textHeight(t,r.body,T::Button,ww-78);
                float top=cy-(subH+22)/2;
                t.label(r.title,T::Small,t.sub,x+64,top,ww-78,20);
                multiline(r.body,T::Button,t.fg,x+64,top+22,ww-78,subH);
            }else if(r.kind==Note){
                multiline(r.body,T::Normal,t.sub,x+49,y+5,ww-70,hh-10);
            }else if(r.kind==Entry){
                float end=ww-12;
                if(!r.badge.empty()){
                    float badge=r.badge.size()>16?180.f:r.badge.size()>10?135.f:103.f;
                    end-=badge;
                    t.box(end,cy-13,badge,26,9,accent,.11f);
                    t.label(r.badge,T::Small,accent,end,cy-13,badge,26,true);
                }
                if(!r.body.empty()){
                    end-=180;
                    multiline(r.body,T::Small,t.sub,end,cy-hh/2+2,176,hh-4);
                }
                multiline(r.title,T::Button,t.fg,51,y+4,end-57,hh-8);
            }else{
                float available=ww-(r.command?108:84);
                float subH=textHeight(t,r.body,T::Normal,available);
                float top=cy-(r.first+subH+4)*.5f;
                multiline(r.title,T::Button,t.fg,67,top,available,r.first);
                multiline(r.body,T::Normal,t.sub,67,top+r.first+4,available,subH);
                if(r.command)t.label(L"\uE76C",T::Symbol,highlight?accent:t.sub,ww-38,y,30,hh,true);
            }
        }
        if(limit()>0){
            t.box(w-7,0,5,h,2.5f,t.edge,.6f);
            t.box(w-8,thumbY(),7,thumb(),3.5f,dragging?t.accent:t.sub,dragging?1.f:.62f);
        }
    }
};
