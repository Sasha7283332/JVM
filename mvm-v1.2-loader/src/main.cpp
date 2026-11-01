#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "common.h"
#include "loader.h"
#include "program.h"
#include "vm.h"

namespace {

void printUsage() {
    std::cout <<
        "ВМ: стековая виртуальная машина\n"
        "\n"
        "Использование:\n"
        "  mvm run <файл.mvb>                  выполнить программу\n"
        "\n"
        "Пример запуска  mvm run examples/sum.mvb\n";
}

int cmdRun(const std::vector<std::string>& args) {
    if (args.empty()) {
        std::cerr << "не указан входной файл\n";
        return 2;
    }

    for (size_t i = 1; i < args.size(); i++) {
        std::cerr << "неизвестный ключ: " << args[i] << "\n";
        return 2;
    }

    const mvm::VmOptions options;
    const mvm::Program program = mvm::loadProgramFromFile(args[0]);
    mvm::VM vm(program, options);
    return vm.run();
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty() || args[0] == "-h" || args[0] == "--help" || args[0] == "help") {
        printUsage();
        return args.empty() ? 2 : 0;
    }

    const std::string command = args[0];
    const std::vector<std::string> rest(args.begin() + 1, args.end());

    try {
        if (command == "run") return cmdRun(rest);

        std::cerr << "неизвестная команда: " << command << "\n\n";
        printUsage();
        return 2;
    } catch (const mvm::SourceError& e) {
        std::cerr << "ошибка в исходном тексте, " << e.what() << "\n";
        return 1;
    } catch (const mvm::LoadError& e) {
        std::cerr << "ошибка загрузки программы: " << e.what() << "\n";
        return 1;
    } catch (const mvm::VmError& e) {
        std::cout.flush();
        std::cerr << "ошибка исполнения: " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "внутренняя ошибка: " << e.what() << "\n";
        return 70;
    }
}
