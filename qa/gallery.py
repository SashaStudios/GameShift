"""Создаёт автономную галерею из снимков окна, сделанных на стенде Windows."""
from base64 import b64encode
from html import escape
from pathlib import Path
from sys import argv
from zipfile import ZipFile

groups = [
    ("Главная", [("Details", "Сведения о компьютере"), ("Dark", "Общий вид"), ("Compact", "Компактное окно"), ("Wide", "Широкое окно"), ("Light", "Светлая тема")]),
    ("Игровые службы", [("Services", "Состояние служб в режиме просмотра на сервере"), ("Services-Light", "Компактное окно в светлой теме")]),
    ("Оптимизация", [("Optimize", "Управление приоритетом")]),
    ("Процессы и службы", [("Processes", "Расход памяти"), ("Process-1", "Службы Windows"), ("Process-2", "Планировщик"), ("Process-3", "Нагрузка за три секунды")]),
    ("Интернет", [("Network", "Сетевые проверки"), ("Connections", "Соединения по приложениям")]),
    ("Диагностика", [("Scan", "Во время замера"), ("Diagnostics", "Результаты на стенде"), ("Diagnostics-Light", "Светлая тема"), ("Diagnostics-Test", "Учебный пример с искусственными показаниями"), ("Findings", "Все выводы"), ("Hardware", "Оборудование"), ("Events", "События Windows"), ("Threads", "Потоки процессора")]),
    ("Производительность", [("Lab", "Подготовка к сравнению"), ("Lab-Test", "Учебный график с искусственными данными"), ("Samples", "Журнал замеров")]),
    ("Игровые профили", [("Games", "Первый запуск"), ("Profiles", "Пример с тестовыми путями")]),
    ("История изменений", [("History", "Журнал действий")]),
    ("Настройки", [("Settings", "Оформление и профили"), ("Resources", "Ресурсы приложения")]),
    ("О программе", [("About", "Версия и обратная связь")]),
]

def gallery(archive):
    html = ['''<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>GameShift 1.0 RC1 · Снимки экранов</title>
<style>
*{box-sizing:border-box}html{color-scheme:dark;background:#0d0f18;color:#f5f4ff;font:16px/1.5 system-ui,sans-serif}
body{max-width:1160px;margin:0 auto;padding:30px 4vw 14vh}h1{font-size:clamp(26px,5vw,42px);letter-spacing:-.045em;margin:4px 0}
small{font-weight:700;letter-spacing:.12em;color:#65ebcf}p{color:#bcc2df;margin:4px 0 24px}
nav{display:flex;flex-wrap:wrap;gap:7px;margin:0 0 20px}nav a{white-space:nowrap}.up{display:inline-block;margin:0 16px 15px}a{color:#dbd6fb;text-decoration:none;background:#211e38;padding:7px 11px;border-radius:12px;font-size:14px}
a:hover,summary:hover{color:#68f1de}a:focus-visible,summary:focus-visible{outline:2px solid #b9a3ff}
details{background:#171a2a;border:1px solid #31344a;margin:10px 0;border-radius:16px;overflow:hidden}
details:target{border-color:#b8a2ff}summary{padding:15px 18px;cursor:pointer;color:#f8f7ff;font-weight:650}summary::marker{color:#ad98ff}
figure{margin:0 0 15px}figcaption{font-size:15px;padding:2px 18px 12px;color:#c6cae2}img{display:block;width:100%;height:auto}
footer{color:#969dbf;font-size:14px;margin-top:23px}
@media(max-width:630px){body{padding:17px 9px 60px}a{font-size:13px}p{font-size:14px}nav{gap:5px}}
</style><small id="top">SASHA STUDIOS &nbsp; / &nbsp; WINDOWS</small><h1>GameShift 1.0 RC1</h1>
<p>Снимки приложения на тестовом компьютере. Раскройте раздел, чтобы увидеть его экраны. Для увеличения используйте масштаб браузера.</p>''']
    html.append('<nav aria-label="Разделы">' + ''.join(f'<a href="#tab{i}">{escape(name)}</a>' for i, (name, _) in enumerate(groups,1)) + '</nav>')
    for i, (name, screens) in enumerate(groups,1):
        html.append(f'<details id="tab{i}" {"open" if i<=2 else ""}><summary>{escape(name)} · {len(screens)}</summary>')
        for key, caption in screens:
            data = archive.read('GameShift-' + key + '.png')
            if not data.startswith(b'\x89PNG\r\n\x1a\n'):
                raise ValueError(key)
            text = escape(caption)
            html.append(f'<figure><figcaption>{text}</figcaption><img alt="{text}" src="data:image/png;base64,{b64encode(data).decode()}"></figure>')
        html.append('<a class="up" href="#top">К разделам ↑</a></details>')
    html.append('<footer>Снимки сделаны на Windows Server 2022. Показатели относятся к тестовой машине. Учебные примеры подписаны отдельно.</footer></html>')
    return '\n'.join(html)

if __name__ == '__main__':
    with ZipFile(argv[1]) as source:
        with Path(argv[2]).open('x',encoding='utf-8') as out:
            out.write(gallery(source))
