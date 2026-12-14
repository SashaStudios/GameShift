#include "../src/ui/sheet.hpp"
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Line "<<__LINE__<<"\n";return 1;}} while(0)
int main(){
    using namespace sheet;
    Model m;
    CHECK(readable(L"Данные   •   пример   /   запись")==L"Данные • пример / запись");
    CHECK(threadLabel(L"0,_Total")==L"Группа 0   ·   все потоки");
    CHECK(threadLabel(L"1,4")==L"Группа 1   ·   поток 4");
    CHECK(clockLabel(L"2026-12-13 14:25:00")==L"13.12.2026   ·   14:25:00");
    m.network(L"ICMP   •   ответов 10 из 10\nСреднее время 3.5 мс    Пик 7 мс\nМедиана   3.0 мс",1);
    CHECK(m.rows.size()==4&&m.rows[1].body==L"3,5 мс"&&m.rows[2].body==L"7 мс");
    m.rows.clear();
    m.process(L"Память\r\n403 МиБ      17 / 3      Game Shift.exe\r\nн/д      4 / 0      System\r\n",0);
    CHECK(m.rows.size()==3&&m.rows[1].title==L"Game Shift.exe"&&m.rows[1].badge==L"403 МиБ");
    CHECK(m.rows[2].badge==L"Нет данных");
    m.rows.clear();
    m.process(L"Службы\nРаботает    Имя службы\nОстановлена    Ещё одна\nОшибка",1);
    CHECK(m.rows.size()==4&&m.rows[1].tone==1&&m.rows.back().body==L"Ошибка");
    m.rows.clear();
    m.process(L"Сводка\nОписание\n8.23%     7 / 12     game.exe   (124)",3);
    CHECK(m.rows[1].title==L"game.exe   (124)"&&m.rows[1].badge==L"8,23%");
    m.rows.clear();
    m.connectionList(L"Соединения по программам   •   12:00\nTCP\nСеть\nОписание\nИгра   •   тест   (12)    •    4 / н/д    •    5 / 2");
    CHECK(m.rows.size()==3&&m.rows[2].body==L"TCP   4 / н/д      UDP   5 / 2");
    m.rows.clear();
    m.history(L"13.12   09:01    GameShift    План записан\n13.12   09:03    GameShift    Восстановлено\nФоновая задача   •   последняя операция\nНе выбрана");
    CHECK(m.rows.size()==4&&m.rows[2].title==L"Восстановлено"&&m.rows[3].title==L"План записан");
    m.rows.clear();
    m.diagnostics(L"Время\nПояснение\n1. Вывод\nЧто случилось\nЧто сделать   •   Действие\nПроцессор   •   Источник\nСреднее 15%",0);
    CHECK(m.rows.size()==4&&m.rows[2].body==L"Действие"&&m.rows[3].body.find(L"Источник")!=Text::npos);
    m.rows.clear();
    m.network(L"Сеть\nКарточка\nПриём 0\nВсего 100\nУстановленные соединения\nApp    × 2",0);
    CHECK(m.rows.size()==4&&m.rows[1].body.find(L"100")!=Text::npos&&m.rows.back().badge==L"× 2");
    for(auto text:{Text{},Text(L"\r\n\n"),Text(L"   •   "),Text(2500,L'Я'),Text(L"1. Текст\n2. Ещё\nВывод\n0\n")})
        for(int i=0;i<=3;i++){
            m.rows.clear();m.process(text,i);m.network(text,i);m.diagnostics(text,i);m.history(text);m.lab(text);
        }
    return 0;
}
