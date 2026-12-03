fn main() {
    var keep = array(2);
    keep[0] = "живой";

    var alive = weak(keep);
    var temp = array(50);
    var dead = weak(temp);

    println(str(deref(alive) != nil) + " " + str(deref(dead) != nil));

    temp = nil;
    gc();

    println(str(deref(alive) != nil) + " " + str(deref(dead) != nil));
    println(deref(alive)[0]);

    // Строка из пула остаётся корнем.
    var s = weak("константа");
    gc();
    println(deref(s));
}
