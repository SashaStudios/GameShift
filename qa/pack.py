"""Упаковка проверенного артефакта Windows для трёх тестировщиков. Python 3.9+."""
import csv
import hashlib
import io
import json
import sys
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parent
groups = {
    "T1-Интерфейс": "UI-01 UI-02 UI-03 PRE-01 PRE-02 PRE-19 PRE-20 PRE-31",
    "T2-Оборудование": "PRE-06 HW-06 HW-09 PRE-29 PRE-14 PRE-15 PRE-28 PRE-32",
    "T3-Фон-и-сеть": "NET-01 PRE-30 PRE-13 PRE-12 PRE-23 PRE-21 PRE-22 GAME-03",
}
# Для первого прогона на обычном ПК используем только наблюдаемые признаки.
first_pass = {
    "UI-01": ["Первый запуск", "Обычная учётная запись", "Открыть GameShift.exe", "Появилось главное окно без запроса прав администратора"],
    "UI-03": ["Трей", "Открыто окно", "Свернуть, вернуть нажатием на значок, закрыть окно", "Значок исчез, приложение завершилось"],
    "PRE-02": ["Русский путь", "Есть игра в папке с кириллицей", "Добавить её в профили и перезапустить GameShift", "Путь сохранился без искажений"],
    "HW-06": ["Данные платы", "Доступны сведения о системе Windows", "Сверить модель платы и версию BIOS с msinfo32", "Данные совпали или указано, что сведения недоступны"],
    "NET-01": ["Приём и передача", "Подключение к сети", "Открыть «Интернет» и нажать «Измерить трафик»", "Указаны активные адаптеры и обе скорости в Мбит/с"],
}
with (root / "test-cases.csv").open(encoding="utf-8-sig", newline="") as f:
    cases = {row[0]: row for row in csv.reader(f, delimiter=";")}
with zipfile.ZipFile(sys.argv[1]) as artifact:
    if artifact.testzip() is not None:
        raise ValueError("Архив повреждён")
    exe = artifact.read("GameShift.exe")
    expected = artifact.read("SHA256.txt").decode("ascii").strip().lower()
    if hashlib.sha256(exe).hexdigest() != expected or exe[:2] != b"MZ":
        raise ValueError("Контрольная сумма или формат EXE не совпадают")
    if json.loads(artifact.read("smoke.json"))["SizeBytes"] != len(exe):
        raise ValueError("Не совпадает размер файла")
    if artifact.read("PREVIEW.md").decode().replace("\r\n", "\n") != (root.parent / "docs/PREVIEW.md").read_text(encoding="utf-8"):
        raise ValueError("Руководство не соответствует текущей версии")
    with zipfile.ZipFile(sys.argv[2], "x", zipfile.ZIP_DEFLATED) as result:
        for name in ("GameShift.exe", "SHA256.txt", "smoke.json"):
            result.writestr(name, artifact.read(name))
        result.writestr("Инструкция.txt", artifact.read("PREVIEW.md").decode().encode("utf-8-sig"))
        result.writestr("Проверки/С чего начать.txt", (root / "START.txt").read_text(encoding="utf-8").encode("utf-8-sig"))
        for group, ids in groups.items():
            buf = io.StringIO(newline="")
            out = csv.writer(buf, delimiter=";", quoting=csv.QUOTE_ALL)
            out.writerow(["Код","Что проверить","Подготовка","Что сделать","Что должно получиться","Результат","Что получилось","Компьютер и версия Windows"])
            for code in ids.split():
                out.writerow([code, *first_pass.get(code, cases[code][5:9]), "Не начат", "", ""])
            result.writestr("Проверки/" + group + ".csv", buf.getvalue().encode("utf-8-sig"))
