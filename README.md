# ЛР 4. File mapping (вариант 18, как в ЛР 2)

Сборка: `mingw32-make`. Запуск: `bin\parent.exe`, затем имена файлов для child1 и child2 и строки.
Строки передаются через общую память (CreateFileMapping), у каждого ребёнка своя ячейка и два события (req, free).

Трасса системных вызовов: `powershell -ExecutionPolicy Bypass -File trace\trace.ps1`, результат в `trace\syscalls.txt`
