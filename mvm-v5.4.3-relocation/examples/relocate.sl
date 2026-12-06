var shared = array(3);

fn force() {
    gc();
    return 0;
}

fn show() {
    var alias = shared;
    var cached = weak(alias);
    shared[0] = array(1);
    shared[0][0] = "данные " + str(42);
    shared[1] = shared[0];
    shared[2] = shared;
    // При вызове force ссылка на shared остаётся на стеке.
    println(shared[force()][0]);
    println(shared == alias);
    println(shared[0] == shared[1]);
    println(shared[2] == shared);
    println(deref(cached) == shared);
    println(shared);
    return cached;
}

fn main() {
    var cached = show();
    shared = nil;
    gc();
    println(deref(cached) == nil);
}
