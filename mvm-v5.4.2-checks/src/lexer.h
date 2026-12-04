#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mvm {

enum class TokenType { End, Int, Str, Ident, Keyword, Punct };

struct Token {
    TokenType type = TokenType::End;
    std::string text;       // текст лексемы, для строк уже без кавычек
    int64_t intValue = 0;
    int line = 0;

    bool is(TokenType t, const std::string& s) const { return type == t && text == s; }
    bool isPunct(const std::string& s) const { return is(TokenType::Punct, s); }
    bool isKeyword(const std::string& s) const { return is(TokenType::Keyword, s); }
};

std::vector<Token> lex(const std::string& source);

} // namespace mvm
