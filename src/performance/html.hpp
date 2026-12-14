#pragma once
#include "compare.hpp"
namespace lab {
// No filenames, paths or other imported strings are included in the report.
inline std::string htmlReport(const Series& s,bool confirmed){
    auto view=snapshot(s,confirmed);
    if(!view.compared)return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<R"HTML(<!doctype html><html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>GameShift — сравнение замеров</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#0d0f18;color:#f3f4ff;font:16px/1.5 "Segoe UI",sans-serif}
main{max-width:990px;margin:auto;padding:30px min(4%,40px)}header{display:flex;justify-content:space-between;align-items:center;color:#b6a1ff;font-weight:700;gap:16px}header span{text-align:right;font-size:14px}.insight{padding:14px 18px;border-radius:12px;background:#24263f;color:#eeeaff;border-left:4px solid #af98ff}
h1{margin:24px 0 0;font-size:clamp(24px,4vw,36px)}h2{margin:30px 0 10px;font-size:20px}
p,small,th{color:#bdc5dd}p{max-width:75ch}section{overflow:auto;border-radius:15px;border:1px solid #30354c}
table{min-width:640px;border-collapse:collapse;width:100%;font-variant-numeric:tabular-nums;background:#191c2b}
th,td{padding:12px 15px;border-bottom:1px solid #30354c;text-align:right;white-space:nowrap}th:first-child,td:first-child{text-align:left}
th{font-size:14px;background:#232638}tr:last-child td{border:0}small{display:block;font-size:12px}
i{display:block;min-width:0;height:5px;border-radius:4px;margin:4px 0;background:#af98ff}i+i{background:#4be0c2}
.up{color:#50e2c3}.down{color:#ff92a5}.flat{color:#c4cbde}b{font-weight:600}
@media screen and (max-width:720px){
main{padding:20px 12px}section:first-of-type{background:#191c2b}
section:first-of-type table,section:first-of-type tbody{display:block;min-width:0}
section:first-of-type thead{position:absolute;clip-path:inset(50%);width:1px;height:1px;overflow:hidden}
section:first-of-type tr{display:grid;grid-template-columns:1fr 1fr;padding:12px;gap:4px 10px;border-bottom:1px solid #30354c}
section:first-of-type td{padding:0;border:0;text-align:left;white-space:normal;overflow-wrap:anywhere}
section:first-of-type td:first-child{grid-column:1/-1}
section:first-of-type td:nth-child(2)::before{content:"До ";color:#bba9ff}
section:first-of-type td:nth-child(3)::before{content:"После ";color:#59e5ca}
section:first-of-type td:nth-child(3),section:first-of-type td:nth-child(5){text-align:right}
section:first-of-type td:nth-child(n+4){font-weight:600;margin-top:3px}
}
@media print{body,table,th,.insight{background:white;color:#111}p,small,header,.up,.down,.flat{color:#222}section{overflow:visible;border:0}table{font-size:11px;min-width:0}th,td{padding:4px}tr{break-inside:avoid}}
</style><main><header>GameShift <span>)HTML";
    if(s.game=="GameShift-SYNTHETIC")out<<"Учебные данные · ";
    out<<(s.livePath.empty()?"PresentMon":"DXGI")<<"</span></header>"
       <<"<h1>Сравнение замеров</h1>";
    const int fps=view.rows[0].direction,low=view.rows[1].direction;
    if(fps>0&&low<0)out<<"<p class=insight>Средний FPS вырос, но 1% Low снизился. Проверьте просадки.</p>";
    else if(fps<0&&low>0)out<<"<p class=insight>Средний FPS снизился, но 1% Low вырос. Сравните плавность.</p>";
    out<<"<p>Замеров в каждой группе — "<<view.count[0]
       <<". В таблице показаны медианы и диапазоны от минимума до максимума.</p>"
       <<"<section><table><thead><tr><th>Показатель</th><th>До</th><th>После</th><th>Изменение</th><th>Оценка</th></tr></thead><tbody>";
    const char* names[]={"Средний FPS","1% Low","0,1% Low","Кадр, мс","p95, мс","p99, мс","Длинных / мин"};
    for(size_t i=0;i<view.rows.size();++i){
        auto& row=view.rows[i];
        auto maximum=std::max(row.before.middle,row.after.middle);
        out<<"<tr><td><b>"<<names[i]<<"</b>";
        for(auto v:{row.before.middle,row.after.middle})out<<"<i style=\"width:"<<int(maximum?100*(v/maximum):0)<<"%\"></i>";
        for(auto r:{row.before,row.after})out<<"<td>"<<decimal(r.middle)<<"<small>"<<decimal(r.minimum)<<" – "<<decimal(r.maximum)<<"</small>";
        out<<"<td>";
        if(row.percent)out<<(*row.percent>0?"+":"")<<decimal(*row.percent)<<" %";
        else out<<"из нуля";
        out<<(row.direction>0?"<td class=up>Лучше":row.direction<0?"<td class=down>Хуже":
            constantPair(row)?"<td class=flat>Ровно":"<td class=flat>Разброс")<<"</tr>";
    }
    out<<R"HTML(</tbody></table></section>
<p>Фиолетовая полоса показывает «До», мятная — «После». Масштаб отдельный для каждой строки, от нуля до большей медианы. Для FPS и Low больше — лучше, для времени кадра и длинных кадров — наоборот. Если диапазоны пересекаются, устойчивое изменение по этим замерам определить нельзя. При росте с нуля процент не вычисляется.</p>
<h2>Все записи</h2><section><table><thead><tr><th>Группа</th><th>Сек.</th><th>FPS</th><th>1% Low</th><th>0,1% Low</th><th>p99, мс</th><th>Длинных</th></tr></thead><tbody>)HTML";
    for(int g=0;g<2;g++){
        size_t index=0;
        for(auto r:s.runs[g]){
            out<<"<tr><td>"<<(g?"После":"До")<<" · "<<++index;
            for(double v:{r.seconds,r.fps,r.low,r.rare,r.p99})out<<"<td>"<<decimal(v);
            out<<"<td>"<<r.stalls<<"</tr>";
        }
    }
    out<<"</tbody></table></section><p>1% Low и 0,1% Low рассчитаны по среднему времени самых медленных кадров. Длинным считается интервал больше 50 мс и трёх медианных интервалов записи. p99 — граница для 99% интервалов. Замеры отражают вызовы Present. Разница сама по себе не доказывает эффект оптимизации.</p></main></html>";
    return out.str();
}
}
