# MVM 5.4.1

Компилятор поддерживает цикл `for`, идентификаторы UTF-8 и слабые ссылки. Верификатор сравнивает глубину стека при слиянии ветвей.

Известные ошибки в этой версии — сбой при печати циклического массива и при делении `INT64_MIN` на `-1`.

## Сборка

Требуются CMake 3.15+ и компилятор C++17. Команды выполняются из каталога с `CMakeLists.txt`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Запуск

Для сборки Visual Studio замените `build/mvm` в примере на `.\build\Release\mvm.exe`.

```
build/mvm compile examples/weak_cache.sl -o build/cache.mvb
build/mvm run build/cache.mvb --gc-log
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

## Тесты

Нужен Python 3.8 или новее. Используется стандартная библиотека.

| Система | Команда после сборки |
|---|---|
| Windows (PowerShell) | `py -3 tests/run_tests.py` |
| Linux, macOS | `python3 tests/run_tests.py` |

Скрипт находит MVM в `build` или в каталоге конфигурации CMake. Путь можно передать явно, например `py -3 tests/run_tests.py build/Release/mvm.exe`.

[Система команд](docs/ISA.md) · [Формат .mvb](docs/format.md) · [Ассемблер](docs/assembler.md) · [Язык](docs/language.md) · [Сборщик мусора](docs/gc.md)
