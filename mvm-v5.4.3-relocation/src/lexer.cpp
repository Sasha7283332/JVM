#include "lexer.h"

#include <cctype>
#include <set>

#include "common.h"

namespace mvm {
namespace {

const std::set<std::string>& keywords() {
    static const std::set<std::string> k = {"fn",     "var",  "if",    "else", "while",
                                            "for",    "return", "true", "false", "nil",
                                            "break",  "continue"};
    return k;
}

const char* kTwoCharPunct[] = {"==", "!=", "<=", ">=", "&&", "||"};
const char kOneCharPunct[] = "()[]{},;=<>+-*/%!";

// Байты с установленным старшим битом допустимы в идентификаторах.
bool isIdentStart(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalpha(u) || c == '_' || u >= 0x80;
}

bool isIdentPart(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) || c == '_' || u >= 0x80;
}

} // namespace

std::vector<Token> lex(const std::string& src) {
    std::vector<Token> out;
    size_t i = 0;
    int line = 1;

    while (i < src.size()) {
        const char c = src[i];

        if (c == '\n') { line++; i++; continue; }
        if (std::isspace(static_cast<unsigned char>(c))) { i++; continue; }

        if (c == '/' && i + 1 < src.size() && src[i + 1] == '/') {
            while (i < src.size() && src[i] != '\n') i++;
            continue;
        }
        if (c == '/' && i + 1 < src.size() && src[i + 1] == '*') {
            const int start = line;
            i += 2;
            bool closed = false;
            while (i + 1 < src.size()) {
                if (src[i] == '\n') line++;
                if (src[i] == '*' && src[i + 1] == '/') { i += 2; closed = true; break; }
                i++;
            }
            if (!closed) throw SourceError(start, "комментарий /* не закрыт");
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(c))) {
            size_t start = i;
            while (i < src.size() && std::isdigit(static_cast<unsigned char>(src[i]))) i++;
            if (i < src.size() && isIdentStart(src[i])) {
                throw SourceError(line, "число не может переходить в имя");
            }
            Token t;
            t.type = TokenType::Int;
            t.text = src.substr(start, i - start);
            t.line = line;
            try {
                t.intValue = std::stoll(t.text);
            } catch (...) {
                throw SourceError(line, "число " + t.text + " не помещается в 64 бита");
            }
            out.push_back(t);
            continue;
        }

        if (isIdentStart(c)) {
            size_t start = i;
            while (i < src.size() && isIdentPart(src[i])) i++;
            Token t;
            t.text = src.substr(start, i - start);
            t.type = keywords().count(t.text) ? TokenType::Keyword : TokenType::Ident;
            t.line = line;
            out.push_back(t);
            continue;
        }

        if (c == '"') {
            const int start = line;
            i++;
            std::string value;
            bool closed = false;
            while (i < src.size()) {
                const char ch = src[i];
                if (ch == '"') { i++; closed = true; break; }
                if (ch == '\n') break;
                if (ch == '\\') {
                    if (i + 1 >= src.size()) break;
                    const char esc = src[i + 1];
                    switch (esc) {
                        case 'n':  value += '\n'; break;
                        case 't':  value += '\t'; break;
                        case 'r':  value += '\r'; break;
                        case '\\': value += '\\'; break;
                        case '"':  value += '"';  break;
                        default:
                            throw SourceError(line,
                                              std::string("неизвестная escape-последовательность \\") + esc);
                    }
                    i += 2;
                    continue;
                }
                value += ch;
                i++;
            }
            if (!closed) throw SourceError(start, "строка не закрыта кавычкой");
            Token t;
            t.type = TokenType::Str;
            t.text = value;
            t.line = start;
            out.push_back(t);
            continue;
        }

        bool matched = false;
        for (const char* p : kTwoCharPunct) {
            if (i + 1 < src.size() && src[i] == p[0] && src[i + 1] == p[1]) {
                Token t;
                t.type = TokenType::Punct;
                t.text = p;
                t.line = line;
                out.push_back(t);
                i += 2;
                matched = true;
                break;
            }
        }
        if (matched) continue;

        bool single = false;
        for (const char* p = kOneCharPunct; *p != '\0'; p++) {
            if (c == *p) { single = true; break; }
        }
        if (single) {
            Token t;
            t.type = TokenType::Punct;
            t.text = std::string(1, c);
            t.line = line;
            out.push_back(t);
            i++;
            continue;
        }

        if (c == '&' || c == '|') {
            throw SourceError(line, std::string("одиночный ") + c + " не поддерживается, нужен " + c + c);
        }
        throw SourceError(line, std::string("неизвестный символ '") + c + "'");
    }

    Token end;
    end.type = TokenType::End;
    end.line = line;
    out.push_back(end);
    return out;
}

} // namespace mvm
