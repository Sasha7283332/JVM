import argparse
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def find_vm():
    name = "mvm.exe" if os.name == "nt" else "mvm"
    for folder in ("build/Release", "build", "build/Debug", "build/RelWithDebInfo"):
        path = ROOT / folder / name
        if path.is_file():
            return path
    raise FileNotFoundError("Соберите MVM или укажите путь к исполняемому файлу.")


def run(*args, stdin="", error=None):
    result = subprocess.run(
        [exe, *args], input=stdin, encoding="utf-8", capture_output=True, timeout=30
    )
    if error is None:
        if result.returncode:
            raise RuntimeError(f"{args}: код {result.returncode}\n{result.stderr[-1200:]}")
    elif result.returncode != 1 or error not in result.stderr:
        raise RuntimeError(
            f"{args}: ожидалась ошибка {error!r}, получен код {result.returncode}\n"
            f"{result.stderr[-1200:]}"
        )
    return result


def check(name, condition, details=""):
    global passed
    if not condition:
        raise RuntimeError(f"{name}: проверка не пройдена. {details}")
    passed += 1
    print("OK", name)


def equal(name, actual, expected):
    check(name, actual == expected, f"Ожидалось {expected!r}, получено {actual!r}")


def suite():
    equal("две операции ADD", run().stdout.rstrip("\n"), "17")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Тесты MVM")
    parser.add_argument("mvm", nargs="?", type=Path, help="Путь к программе MVM")
    args = parser.parse_args()
    passed = 0
    try:
        exe = args.mvm.resolve() if args.mvm else find_vm()
        if not exe.is_file():
            raise FileNotFoundError(f"Файл не найден: {exe}")
        os.chdir(ROOT)
        suite()
    except (OSError, RuntimeError, subprocess.SubprocessError, UnicodeError) as exc:
        sys.exit(f"Сбой после {passed} проверок: {exc}")
    print(f"Пройдено: {passed}")
