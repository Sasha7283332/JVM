import re
from pathlib import Path


def run_extended(temp, run, check, compile_file):
    root = Path(".")
    mvb = temp / "case.mvb"

    def program(source):
        path = temp / "case.sl"
        path.write_bytes(source.encode("utf-8"))
        compile_file(path)

    moving = ["--gc-move", "--gc-threshold", "1"]
    for path in sorted((root / "tests/cases").glob("*.sl")):
        compile_file(path)
        result = run("run", mvb, *moving)
        check("moving " + path.stem, result.stdout.rstrip("\n") ==
              path.with_suffix(".out").read_text(encoding="utf-8").rstrip("\n"))

    for name in ("fib", "sort", "gc_demo", "guess", "weak_cache", "relocate"):
        compile_file(root / "examples" / (name + ".sl"))
        stdin = "10\n99\n37\n" if name == "guess" else ""
        normal = run("run", mvb, stdin=stdin)
        moved = run("run", mvb, *moving, "--stats", stdin=stdin)
        text = moved.stdout
        valid = normal.stdout == text and "объектов перемещено" in moved.stderr
        if name == "fib":
            valid &= text.splitlines()[-1] == "fib(15) = 610"
        elif name == "sort":
            rows = text.splitlines()
            valid &= sorted(map(int, rows[1].split())) == list(map(int, rows[3].split()))
        elif name == "gc_demo":
            valid &= "это переживёт сборку" in text and text.rstrip().endswith("2")
        elif name == "guess":
            valid &= "угадано за 3" in text
        elif name == "weak_cache":
            valid &= text.count("998001") == 2 and "кэш пуст" in text
        else:
            valid &= text.splitlines() == ["данные 42"] + ["true"] * 4 + [
                "[[данные 42], [данные 42], <цикл>]", "true"]
            valid &= bool(re.search(r"объектов перемещено:\s+[1-9]", moved.stderr))
        check("example " + name, valid)

    compile_file(root / "examples/countdown.masm")
    trace = run("run", mvb, "--trace", *moving)
    check("trace", "сумма от 1 до 5 = 15" in trace.stdout and "стек:" in trace.stderr
          and "CALL" in trace.stderr and "RET" in trace.stderr)
    program('fn main(){println(read_str()); println(true || 1/0); println(false && 1/0);}')
    check("read_str and short circuit",
          run("run", mvb, *moving, stdin="а б\n").stdout == "а б\ntrue\nfalse\n")

    for name, s in [
        ("ADD", "9223372036854775807 + 1"),
        ("SUB", "(-9223372036854775807 - 1) - 1"),
        ("DIV", "(-9223372036854775807 - 1) / -1"),
        ("MUL", "(-9223372036854775807 - 1) * -1"),
        ("NEG", "-(-9223372036854775807 - 1)")]:
        program("fn main(){println(" + s + ");}")
        check(name, not run("run", mvb, error=name + ": переполнение int64").stdout)
    program("fn main(){println((-9223372036854775807 - 1) % -1);}")
    check("MOD", run("run", mvb).stdout == "0\n")
    for name, s, msg in [
        ("duplicate", ".global x x\n.func main\nhalt\n.end", "объявлена дважды"),
        ("jump range", ".func main\njmp 4294967296\nhalt\n.end", "32 бита"),
        ("loop depth", ".func main\ntop: push_int 1\njmp top\n.end", "глубиной стека"),
        ("nested call", ".func main\npush_int 42\ncall f\nhalt\n.end\n.func f\ncall g\nret\n.end\n.func g(x)\nload x\nret\n.end", "инструкции CALL не хватает")]:
        f = temp / "bad.masm"
        f.write_text(s, encoding="utf-8")
        check(name, not run("asm", f, "-o", mvb, error=msg).stdout)

    program('fn main(){println(42);}')
    raw = mvb.read_bytes()
    for name, bad, msg in [
        ("flags", raw[:6]+b"\x01"+raw[7:], "флаги"),
        ("trailing", raw+b"junk", "лишние данные"),
        ("count", raw[:12]+b"\xff"*4+raw[16:], "обрывается")]:
        mvb.write_bytes(bad)
        check(name, not run("run", mvb, error=msg).stdout)

    program('fn main(){var x = array(1); x[0] = x; gc(); println(x); x=nil; gc();}')
    logged = run("run", mvb, "--trace", "--gc-log", "--no-gc", "--gc-move")
    check("cycle, print and collect", logged.stdout == "[<цикл>]\n"
          and "объектов 1 -> 0" in logged.stderr and logged.stderr.count("[gc]") == 2)
    program('fn main(){var x = nil; for(var i=0;i<2000;i=i+1){var a=array(1);a[0]=x;x=a;}gc();println(len(x));}')
    check("deep graph", run("run", mvb, "--gc-move").stdout == "1\n")
