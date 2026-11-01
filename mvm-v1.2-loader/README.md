# MVM 1.2

Загрузчик читает байткод из файла `.mvb`. В `examples/` лежат две готовые программы.

## Сборка

Требуются CMake 3.15+ и компилятор C++17. Команды выполняются из каталога с `CMakeLists.txt`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## Запуск

Для сборки Visual Studio замените `build/mvm` в примере на `.\build\Release\mvm.exe`.

```
build/mvm run examples/sum.mvb
build/mvm run examples/square.mvb
```

## Тесты

Нужен Python 3.8 или новее. Используется стандартная библиотека.

| Система | Команда после сборки |
|---|---|
| Windows (PowerShell) | `py -3 tests/run_tests.py` |
| Linux, macOS | `python3 tests/run_tests.py` |

Скрипт находит MVM в `build` или в каталоге конфигурации CMake. Путь можно передать явно, например `py -3 tests/run_tests.py build/Release/mvm.exe`.

[Система команд](docs/ISA.md) · [Формат .mvb](docs/format.md)
