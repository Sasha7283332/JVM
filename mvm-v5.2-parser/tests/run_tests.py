import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXAMPLES = Path("examples")
CASES = Path("tests/cases")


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


def compile_file(path):
    command = "asm" if path.suffix == ".masm" else "compile"
    run(command, path, "-o", mvb)


def output(path, stdin=""):
    compile_file(path)
    result = run("run", mvb, stdin=stdin)
    return (result.stdout + result.stderr).rstrip("\n")


def check_cases(pattern):
    sources = sorted(CASES.glob(pattern))
    expected = {p.stem for p in CASES.glob("*.out")}
    if not sources or {p.stem for p in sources} != expected:
        raise RuntimeError("Проверьте пары программ и файлов .out в tests/cases")
    for path in sources:
        text = path.with_suffix(".out").read_text(encoding="utf-8")
        equal(path.stem, output(path), text.rstrip("\n"))


def check_errors():
    from errors import ERRORS

    for name, command, filename, source, message in ERRORS:
        path = temp / filename
        path.write_bytes(source.encode("utf-8"))
        if command == "run":
            compile_file(path)
            result = run("run", mvb, error=message)
        elif command in ("tokens", "ast"):
            result = run(command, path, error=message)
        else:
            result = run(command, path, "-o", mvb, error=message)
        check(name, not result.stdout, result.stdout)


def suite():
    check_cases("*.masm")

    equal("fib.masm", output(EXAMPLES / "fib.masm").splitlines()[-1], "fib(14) = 377")

    equal("countdown.masm", output(EXAMPLES / "countdown.masm"),
          'осталось 5\nосталось 4\nосталось 3\nосталось 2\nосталось 1\nсумма от 1 до 5 = 15')

    compile_file(EXAMPLES / "gc_demo.masm")
    gc = run("run", mvb, "--gc-log", "--gc-threshold", "4096")
    check("живой объект уцелел", "это переживёт сборку" in gc.stdout)
    check("сборки запускались", "[gc]" in gc.stderr)
    manual = run("run", mvb, "--no-gc", "--gc-log")
    equal("с --no-gc только явная сборка", manual.stderr.count("[gc]"), 1)

    compile_file(CASES / "functions.masm")
    listing = run("disasm", mvb).stdout.splitlines()
    equal("функций в дизассемблере", sum("функция" in line for line in listing), 4)

    trace = run("run", mvb, "--trace").stderr.splitlines()
    check("трассировка печатает инструкции", sum("стек:" in line for line in trace) > 10)

    check_errors()

    source = temp / "div0.masm"
    source.write_bytes('.func main()\n  push_int 1\n  push_int 0\n  div\n  println\n  halt\n.end\n'.encode("utf-8"))
    compile_file(source)

    mvb.write_bytes(mvb.read_bytes()[:30])
    equal("обрезанный файл", run("run", mvb, error="обрывается").stdout, "")
    mvb.write_bytes(b"XXXXnot a program")
    equal("чужой файл", run("run", mvb, error="неверная сигнатура").stdout, "")

    tokens = run("tokens", EXAMPLES / "math.sl").stdout.splitlines()
    equal("первое ключевое слово", tokens[0], "1 Keyword fn")
    equal("числа", [line for line in tokens if " Int " in line], ["2 Int 2", "2 Int 3", "2 Int 4"])

    tree = run("ast", EXAMPLES / "math.sl").stdout.rstrip("\n")
    equal("приоритет операций", tree, 'Function main\n  Block\n    Expr\n      Call println\n        Binary +\n          Int 2\n          Binary *\n            Int 3\n            Int 4')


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
        with tempfile.TemporaryDirectory(dir=ROOT) as folder:
            temp = Path(folder).relative_to(ROOT)
            mvb = temp / "case.mvb"
            suite()
    except (OSError, RuntimeError, subprocess.SubprocessError, UnicodeError) as exc:
        sys.exit(f"Сбой после {passed} проверок: {exc}")
    print(f"Пройдено: {passed}")
