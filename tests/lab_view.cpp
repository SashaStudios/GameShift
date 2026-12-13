// Only the Windows test binary renders this synthetic comparison.
#include "../src/ui/style.hpp"
#include "../src/performance/html.hpp"
#include <iostream>
#define REQUIRE(c) if(!(c)){std::cerr<<"line "<<__LINE__<<" "<<#c;return 1;}
int main(){
    lab::Series data;
    for(int i=0;i<6;i++){
        std::stringstream input;
        input<<"Application,ProcessID,SwapChainAddress,MsBetweenPresents\n";
        double frame=(i%2?9.:11.)+(i/2-1)*.1;
        int count=int(60000/frame);
        for(int j=0;j<count;j++){
            double value=frame;
            if(j%115==0)value=i%2?26.:16.;
            if(j%1700==0)value=i%2?73.:59.;
            input<<"GameShift-SYNTHETIC,"<<i+1<<",1,"<<value<<"\n";
        }
        REQUIRE(data.add(input,i%2,std::to_string(i)))
    }
    REQUIRE(data.delta()&&*data.delta()>0)
    auto w=CreateWindowW(L"STATIC",L"Test",WS_POPUP,0,0,840,510,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    REQUIRE(w)
    Style style;style.init(w,true);
    style.performance.reset(data,true);
    REQUIRE(style.performance.data.compared&&style.performance.data.rows[1].direction<0)
    REQUIRE(style.performance.source==L"Учебные данные")
    auto html=lab::htmlReport(data,true);
    REQUIRE(html.find("Учебные данные")!=string::npos&&html.find("SYNTHETIC")==string::npos)
    ofstream report("lab-test.html",ios::binary);
    report<<html;
    report.close();REQUIRE(report)
    BITMAPINFO info{};
    auto& head=info.bmiHeader;head.biSize=sizeof(head);head.biWidth=840;head.biHeight=-510;
    head.biPlanes=1;head.biBitCount=32;head.biCompression=BI_RGB;
    auto dc=CreateCompatibleDC(nullptr);void* pixels=nullptr;
    auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    REQUIRE(dc&&bmp&&pixels)
    auto old=SelectObject(dc,bmp);
    DRAWITEMSTRUCT draw{};draw.CtlID=130;draw.hwndItem=w;draw.hDC=dc;draw.rcItem={0,0,840,510};
    style.draw(draw,false);
    GdiFlush();
    REQUIRE(style.target)
    size_t colored=0;
    for(int y=100;y<450;y+=3)for(int x=0;x<840;x+=3){
        auto c=GetPixel(dc,x,y);
        if(c==style.accent||c==style.mint)++colored;
    }
    REQUIRE(colored>200)
    BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(head);
    file.bfSize=file.bfOffBits+840*510*4;
    auto save=[&](const char* name){
        ofstream out(name,ios::binary);
        out.write(reinterpret_cast<char*>(&file),sizeof(file));
        out.write(reinterpret_cast<char*>(&head),sizeof(head));
        out.write(static_cast<char*>(pixels),840*510*4);
        out.close();return out.good();
    };
    REQUIRE(save("lab-test.bmp"))
    // This dataset exists only in the test target. It is not linked into GameShift.exe.
    insight::Capture fixture;
    fixture.when=L"0000-00-00 УЧЕБНЫЕ ДАННЫЕ";
    fixture.game=true;fixture.logs.fill(0);fixture.battery=false;
    fixture.hz=60;fixture.maximum=165;fixture.package=57;
    fixture.cpu={20,34,28,47,33,37,56,39,44,38};
    fixture.thread={73,96,99,100,79,97,98,96,92,99};
    fixture.engine={32,57,44,72,75,64,90,81,65,83};
    fixture.memory={43,43,45,46,52,56,55,53,53,54};
    fixture.temperature={51,54,55,58,59,62,65,66,68,67};
    auto& panel=style.diagnostics;
    panel.last=insight::review(fixture);
    REQUIRE(panel.last->checks.size()==2&&panel.last->thread.sustained())
    REQUIRE(panel.last->details.find(L"УЧЕБНЫЕ ДАННЫЕ")!=S::npos)
    draw.CtlID=140;
    style.draw(draw,false);
    GdiFlush();
    REQUIRE(style.target&&save("diagnostics-test.bmp"))
    REQUIRE(GetPixel(dc,50,50)!=style.base)
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);DestroyWindow(w);
    return 0;
}
