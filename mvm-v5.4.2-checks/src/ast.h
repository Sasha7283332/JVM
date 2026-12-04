#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mvm {

struct Expr;
struct Stmt;
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

struct Expr {
    int line = 0;
    virtual ~Expr() = default;
};

struct IntLit : Expr {
    int64_t value = 0;
};

struct StrLit : Expr {
    std::string value;
};

struct BoolLit : Expr {
    bool value = false;
};

struct NilLit : Expr {};

struct VarExpr : Expr {
    std::string name;
};

struct IndexExpr : Expr {
    ExprPtr array;
    ExprPtr index;
};

struct UnaryExpr : Expr {
    std::string op;
    ExprPtr operand;
};

struct BinaryExpr : Expr {
    std::string op;
    ExprPtr left;
    ExprPtr right;
};

struct CallExpr : Expr {
    std::string name;
    std::vector<ExprPtr> args;
};

struct Stmt {
    int line = 0;
    virtual ~Stmt() = default;
};

struct BlockStmt : Stmt {
    std::vector<StmtPtr> statements;
};

struct VarStmt : Stmt {
    std::string name;
    ExprPtr init;
};

struct AssignStmt : Stmt {
    ExprPtr target;  // VarExpr или IndexExpr
    ExprPtr value;
};

struct IfStmt : Stmt {
    ExprPtr condition;
    std::unique_ptr<BlockStmt> thenBranch;
    std::unique_ptr<BlockStmt> elseBranch;
};

struct WhileStmt : Stmt {
    ExprPtr condition;
    std::unique_ptr<BlockStmt> body;
};

struct ForStmt : Stmt {
    StmtPtr init;
    ExprPtr condition;          // пустое условие означает «истина»
    StmtPtr step;
    std::unique_ptr<BlockStmt> body;
};

struct ReturnStmt : Stmt {
    ExprPtr value;
};

struct ExprStmt : Stmt {
    ExprPtr expr;
};

struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};

struct FuncDecl {
    std::string name;
    std::vector<std::string> params;
    std::unique_ptr<BlockStmt> body;
    int line = 0;
};

struct GlobalDecl {
    std::string name;
    ExprPtr init;
    int line = 0;
};

struct Module {
    std::vector<GlobalDecl> globals;
    std::vector<FuncDecl> functions;
};

} // namespace mvm
