var counter = 0;
var label = "шаг";
fn bump() {
    counter = counter + 1;
    return counter;
}
fn main() {
    bump();
    bump();
    bump();
    println(label + " " + str(counter));
}
