var kept = nil;
fn churn(n) {
    var i = 0;
    while (i < n) {
        var tmp = array(4);
        tmp[0] = "мусор " + str(i);
        i = i + 1;
    }
    return i;
}
fn main() {
    kept = array(2);
    kept[0] = "жив";
    kept[1] = array(3);
    println(churn(3000));
    gc();
    println(kept[0]);
    println(len(kept[1]));
}
