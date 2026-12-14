"""Упаковка проверенного артефакта Windows для трёх тестировщиков. Python 3.9+."""
import csv
import hashlib
import io
import json
import sys
import zipfile
from pathlib import Path

from check_example import verify
from example import add_example

root = Path(__file__).resolve().parent
groups = {
    "T1-Интерфейс": "UI-01 UI-02 UI-03 PRE-01 PRE-02 PRE-19 PRE-20 PRE-31 PRE-33 UI-05 UI-08 LAB-01 DOC-01 DOC-04 UI-11 SVC-01",
    "T2-Оборудование": "PRE-06 HW-06 HW-09 PRE-29 PRE-14 PRE-15 PRE-28 PRE-32 PRE-34 UI-06 UI-09 LAB-02 DOC-02 DOC-05 UI-12 SVC-02",
    "T3-Фон-и-сеть": "NET-01 PRE-30 PRE-13 PRE-12 PRE-23 PRE-21 PRE-22 GAME-03 PRE-35 UI-07 UI-10 LAB-03 DOC-03 DOC-06 UI-13 SVC-03",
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
ids_all = [code for group in groups.values() for code in group.split()]
if len(set(ids_all)) != 48 or any(len(group.split()) != 16 for group in groups.values()) or not set(ids_all).issubset(cases):
    raise ValueError("Нужно по шестнадцать разных проверок для каждого участника")
portable = len(sys.argv) == 4 and sys.argv[3] == "--app"
if len(sys.argv) != 3 and not portable:
    raise SystemExit("Укажите входной и выходной архивы. Для обычной версии добавьте --app")
with zipfile.ZipFile(sys.argv[1]) as artifact:
    if len(artifact.namelist()) != len(set(artifact.namelist())):
        raise ValueError("Имена файлов в исходном архиве повторяются")
    if artifact.testzip() is not None:
        raise ValueError("Архив повреждён")
    exe = artifact.read("GameShift.exe")
    expected = artifact.read("SHA256.txt").decode("ascii").strip().lower()
    if hashlib.sha256(exe).hexdigest() != expected or exe[:2] != b"MZ":
        raise ValueError("Контрольная сумма или формат EXE не совпадают")
    metrics = json.loads(artifact.read("smoke.json"))
    stress = metrics.get("Stress") or {}
    if (metrics.get("PagesChecked") != 10 or stress.get("PageVisits", 0) < 220
            or stress.get("SuccessfulStarts") != 5 or not stress.get("ConnectionsChecked")
            or not stress.get("Restored") or not stress.get("DuplicateRejected")
            or not stress.get("ProfilesChecked") or not stress.get("LabChecked")
            or not stress.get("ServicesChecked") or not stress.get("CardsChecked") or not stress.get("DiagnosticsChecked") or stress.get("ThemeChanges", 0) < 26
            or stress.get("IdleSeconds", 0) < 300 or stress.get("PrivateSamples", 0) < 1):
        raise ValueError("Не завершены проверки стабильности")
    if metrics["SizeBytes"] != len(exe):
        raise ValueError("Не совпадает размер файла")
    if artifact.read("PREVIEW.md").decode().replace("\r\n", "\n") != (root.parent / "docs/PREVIEW.md").read_text(encoding="utf-8"):
        raise ValueError("Руководство не соответствует текущей версии")
    icon = (root.parent / "src/ui/GameShift.ico").read_bytes()
    if icon[:6] != b"\x00\x00\x01\x00\x0a\x00":
        raise ValueError("Нет полного набора значков")
    for i in range(10):
        pos = 6 + i * 16
        size = int.from_bytes(icon[pos+8:pos+12], "little")
        offset = int.from_bytes(icon[pos+12:pos+16], "little")
        png = icon[offset:offset+size]
        if len(png) != size or not png.startswith(b"\x89PNG") or png not in exe:
            raise ValueError("Значок в EXE не соответствует сборке")
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as result:
        guide = (root / "OPEN.txt").read_text(encoding="utf-8").replace("\n", "\r\n")
        if portable:
            intro = guide.split("Как увидеть пример", 1)[0].strip()
            guide = intro + "\r\n\r\n" + (
                "Инструкция.txt содержит подробное руководство и порядок удаления приложения.\r\n"
                "SHA256.txt содержит контрольную сумму GameShift.exe. Сборка тестовая, без цифровой подписи."
            )
        result.writestr("Начать здесь.txt", guide.encode("utf-8-sig"))
        result.writestr("GameShift.exe", exe)
        result.writestr("SHA256.txt", artifact.read("SHA256.txt"))
        result.writestr("Инструкция.txt", artifact.read("PREVIEW.md").decode().encode("utf-8-sig"))
        if not portable:
            add_example(result)
            result.writestr("smoke.json", artifact.read("smoke.json"))
            result.writestr("Оформление/GameShift.ico", icon)
            result.writestr("Оформление/GameShift.svg", (root.parent / "src/ui/GameShift.svg").read_bytes())
            result.writestr("Проверки/С чего начать.txt", (root / "START.txt").read_text(encoding="utf-8").encode("utf-8-sig"))
            mode = "скрыто в трее" if stress["Hidden"] else "свёрнуто на панель задач"
            notes = [
                "GameShift 1.0 RC1 / Windows Server 2022 x64",
                "Проверка на машине сборки. Показатели вашего компьютера могут отличаться.",
                "",
                f"Запуск до готовности окна — {metrics['StartupMs']} мс",
                f"Запусков без тестовых игр — {stress['SuccessfulStarts']}",
                f"Переходов по вкладкам — {stress['PageVisits']}",
                f"Смен темы — {stress['ThemeChanges']}",
                f"Графических объектов после прогрева и в конце — {stress['GdiBefore']} и {stress['GdiAfter']}",
                f"Дескрипторов после прогрева и в конце — {stress['HandlesBefore']} и {stress['HandlesAfter']}",
                "Проверены выбор без отметок и обновление панели служб. Сервер работает в режиме просмотра.",
                "Проверены карточки, переход к исходному тексту и возврат к карточкам.",
                "Проверены сводка диагностики, переход между вкладками во время замера и просмотр отчёта.",
                "После отмены повторной проверки и просмотра оборудования сводка сохранилась.",
                "Проверены поиск по имени и папке, кириллица и два профиля с одинаковым EXE.",
                "Проверен переход между графиком и списком замеров без загруженных данных.",
                "Второй экземпляр не запустился. Проверка списка TCP и UDP пройдена.",
                "",
                f"Состояние окна — {mode}. Возврат в приложение прошёл успешно.",
                f"Замер простоя после прогрева — {stress['IdleSeconds']:.1f} с",
                f"Средняя загрузка CPU по счётчику Windows — {stress['IdleCpuPercent']:.4f} %",
                f"Частный рабочий набор — в среднем {stress['IdlePrivateMeanMiB']:.2f} МиБ, максимум по выборке {stress['IdlePrivatePeakMiB']:.2f} МиБ",
                f"Общий рабочий набор в среднем — {stress['IdleWorkingSetMiB']:.2f} МиБ",
                "",
                "Этот тест не измерял FPS в играх или нагрузку под реальным игровым профилем.",
                f"SHA-256 файла GameShift.exe — {expected}",
            ]
            result.writestr("Результаты проверки.txt", "\r\n".join(notes).encode("utf-8-sig"))
            for group, ids in groups.items():
                buf = io.StringIO(newline="")
                out = csv.writer(buf, delimiter=";", quoting=csv.QUOTE_ALL)
                out.writerow(["Код","Что проверить","Подготовка","Что сделать","Что должно получиться","Результат","Что получилось","Компьютер и версия Windows"])
                for code in ids.split():
                    out.writerow([code, *first_pass.get(code, cases[code][5:9]), "Не начат", "", ""])
                result.writestr("Проверки/" + group + ".csv", buf.getvalue().encode("utf-8-sig"))
    with zipfile.ZipFile(output) as check:
        if check.testzip() is not None:
            raise ValueError("Не удалось проверить собранный архив")
        if not portable:
            verify(check)
    with Path(sys.argv[2]).open("xb") as destination:
        destination.write(output.getbuffer())
