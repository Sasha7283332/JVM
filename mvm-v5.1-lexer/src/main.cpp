#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "assembler.h"
#include "common.h"
#include "disassembler.h"
#include "lexer.h"
#include "loader.h"
#include "program.h"
#include "verifier.h"
#include "vm.h"

namespace {

void printUsage() {
    std::cout <<
        "ВМ: стековая виртуальная машина с кучей и сборщиком мусора\n"
        "\n"
        "Использование:\n"
        "  mvm tokens  <файл.sl>                   показать токены\n"
        "  mvm asm     <файл.masm> [-o файл.mvb]   собрать ассемблер в байткод\n"
        "  mvm disasm  <файл.mvb>                  показать байткод в читаемом виде\n"
        "  mvm run     <файл.mvb>  [ключи]         выполнить программу\n"
        "\n"
        "Ключи run:\n"
        "  --trace            печатать каждую инструкцию и стек\n"
        "  --stats            печатать статистику после завершения\n"
        "  --gc-log           печатать отчёт о каждой сборке мусора\n"
        "  --gc-threshold N   порог сборки мусора в байтах (по умолчанию 65536)\n"
        "  --no-gc            отключить сборку мусора\n"
        "\n"
        "Примеры:\n"
        "  mvm tokens  <файл.sl>                   показать токены\n"
        "  mvm asm examples/fib.masm -o fib.mvb\n"
        "  mvm run fib.mvb --stats\n";
}

std::string replaceExtension(const std::string& path, const std::string& ext) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
        return path + ext;
    }
    return path.substr(0, dot) + ext;
}

bool parseSize(const std::string& text, size_t& out) {
    try {
        size_t used = 0;
        long long v = std::stoll(text, &used, 0);
        if (used != text.size() || v < 0) return false;
        out = static_cast<size_t>(v);
        return true;
    } catch (...) {
        return false;
    }
}

int cmdTokens(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::cerr << "Использование: mvm tokens файл.sl\n";
        return 2;
    }
    const auto tokens = mvm::lex(mvm::readFileText(args.front()));
    for (const auto& t : tokens) {
        const char* kind = "";
        switch (t.type) {
            case mvm::TokenType::End:     kind = "End"; break;
            case mvm::TokenType::Int:     kind = "Int"; break;
            case mvm::TokenType::Str:     kind = "Str"; break;
            case mvm::TokenType::Ident:   kind = "Ident"; break;
            case mvm::TokenType::Keyword: kind = "Keyword"; break;
            case mvm::TokenType::Punct:   kind = "Punct"; break;
        }
        std::cout << t.line << " " << kind;
        if (t.type != mvm::TokenType::End)
            std::cout << " " << (t.type == mvm::TokenType::Str ? mvm::quoteString(t.text) : t.text);
        std::cout << "\n";
    }
    return 0;
}

int cmdAsm(const std::vector<std::string>& args) {
    if (args.empty()) {
        std::cerr << "не указан входной файл\n";
        return 2;
    }
    const std::string input = args[0];
    std::string output = replaceExtension(input, ".mvb");

    for (size_t i = 1; i < args.size(); i++) {
        if (args[i] == "-o" && i + 1 < args.size()) {
            output = args[++i];
        } else {
            std::cerr << "неизвестный ключ: " << args[i] << "\n";
            return 2;
        }
    }

    const std::string source = mvm::readFileText(input);
    const mvm::Program program = mvm::assemble(source);

    mvm::verifyProgram(program);
    mvm::writeFileBytes(output, mvm::serializeProgram(program));

    std::cerr << "готово: " << output << " (функций " << program.functions.size()
              << ", констант " << program.constants.size() << ", глобальных "
              << program.numGlobals << ")\n";
    return 0;
}

int cmdDisasm(const std::vector<std::string>& args) {
    if (args.empty()) {
        std::cerr << "не указан входной файл\n";
        return 2;
    }
    const mvm::Program program = mvm::loadProgramFromFile(args[0]);
    mvm::disassembleProgram(program, std::cout);
    return 0;
}

int cmdRun(const std::vector<std::string>& args) {
    if (args.empty()) {
        std::cerr << "не указан входной файл\n";
        return 2;
    }

    mvm::VmOptions options;
    for (size_t i = 1; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "--trace") {
            options.trace = true;
        } else if (a == "--stats") {
            options.stats = true;
        } else if (a == "--gc-log") {
            options.gcVerbose = true;
        } else if (a == "--no-gc") {
            options.gcEnabled = false;
        } else if (a == "--gc-threshold" && i + 1 < args.size()) {
            if (!parseSize(args[++i], options.gcThreshold)) {
                std::cerr << "--gc-threshold ожидает число\n";
                return 2;
            }
        } else {
            std::cerr << "неизвестный ключ: " << a << "\n";
            return 2;
        }
    }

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
        if (command == "tokens") return cmdTokens(rest);
        if (command == "asm") return cmdAsm(rest);
        if (command == "disasm") return cmdDisasm(rest);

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
