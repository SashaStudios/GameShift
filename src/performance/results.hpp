#pragma once
#include "frames.hpp"
#include <iomanip>
#include <locale>
namespace lab {
inline std::string decimal(double value){
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::fixed<<std::setprecision(3)<<value;
    auto text=out.str();
    std::replace(text.begin(),text.end(),'.',',');
    return text;
}
// Только числовые поля и константы. Не переносим пользовательские строки из CSV.
inline std::string exportRuns(const Series& data){
    if(data.runs[0].empty()&&data.runs[1].empty())return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<"\xef\xbb\xbfИсточник;Группа;Замер;Секунды;FPS;1% Low;0,1% Low;Медиана (мс);p95 (мс);p99 (мс);Длинные кадры;Длинные кадры в минуту\r\n";
    for(int i=0;i<2;i++){
        size_t index=0;
        for(auto& r:data.runs[i]){
            if(!std::isfinite(r.seconds)||r.seconds<=0)return {};
            out<<(data.livePath.empty()?"PresentMon":"DXGI")<<';'<<(i?"После":"До")<<';'<<++index;
            for(double v:{r.seconds,r.fps,r.low,r.rare,r.median,r.p95,r.p99}){
                if(!std::isfinite(v)||v<=0)return {};
                out<<';'<<decimal(v);
            }
            out<<';'<<r.stalls<<';'<<decimal(r.stalls*60./r.seconds)<<"\r\n";
        }
    }
    return out.str();
}
enum class Trend { overlapping, higher, lower };
inline Trend trend(Series::Range a,Series::Range b){
    if(b.minimum>a.maximum)return Trend::higher;
    if(b.maximum<a.minimum)return Trend::lower;
    return Trend::overlapping;
}
}
