fn main() {
    var secret = 37;
    var tries = 0;
    println("загадано число от 1 до 100");
    while (true) {
        print("ваш вариант: ");
        var guess = read_int();
        tries = tries + 1;
        if (guess < secret) {
            println("больше");
        } else if (guess > secret) {
            println("меньше");
        } else {
            println("угадано за " + str(tries) + " попыток");
            break;
        }
    }
}
