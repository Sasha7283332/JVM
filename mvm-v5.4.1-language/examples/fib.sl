fn fib(n) {
    if (n < 2) {
        return n;
    }
    return fib(n - 1) + fib(n - 2);
}

fn main() {
    var i = 0;
    while (i <= 15) {
        println("fib(" + str(i) + ") = " + str(fib(i)));
        i = i + 1;
    }
}
