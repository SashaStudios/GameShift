"""Synthetic PresentMon-format files, kept outside the program and user data."""
import csv
import io
from pathlib import Path


def add_example(archive):
    root = "Учебный пример/"
    page = (Path(__file__).resolve().parent.parent / "docs" / "GameShift-Example.html").read_text(encoding="utf-8")
    if "Учебные данные" not in page or page.count("<i style=") != 14:
        raise ValueError("Для примера нужен учебный отчёт со всеми семью показателями")
    archive.writestr(root + "GameShift-Example.html", page.encode("utf-8"))
    guide = """Откройте GameShift-Example.html в браузере, чтобы посмотреть готовый отчёт без запуска программы.
Шесть CSV содержат искусственные интервалы кадров. По ним нельзя оценивать производительность компьютера.

1. Откройте «Производительность». Если в разделе уже есть записи, сначала сохраните их и начните новую серию.
2. Нажмите «До • CSV». Выберите сразу три файла в папке «До». Дождитесь окончания импорта.
3. Нажмите «После • CSV». Выберите сразу три файла в папке «После». Проверьте, что обе группы заполнены.
4. Нажмите «Сравнить». Для этого учебного примера условия заданы одинаковыми. Подтвердите сравнение.
5. В учебном примере средний FPS растёт, а 1% Low падает. Это специально заданная разница, чтобы проверить отображение просадок.
6. Откройте «Все замеры» или создайте «Отчёт HTML». Полученный отчёт содержит учебные показатели. Не используйте его для выводов о компьютере.
7. Перед проверкой реальной игры нажмите «Сбросить». Это очистит серии в программе. Файлы останутся на диске.
"""
    archive.writestr(root + "Как проверить.txt", guide.replace("\n", "\r\n").encode("utf-8-sig"))
    for i in range(6):
        group = "После" if i % 2 else "До"
        buf = io.StringIO(newline="")
        writer = csv.writer(buf)
        writer.writerow(["Application", "ProcessID", "SwapChainAddress", "MsBetweenPresents"])
        frame = (9.0 if i % 2 else 11.0) + (i // 2 - 1) * 0.1
        for j in range(int(60000 / frame)):
            value = frame
            if j % 115 == 0:
                value = 26 if i % 2 else 16
            if j % 1700 == 0:
                value = 73 if i % 2 else 59
            writer.writerow(["GameShift-SYNTHETIC", i + 1, 1, f"{value:.1f}"])
        archive.writestr(f"{root}{group}/TEST-{group}-{1+i//2}.csv", buf.getvalue().encode("utf-8"))
