# ЛР 4. File mapping (вариант 18, как в ЛР 2)

Сборка: `mingw32-make`. Запуск: `bin\parent.exe`, затем имена файлов для child1 и child2 и строки.
Строки передаются через общую память (CreateFileMapping), у каждого ребёнка своя ячейка и два события (req, free).

Трасса системных вызовов: `powershell -ExecutionPolicy Bypass -File trace\trace.ps1` → `trace\syscalls.txt`

## Process Monitor (на защите)

`..\lab1\tools\ProcessMonitor\Procmon64.exe` (от администратора).
Filter: `Process Name is parent.exe` и `Process Name is child.exe` → Include,
оставить Show Process and Thread Activity и Show File System Activity.

Что смотреть:
- два `Process Create` у parent.exe — запуск детей, в Detail видны значения дескрипторов в командной строке;
- `CreateFile` у parent.exe (out1.txt, out2.txt) и `WriteFile` у child.exe;
- `Process Exit` у всех трёх процессов с кодами выхода.

Отображение здесь без файла на диске (CreateFileMapping с INVALID_HANDLE_VALUE), поэтому в Procmon его нет.
Создание секции, MapViewOfFile и события показывать через `trace\trace.ps1`
(NtCreateSection, NtMapViewOfSection, NtSetEvent, NtWaitForMultipleObjects).
