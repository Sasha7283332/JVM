fn fact(n) {
    if (n <= 1) { return 1; }
    return n * fact(n - 1);
}
fn max3(a, b, c) {
    var m = a;
    if (b > m) { m = b; }
    if (c > m) { m = c; }
    return m;
}
fn nothing() {}
fn main() {
    println(fact(10));
    println(max3(3, 9, 5));
    println(nothing());
}
