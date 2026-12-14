#pragma once
#include "results.hpp"
#include <array>
namespace lab {
struct Metric {
    const wchar_t* label;
    double Sample::*field;
    bool lowerBetter;
};
inline constexpr std::array<Metric,7> metrics{{
    {L"Средний FPS",&Sample::fps,false},
    {L"1% Low",&Sample::low,false},
    {L"0,1% Low",&Sample::rare,false},
    {L"Кадр, мс",&Sample::median,true},
    {L"p95, мс",&Sample::p95,true},
    {L"p99, мс",&Sample::p99,true},
    {L"Длинных / мин",nullptr,true}
}};
struct Pair {
    Series::Range before{},after{};
    std::optional<double> percent;
    int direction=0; // 1 is favourable. Zero means the ranges overlap.
};
struct Snapshot {
    Series::State state=Series::State::empty;
    size_t count[2]{};
    Series::Range durations[2]{};
    std::array<Pair,metrics.size()> rows{};
    bool compared=false;
};
inline Series::Range values(const Series& s,int group,const Metric& m){
    if(m.field)return s.range(group,m.field);
    std::vector<double> v;
    for(const auto& r:s.runs[group])v.push_back(r.stalls*60./r.seconds);
    if(v.empty())return {};
    auto bounds=std::minmax_element(v.begin(),v.end());
    return {*bounds.first,median(v),*bounds.second};
}
inline Snapshot snapshot(const Series& s,bool confirmed){
    Snapshot out;
    out.state=s.state();
    if(out.state==Series::State::invalid)return out;
    for(int group=0;group<2;group++){
        out.count[group]=s.runs[group].size();
        out.durations[group]=s.range(group,&Sample::seconds);
    }
    out.compared=confirmed&&out.state==Series::State::ready;
    for(size_t i=0;i<metrics.size();i++){
        auto& m=metrics[i];auto& row=out.rows[i];
        row.before=values(s,0,m);row.after=values(s,1,m);
        if(!out.compared)continue;
        if(row.before.middle>0){
            double change=(row.after.middle/row.before.middle-1)*100;
            if(std::isfinite(change))row.percent=change;
        }else if(!row.after.middle)row.percent=0.;
        auto t=trend(row.before,row.after);
        if(t!=Trend::overlapping)row.direction=(t==Trend::higher)!=m.lowerBetter?1:-1;
    }
    return out;
}
inline std::wstring fmt(double value,int digits=2){
    std::wostringstream s;s.imbue(std::locale::classic());
    s<<std::fixed<<std::setprecision(digits)<<value;
    auto v=s.str();std::replace(v.begin(),v.end(),L'.',L',');return v;
}
inline std::wstring durationText(Series::Range r){
    const auto from=fmt(r.minimum,1),to=fmt(r.maximum,1);
    return (from==to?from:from+L" – "+to)+L" с";
}
inline bool constantPair(const Pair& row){
    return row.before.minimum==row.before.maximum&&row.after.minimum==row.after.maximum
        &&row.before.minimum==row.after.minimum;
}
inline std::wstring difference(const Pair& row){
    if(!row.percent)return L"из нуля";
    double v=*row.percent;
    if(!v)return L"0 %";
    if(std::abs(v)<.005)return v>0?L"+<0,01 %":L"−<0,01 %";
    return (v>0?L"+":L"−")+fmt(std::abs(v))+L" %";
}
inline std::wstring guidance(const Snapshot& s){
    using State=Series::State;
    if(s.compared){
        const int fps=s.rows[0].direction,low=s.rows[1].direction;
        if(constantPair(s.rows[0]))return L"Средний FPS одинаков во всех записях. Проверьте 1% Low и время кадра.";
        if(fps>0&&low<0)return L"FPS вырос, но 1% Low снизился. Проверьте просадки.";
        if(fps<0&&low>0)return L"FPS снизился, но 1% Low вырос. Сравните плавность.";
        if(fps>0)return L"После изменения FPS выше во всех записях. Проверьте также 1% Low.";
        if(fps<0)return L"После изменения FPS ниже во всех записях. Проверьте исходный режим.";
        return L"Диапазоны FPS пересекаются. Повторите замеры в одинаковых условиях.";
    }
    switch(s.state){
    case State::empty:return L"Запишите по три замера в одной сцене или загрузите CSV из PresentMon.";
    case State::duration:{
        double lo=s.count[0]?s.durations[0].minimum:s.durations[1].minimum;
        if(s.count[1])lo=std::min(lo,s.durations[1].minimum);
        double hi=std::max(s.durations[0].maximum,s.durations[1].maximum);
        return L"Разница больше 5% ("+fmt(lo,1)+L"–"+fmt(hi,1)+L" с). Уберите неподходящий замер.";
    }
    case State::insufficient:
    case State::unequal:{
        auto goal=std::max<size_t>({3,s.count[0],s.count[1]});
        return L"Нужно ещё замеров в «До» — "+std::to_wstring(goal-s.count[0])+L", в «После» — "+std::to_wstring(goal-s.count[1])+L".";
    }
    case State::invalid:return L"Некорректные показатели. Проверьте исходные данные.";
    default:return L"Длительности и число записей подходят. Нажмите «Сравнить» для проверки условий.";
    }
}
}
