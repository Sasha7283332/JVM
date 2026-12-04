from pathlib import Path


def run_extended(temp, run, check, compile_file):
    root = Path(".")
    mvb = temp / "case.mvb"

    def program(source):
        path = temp / "case.sl"
        path.write_bytes(source.encode("utf-8"))
        compile_file(path)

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
    logged = run("run", mvb, "--trace", "--gc-log", "--no-gc")
    check("cycle, print and collect", logged.stdout == "[<цикл>]\n"
          and "объектов 1 -> 0" in logged.stderr and logged.stderr.count("[gc]") == 2)
    program('fn main(){var x = nil; for(var i=0;i<2000;i=i+1){var a=array(1);a[0]=x;x=a;}gc();println(len(x));}')
    check("deep graph", run("run", mvb).stdout == "1\n")
