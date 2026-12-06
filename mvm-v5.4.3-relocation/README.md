# MVM 5.4.3

Стековая виртуальная машина на C++17 с компилятором, ассемблером и сборщиком мусора. При запуске с `--gc-move` сборщик переносит живые объекты и обновляет ссылки на них.

## Сборка

Требуются CMake 3.15+ и компилятор C++17. Команды выполняются из каталога с `CMakeLists.txt`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Запуск

Для сборки Visual Studio замените `build/mvm` в примере на `.\build\Release\mvm.exe`.

```
build/mvm compile examples/relocate.sl -o build/relocate.mvb
build/mvm run build/relocate.mvb --gc-move --gc-log --stats
```

| Команда | Назначение |
|---|---|
| `mvm compile file.sl -o file.mvb` | Компиляция исходного файла |
| `mvm asm file.masm -o file.mvb` | Сборка байткода |
| `mvm run file.mvb` | Запуск программы |
| `mvm disasm file.mvb` | Листинг инструкций |

| Параметр `run` | Назначение |
|---|---|
| `--trace` | Трассировка инструкций |
| `--stats` | Статистика исполнения |
| `--gc-threshold N` | Порог автоматической сборки в байтах |
| `--gc-log` | Журнал сборок мусора |
| `--no-gc` | Отключение автоматической сборки |
| `--gc-move` | Перемещение живых объектов после очистки |

## Тесты

Нужен Python 3.8 или новее. Используется стандартная библиотека.

| Система | Команда после сборки |
|---|---|
| Windows (PowerShell) | `py -3 tests/run_tests.py` |
| Linux, macOS | `python3 tests/run_tests.py` |

Скрипт находит MVM в `build` или в каталоге конфигурации CMake. Путь можно передать явно, например `py -3 tests/run_tests.py build/Release/mvm.exe`.

CMake собирает `relocate_test` вместе с `mvm`. Если этого файла нет рядом с ВМ, скрипт собирает тест отдельно через `g++` или компилятор из `CXX` с совместимыми параметрами.

[Система команд](docs/ISA.md) · [Формат .mvb](docs/format.md) · [Ассемблер](docs/assembler.md) · [Язык](docs/language.md) · [Сборщик мусора](docs/gc.md)
