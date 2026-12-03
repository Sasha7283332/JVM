var kept = nil;

fn garbage(n) {
    var i = 0;
    while (i < n) {
        var tmp = array(8);
        tmp[0] = "строка номер " + str(i);
        var text = "мусор " + str(i) + " " + str(i * 2);
        i = i + 1;
    }
    return n;
}

fn main() {
    kept = array(3);
    kept[0] = "это переживёт сборку";
    kept[1] = array(2);
    kept[2] = 42;

    println("создаём мусор");
    garbage(2000);

    println("принудительная сборка");
    gc();

    println("живой объект: " + str(kept[0]));
    println("вложенный массив жив: " + str(len(kept[1])));
}
