fn main() {
    for (var i = 0; i < 5; i = i + 1) { print(str(i) + " "); }
    println("");

    var sum = 0;
    for (var i = 1; i <= 10; i = i + 1) {
        if (i % 2 == 0) { continue; }
        if (i > 7) { break; }
        sum = sum + i;
    }
    println(str(sum));

    var a = array(4);
    for (var i = 0; i < len(a); i = i + 1) { a[i] = (i + 1) * (i + 1); }
    println(str(a));

    for (var i = 0; i < 2; i = i + 1) { }
    for (var i = 0; i < 2; i = i + 1) { }

    var n = 0;
    for (;;) {
        n = n + 1;
        if (n == 4) { break; }
    }
    println(str(n));

    var длина = len("строка");
    println(str(длина) + " " + str(len("abc")));
}
