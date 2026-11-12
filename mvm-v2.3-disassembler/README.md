# MVM 2.3

Дизассемблер выводит смещения, имена инструкций и операнды из файла `.mvb`.

## Сборка

Требуются CMake 3.15+ и компилятор C++17. Команды выполняются из каталога с `CMakeLists.txt`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Запуск

Для сборки Visual Studio замените `build/mvm` в примере на `.\build\Release\mvm.exe`.

```
build/mvm asm examples/countdown.masm -o build/c.mvb
build/mvm disasm build/c.mvb
build/mvm run build/c.mvb
```

| Команда | Назначение |
|---|---|
| `mvm asm file.masm -o file.mvb` | Сборка байткода |
| `mvm run file.mvb` | Запуск программы |
| `mvm disasm file.mvb` | Листинг инструкций |

## Тесты

Нужен Python 3.8 или новее. Используется стандартная библиотека.

| Система | Команда после сборки |
|---|---|
| Windows (PowerShell) | `py -3 tests/run_tests.py` |
| Linux, macOS | `python3 tests/run_tests.py` |

Скрипт находит MVM в `build` или в каталоге конфигурации CMake. Путь можно передать явно, например `py -3 tests/run_tests.py build/Release/mvm.exe`.

[Система команд](docs/ISA.md) · [Формат .mvb](docs/format.md) · [Ассемблер](docs/assembler.md)
