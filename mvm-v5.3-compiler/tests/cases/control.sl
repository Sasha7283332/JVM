fn main() {
    var i = 0;
    var sum = 0;
    while (i < 10) {
        i = i + 1;
        if (i % 2 == 0) {
            continue;
        }
        if (i > 7) {
            break;
        }
        sum = sum + i;
    }
    println(sum);

    var n = 3;
    if (n < 0) {
        println("меньше");
    } else if (n == 0) {
        println("ноль");
    } else {
        println("больше");
    }
}
