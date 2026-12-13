"""Сверка учебного отчёта с исходными интервалами из готового комплекта. Python 3.9+."""
import csv
import io
import math
import statistics
import sys
import zipfile
from html.parser import HTMLParser


class Tables(HTMLParser):
    """Читает числовые ячейки отчёта. HTML допускает пропуск закрывающего тега td."""

    def __init__(self):
        super().__init__()
        self.tables = []
        self.in_body = False
        self.cell = False
        self.bars = 0

    def handle_starttag(self, tag, attrs):
        if tag in {"iframe", "img", "script", "link", "object"} or any(k in ("src", "href") for k, _ in attrs):
            raise ValueError("В отчёте найдены ссылки или дополнительные ресурсы")
        if tag == "tbody":
            self.in_body = True
            self.tables.append([])
        if not self.in_body:
            return
        if tag == "tr":
            self.tables[-1].append([])
        if tag == "td":
            self.tables[-1][-1].append("")
            self.cell = True
        if tag == "small":
            self.cell = False
        if tag == "i":
            self.bars += 1

    def handle_endtag(self, tag):
        if tag in ("td", "tr"):
            self.cell = False
        if tag == "tbody":
            self.in_body = False

    def handle_data(self, data):
        if self.cell:
            self.tables[-1][-1][-1] += data


def measure(raw):
    rows = csv.DictReader(io.StringIO(raw.decode("utf-8-sig")))
    times = sorted(float(row["MsBetweenPresents"]) for row in rows)
    if len(times) < 1000 or not all(math.isfinite(x) and x > 0 for x in times):
        raise ValueError("Неверные интервалы кадров в примере")
    seconds = math.fsum(times) / 1000
    median = statistics.median(times)
    stalls = sum(x > max(50, 3 * median) for x in times)

    def low(scale):
        return 1000 / statistics.mean(times[-math.ceil(len(times) / scale):])

    def percentile(q):
        return times[math.ceil(len(times) * q / 100) - 1]

    values = (len(times) / seconds, low(100), low(1000), median,
              percentile(95), percentile(99), stalls * 60 / seconds)
    return values, (seconds, *values[:3], values[5], stalls)


def verify_number(shown, value):
    if not math.isclose(float(shown.replace(",", ".")), value, rel_tol=0, abs_tol=0.000501):
        raise ValueError(f"В отчёте {shown}, по данным CSV ожидается {value:.3f}")


def verify(archive):
    folder = "Учебный пример/"
    report = archive.read(folder + "GameShift-Example.html").decode("utf-8")
    if "Учебные данные" not in report or any(x in report for x in ("SYNTHETIC", "TEST-", "file:")):
        raise ValueError("Проверьте пометку данных и отсутствие путей и имён в отчёте")
    view = Tables()
    view.feed(report)
    view.close()
    if [len(t) for t in view.tables] != [7, 6] or view.bars != 14:
        raise ValueError("Отчёт должен содержать 7 показателей и 6 записей")
    summary, runs = view.tables
    groups = []
    for group in ("До", "После"):
        values = []
        for index in range(1, 4):
            raw = archive.read(f"{folder}{group}/TEST-{group}-{index}.csv")
            metrics, record = measure(raw)
            row = runs[len(groups) * 3 + index - 1]
            if len(row) != 7 or row[0] != f"{group} · {index}":
                raise ValueError("Проверьте нумерацию записей")
            for shown, expected in zip(row[1:], record):
                verify_number(shown, expected)
            values.append(metrics)
        groups.append(list(zip(*values)))
    for i, row in enumerate(summary):
        if len(row) != 5:
            raise ValueError("Нарушена структура сводной таблицы")
        before, after = (g[i] for g in groups)
        left, right = statistics.median(before), statistics.median(after)
        verify_number(row[1], left)
        verify_number(row[2], right)
        verify_number(row[3].removesuffix(" %"), 100 * (right / left - 1))
        if max(before) < min(after) or max(after) < min(before):
            expected = "Лучше" if (right > left) == (i < 3) else "Хуже"
        else:
            expected = "Ровно" if len(set(before + after)) == 1 else "Разброс"
        if row[4] != expected:
            raise ValueError(f"Неверная оценка показателя «{row[0]}»")
    if summary[0][-1] != "Лучше" or summary[1][-1] != "Хуже" or "Проверьте просадки" not in report:
        raise ValueError("Нет предупреждения об ухудшении 1% Low")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Укажите архив комплекта для тестировщиков")
    with zipfile.ZipFile(sys.argv[1]) as package:
        verify(package)
    print("Учебный пример проверен. Шесть записей и семь показателей совпадают с отчётом.")
