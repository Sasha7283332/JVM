#include "parser.h"

#include "common.h"
#include "lexer.h"

namespace mvm {
namespace {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

    Module parse() {
        Module module;
        while (!atEnd()) {
            if (peek().isKeyword("fn")) {
                module.functions.push_back(parseFunction());
            } else if (peek().isKeyword("var")) {
                module.globals.push_back(parseGlobal());
            } else {
                throw SourceError(peek().line,
                                  "на верхнем уровне ожидается fn или var, получено " + describe(peek()));
            }
        }
        return module;
    }

private:
    const Token& peek() const { return tokens_[pos_]; }
    const Token& previous() const { return tokens_[pos_ - 1]; }
    bool atEnd() const { return peek().type == TokenType::End; }

    static std::string describe(const Token& t) {
        if (t.type == TokenType::End) return "конец файла";
        if (t.type == TokenType::Str) return "строка";
        return "\"" + t.text + "\"";
    }

    const Token& advance() {
        if (!atEnd()) pos_++;
        return previous();
    }

    bool matchPunct(const std::string& s) {
        if (peek().isPunct(s)) { pos_++; return true; }
        return false;
    }

    bool matchKeyword(const std::string& s) {
        if (peek().isKeyword(s)) { pos_++; return true; }
        return false;
    }

    void expectPunct(const std::string& s) {
        if (!matchPunct(s)) {
            throw SourceError(peek().line, "ожидалось \"" + s + "\", получено " + describe(peek()));
        }
    }

    std::string expectIdent(const char* what) {
        if (peek().type != TokenType::Ident) {
            throw SourceError(peek().line,
                              std::string("ожидалось имя ") + what + ", получено " + describe(peek()));
        }
        return advance().text;
    }

    template <typename T>
    std::unique_ptr<T> make(int line) {
        auto node = std::make_unique<T>();
        node->line = line;
        return node;
    }

    GlobalDecl parseGlobal() {
        const int line = peek().line;
        matchKeyword("var");
        GlobalDecl decl;
        decl.line = line;
        decl.name = expectIdent("переменной");
        expectPunct("=");
        decl.init = parseExpr();
        expectPunct(";");
        return decl;
    }

    FuncDecl parseFunction() {
        const int line = peek().line;
        matchKeyword("fn");
        FuncDecl fn;
        fn.line = line;
        fn.name = expectIdent("функции");
        expectPunct("(");
        if (!peek().isPunct(")")) {
            do {
                fn.params.push_back(expectIdent("параметра"));
            } while (matchPunct(","));
        }
        expectPunct(")");
        fn.body = parseBlock();
        return fn;
    }

    std::unique_ptr<BlockStmt> parseBlock() {
        const int line = peek().line;
        expectPunct("{");
        auto block = make<BlockStmt>(line);
        while (!peek().isPunct("}")) {
            if (atEnd()) throw SourceError(line, "блок { не закрыт");
            block->statements.push_back(parseStatement());
        }
        expectPunct("}");
        return block;
    }

    StmtPtr parseStatement() {
        const int line = peek().line;

        if (peek().isPunct("{")) return parseBlock();

        if (matchKeyword("var")) {
            auto stmt = make<VarStmt>(line);
            stmt->name = expectIdent("переменной");
            expectPunct("=");
            stmt->init = parseExpr();
            expectPunct(";");
            return stmt;
        }

        if (matchKeyword("if")) {
            auto stmt = make<IfStmt>(line);
            expectPunct("(");
            stmt->condition = parseExpr();
            expectPunct(")");
            stmt->thenBranch = parseBlock();
            if (matchKeyword("else")) {
                if (peek().isKeyword("if")) {
                    auto wrapper = make<BlockStmt>(peek().line);
                    wrapper->statements.push_back(parseStatement());
                    stmt->elseBranch = std::move(wrapper);
                } else {
                    stmt->elseBranch = parseBlock();
                }
            }
            return stmt;
        }

        if (matchKeyword("while")) {
            auto stmt = make<WhileStmt>(line);
            expectPunct("(");
            stmt->condition = parseExpr();
            expectPunct(")");
            stmt->body = parseBlock();
            return stmt;
        }

        if (matchKeyword("for")) {
            auto stmt = make<ForStmt>(line);
            expectPunct("(");
            if (peek().isPunct(";")) {
                advance();
            } else {
                stmt->init = parseStatement();
            }
            if (!peek().isPunct(";")) stmt->condition = parseExpr();
            expectPunct(";");
            if (!peek().isPunct(")")) stmt->step = parseStepStatement();
            expectPunct(")");
            stmt->body = parseBlock();
            return stmt;
        }

        if (matchKeyword("return")) {
            auto stmt = make<ReturnStmt>(line);
            if (!peek().isPunct(";")) stmt->value = parseExpr();
            expectPunct(";");
            return stmt;
        }

        if (matchKeyword("break")) {
            expectPunct(";");
            return make<BreakStmt>(line);
        }

        if (matchKeyword("continue")) {
            expectPunct(";");
            return make<ContinueStmt>(line);
        }

        ExprPtr first = parseExpr();
        if (peek().isPunct("=")) {
            advance();
            if (dynamic_cast<VarExpr*>(first.get()) == nullptr &&
                dynamic_cast<IndexExpr*>(first.get()) == nullptr) {
                throw SourceError(line, "слева от = должна быть переменная или элемент массива");
            }
            auto stmt = make<AssignStmt>(line);
            stmt->target = std::move(first);
            stmt->value = parseExpr();
            expectPunct(";");
            return stmt;
        }

        auto stmt = make<ExprStmt>(line);
        stmt->expr = std::move(first);
        expectPunct(";");
        return stmt;
    }

    StmtPtr parseStepStatement() {
        const int line = peek().line;
        ExprPtr first = parseExpr();
        if (peek().isPunct("=")) {
            advance();
            if (dynamic_cast<VarExpr*>(first.get()) == nullptr &&
                dynamic_cast<IndexExpr*>(first.get()) == nullptr) {
                throw SourceError(line, "слева от = должна быть переменная или элемент массива");
            }
            auto stmt = make<AssignStmt>(line);
            stmt->target = std::move(first);
            stmt->value = parseExpr();
            return stmt;
        }
        auto stmt = make<ExprStmt>(line);
        stmt->expr = std::move(first);
        return stmt;
    }

    ExprPtr parseExpr() { return parseOr(); }

    ExprPtr makeBinary(const std::string& op, ExprPtr left, ExprPtr right, int line) {
        auto node = make<BinaryExpr>(line);
        node->op = op;
        node->left = std::move(left);
        node->right = std::move(right);
        return node;
    }

    ExprPtr parseOr() {
        ExprPtr left = parseAnd();
        while (peek().isPunct("||")) {
            const int line = advance().line;
            left = makeBinary("||", std::move(left), parseAnd(), line);
        }
        return left;
    }

    ExprPtr parseAnd() {
        ExprPtr left = parseEquality();
        while (peek().isPunct("&&")) {
            const int line = advance().line;
            left = makeBinary("&&", std::move(left), parseEquality(), line);
        }
        return left;
    }

    ExprPtr parseEquality() {
        ExprPtr left = parseComparison();
        while (peek().isPunct("==") || peek().isPunct("!=")) {
            const std::string op = peek().text;
            const int line = advance().line;
            left = makeBinary(op, std::move(left), parseComparison(), line);
        }
        return left;
    }

    ExprPtr parseComparison() {
        ExprPtr left = parseTerm();
        while (peek().isPunct("<") || peek().isPunct("<=") || peek().isPunct(">") ||
               peek().isPunct(">=")) {
            const std::string op = peek().text;
            const int line = advance().line;
            left = makeBinary(op, std::move(left), parseTerm(), line);
        }
        return left;
    }

    ExprPtr parseTerm() {
        ExprPtr left = parseFactor();
        while (peek().isPunct("+") || peek().isPunct("-")) {
            const std::string op = peek().text;
            const int line = advance().line;
            left = makeBinary(op, std::move(left), parseFactor(), line);
        }
        return left;
    }

    ExprPtr parseFactor() {
        ExprPtr left = parseUnary();
        while (peek().isPunct("*") || peek().isPunct("/") || peek().isPunct("%")) {
            const std::string op = peek().text;
            const int line = advance().line;
            left = makeBinary(op, std::move(left), parseUnary(), line);
        }
        return left;
    }

    ExprPtr parseUnary() {
        if (peek().isPunct("-") || peek().isPunct("!")) {
            const std::string op = peek().text;
            const int line = advance().line;
            auto node = make<UnaryExpr>(line);
            node->op = op;
            node->operand = parseUnary();
            return node;
        }
        return parsePostfix();
    }

    ExprPtr parsePostfix() {
        ExprPtr expr = parsePrimary();
        while (peek().isPunct("[")) {
            const int line = advance().line;
            auto node = make<IndexExpr>(line);
            node->array = std::move(expr);
            node->index = parseExpr();
            expectPunct("]");
            expr = std::move(node);
        }
        return expr;
    }

    ExprPtr parsePrimary() {
        const Token& t = peek();
        const int line = t.line;

        if (t.type == TokenType::Int) {
            auto node = make<IntLit>(line);
            node->value = advance().intValue;
            return node;
        }
        if (t.type == TokenType::Str) {
            auto node = make<StrLit>(line);
            node->value = advance().text;
            return node;
        }
        if (t.isKeyword("true") || t.isKeyword("false")) {
            auto node = make<BoolLit>(line);
            node->value = advance().text == "true";
            return node;
        }
        if (t.isKeyword("nil")) {
            advance();
            return make<NilLit>(line);
        }
        if (t.isPunct("(")) {
            advance();
            ExprPtr inner = parseExpr();
            expectPunct(")");
            return inner;
        }
        if (t.type == TokenType::Ident) {
            const std::string name = advance().text;
            if (matchPunct("(")) {
                auto node = make<CallExpr>(line);
                node->name = name;
                if (!peek().isPunct(")")) {
                    do {
                        node->args.push_back(parseExpr());
                    } while (matchPunct(","));
                }
                expectPunct(")");
                return node;
            }
            auto node = make<VarExpr>(line);
            node->name = name;
            return node;
        }

        throw SourceError(line, "не удалось разобрать выражение рядом с " + describe(t));
    }

    std::vector<Token> tokens_;
    size_t pos_ = 0;
};

} // namespace

Module parseModule(const std::string& source) {
    Parser parser(lex(source));
    return parser.parse();
}

} // namespace mvm
