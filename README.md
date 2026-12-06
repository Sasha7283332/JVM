# MVM

Стековая виртуальная машина на C++17. [Сборка и запуск MVM 5.4.3](mvm-v5.4.3-relocation/README.md).

Каждая версия собирается из своего каталога. Формат байткода менялся, поэтому для сборки и запуска программы используйте одну версию ВМ.

## Сборка и тесты

Для сборки нужны компилятор C++17 и CMake 3.15+. Для тестов нужен Python 3.8+. Команды ниже запускаются из корня репозитория.

```
cd mvm-v5.4.3-relocation
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

В PowerShell запустите `python tests/run_tests.py`. В Linux и macOS используйте `python3 tests/run_tests.py`.

## Пример запуска в PowerShell

После сборки Visual Studio выполните из каталога версии

```powershell
.\build\Release\mvm.exe compile examples/relocate.sl -o build/relocate.mvb
.\build\Release\mvm.exe run build/relocate.mvb --gc-move --gc-log --stats
```

## Версии

| Версия | Изменения |
|---|---|
| [1.1](mvm-v1.1-stack/) | Стек и арифметика |
| [1.2](mvm-v1.2-loader/) | Загрузка байткода |
| [1.3](mvm-v1.3-assembler/) | Ассемблер |
| [2.1](mvm-v2.1-variables/) | Переменные и константы |
| [2.2](mvm-v2.2-control/) | Ввод и переходы |
| [2.3](mvm-v2.3-disassembler/) | Дизассемблер |
| [3.1](mvm-v3.1-functions/) | Функции и рекурсия |
| [3.2](mvm-v3.2-verifier/) | Верификатор |
| [4.1](mvm-v4.1-heap/) | Строки и массивы |
| [4.2](mvm-v4.2-gc/) | Сборка мусора |
| [4.3](mvm-v4.3-trace/) | Трассировка и статистика |
| [5.1](mvm-v5.1-lexer/) | Лексер |
| [5.2](mvm-v5.2-parser/) | Синтаксический анализ |
| [5.3](mvm-v5.3-compiler/) | Компилятор |
| [5.4.1](mvm-v5.4.1-language/) | Цикл for, UTF-8 и слабые ссылки |
| [5.4.2](mvm-v5.4.2-checks/) | Проверки загрузчика и интерпретатора |
| [5.4.3](mvm-v5.4.3-relocation/) | Перемещение объектов |
