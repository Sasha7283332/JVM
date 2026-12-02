fn main() {
    var x = 1;
    {
        var x = 2;
        println(x);
    }
    println(x);
    var i = 0;
    while (i < 3) {
        var t = i * 10;
        println(t);
        i = i + 1;
    }
}
