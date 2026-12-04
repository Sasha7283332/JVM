// Только третий элемент образует цикл.
fn main() {
    var a = array(3);
    a[0] = array(1);
    a[0][0] = 42;
    a[1] = a[0];
    a[2] = a;
    println(a);
    a = nil;
    gc();
}
