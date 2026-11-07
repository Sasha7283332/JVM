# MVM 2.2

Команда `READ_INT` читает число со стандартного ввода. Переходы `JMP`, `JZ` и `JNZ` используют смещение от конца инструкции.

## Сборка

Требуются CMake 3.15+ и компилятор C++17. Команды выполняются из каталога с `CMakeLists.txt`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Запуск

Для сборки Visual Studio замените `build/mvm` в примере на `.\build\Release\mvm.exe`.

```
build/mvm asm examples/isqrt.masm -o build/root.mvb
echo 99 | build/mvm run build/root.mvb
```

| Команда | Назначение |
|---|---|
| `mvm asm file.masm -o file.mvb` | Сборка байткода |
| `mvm run file.mvb` | Запуск программы |

## Тесты

Нужен Python 3.8 или новее. Используется стандартная библиотека.

| Система | Команда после сборки |
|---|---|
| Windows (PowerShell) | `py -3 tests/run_tests.py` |
| Linux, macOS | `python3 tests/run_tests.py` |

Скрипт находит MVM в `build` или в каталоге конфигурации CMake. Путь можно передать явно, например `py -3 tests/run_tests.py build/Release/mvm.exe`.

[Система команд](docs/ISA.md) · [Формат .mvb](docs/format.md) · [Ассемблер](docs/assembler.md)
