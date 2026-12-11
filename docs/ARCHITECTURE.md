# Архитектура и жизненный цикл
Стек: C++20, MSVC/CMake, Win32, Direct2D/DirectWrite; COM/WMI по запросу, ETW при доступности, SCM, Task Scheduler API, Windows QoS/firewall, DXGI. Проверить доступность API на целевых ОС. Без Electron, постоянного WMI polling и драйвера ядра.
| Модуль | Ответственность |
|---|---|
| UI / Tray | Отображение, согласие, профили; без admin по умолчанию |
| GameDetector | События процесса, PID + время создания + путь |
| SessionCoordinator | Машина состояний, владение ресурсами несколькими играми |
| Planner / Policy | Dry-run, allowlist, зависимости и исключения |
| PrivilegedBroker | Узкий типизированный API, UAC, проверка владельца и ACL IPC; запрет arbitrary shell |
| Process / Service / Task adapters | Чтение, проверка, обратимые операции |
| Network adapters | ETW, QoS, собственные правила firewall с уникальными ID |
| Hardware Advisor / System Doctor | Read-only провайдеры, уверенность, база правил |
| Recovery | Durable journal, независимый минимальный восстановитель |
| Performance Lab | Временное измерение и локальный анализ |
| Feedback | Редакция и экспорт, без фоновых отправок |

```mermaid
flowchart TD
 A[Запуск] --> B{Незавершённый журнал?}
 B -->|Да| C[Проверить и восстановить]
 C --> D{Откат подтверждён?}
 D -->|Нет| E[Запрет оптимизации]
 D -->|Да| F[Обычный режим]
 B -->|Нет| F
 F --> G[Диагностика только чтение]
 F --> H[Обнаружение игры]
 H --> I[План и согласие]
 I --> J[Проверки SafeCore]
 J --> K[Записать журнал]
 K --> L[Применить и проверить]
 L -->|Успех| M[Игровая сессия]
 L -->|Ошибка| N[Откат]
 M -->|Выход или отмена| N
 N --> D
```
Состояния Idle → Planning → Applying → Active → Restoring → Idle; RecoveryRequired блокирует Applying. Один писатель, атомарные durable записи, проверка факта после каждого шага. Событийный фон, высокочастотный сбор только по запросу.
Хранение: %LOCALAPPDATA%/Sasha Studios/GameShift для профилей, настроек, отчётов и базы; журнал broker в защищённом ProgramData с ACL, версией, checksums и ограничением размера. Ротация удаляет только собственные логи по настройке.
Будущие каталоги (не создаём сейчас): src/ui, src/core, src/network, src/hardware, src/recovery, src/diagnostics, src/performance, src/feedback, tests/unit, tests/integration, tests/fixtures, assets. Адаптеры должны иметь имитации для fault injection без изменения ОС.