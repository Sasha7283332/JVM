fn fill(a, seed) {
    var i = 0;
    var x = seed;
    while (i < len(a)) {
        x = (x * 1103515245 + 12345) % 1000;
        if (x < 0) {
            x = -x;
        }
        a[i] = x;
        i = i + 1;
    }
    return a;
}

fn sort(a) {
    var i = 0;
    while (i < len(a)) {
        var j = 0;
        while (j < len(a) - i - 1) {
            if (a[j] > a[j + 1]) {
                var t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
            j = j + 1;
        }
        i = i + 1;
    }
    return a;
}

fn show(a) {
    var i = 0;
    var line = "";
    while (i < len(a)) {
        line = line + str(a[i]);
        if (i < len(a) - 1) {
            line = line + " ";
        }
        i = i + 1;
    }
    println(line);
}

fn main() {
    var a = array(12);
    fill(a, 7);
    println("до сортировки:");
    show(a);
    sort(a);
    println("после сортировки:");
    show(a);
}
