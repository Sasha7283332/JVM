fn main() {
    var a = array(5);
    var i = 0;
    while (i < len(a)) {
        a[i] = i * i;
        i = i + 1;
    }
    println(a);
    println(a[4]);
    println(len(a));

    var m = array(2);
    m[0] = array(2);
    m[1] = array(2);
    m[0][0] = 1;
    m[1][1] = 2;
    println(m);
}
