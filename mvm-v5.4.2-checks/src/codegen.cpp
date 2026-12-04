#include "codegen.h"

#include <map>
#include <vector>

#include "ast.h"
#include "common.h"
#include "opcodes.h"
#include "parser.h"

namespace mvm {
namespace {

struct Builtin {
    Op op;
    size_t arity;
    bool pushesResult;
};

const std::map<std::string, Builtin>& builtins() {
    static const std::map<std::string, Builtin> table = {
        {"print",    {Op::PRINT,    1, false}},
        {"println",  {Op::PRINTLN,  1, false}},
        {"read_int", {Op::READ_INT, 0, true}},
        {"read_str", {Op::READ_STR, 0, true}},
        {"len",      {Op::ALEN,     1, true}},
        {"array",    {Op::NEWARR,   1, true}},
        {"str",      {Op::TO_STR,   1, true}},
        {"gc",       {Op::GC,       0, false}},
        {"weak",     {Op::WEAKREF,  1, true}},
        {"deref",    {Op::WEAKGET,  1, true}},
    };
    return table;
}

struct LocalVar {
    std::string name;
    int depth = 0;
};

struct LoopContext {
    size_t continueTarget = 0;
    bool continueKnown = true;
    std::vector<size_t> continueJumps;
    std::vector<size_t> breakJumps;
};

class Codegen {
public:
    Program compile(const Module& module) {
        collectDeclarations(module);

        for (const FuncDecl& fn : module.functions) compileFunction(fn);
        compileInit(module);

        Program p;
        p.constants = constants_;
        p.functions = functions_;
        p.globalNames = globalNames_;
        p.numGlobals = static_cast<uint16_t>(globalNames_.size());
        p.entry = initIndex_;
        return p;
    }

private:
    void collectDeclarations(const Module& module) {
        for (const GlobalDecl& g : module.globals) {
            if (globalIndex_.count(g.name)) {
                throw SourceError(g.line, "глобальная переменная " + g.name + " объявлена дважды");
            }
            globalIndex_[g.name] = static_cast<uint16_t>(globalNames_.size());
            globalNames_.push_back(g.name);
        }

        for (const FuncDecl& fn : module.functions) {
            if (functionIndex_.count(fn.name)) {
                throw SourceError(fn.line, "функция " + fn.name + " объявлена дважды");
            }
            if (builtins().count(fn.name)) {
                throw SourceError(fn.line, "имя " + fn.name + " занято встроенной функцией");
            }
            functionIndex_[fn.name] = static_cast<uint16_t>(functions_.size());
            functionArity_[fn.name] = fn.params.size();

            Function out;
            out.name = fn.name;
            out.arity = static_cast<uint16_t>(fn.params.size());
            functions_.push_back(out);
        }

        auto mainIt = functionIndex_.find("main");
        if (mainIt == functionIndex_.end()) {
            throw SourceError(1, "в программе нет функции main");
        }
        if (functionArity_["main"] != 0) {
            throw SourceError(module.functions[mainIt->second].line,
                              "функция main не должна иметь параметров");
        }

        Function init;
        init.name = "@init";
        init.arity = 0;
        init.numLocals = 0;
        initIndex_ = static_cast<uint16_t>(functions_.size());
        functions_.push_back(init);
    }

    std::vector<uint8_t>& code() { return functions_[currentFunction_].code; }

    void emit(Op op) { writeU8(code(), static_cast<uint8_t>(op)); }

    void emitU16(Op op, uint16_t value) {
        emit(op);
        writeU16(code(), value);
    }

    void emitI32(Op op, int32_t value) {
        emit(op);
        writeI32(code(), value);
    }

    size_t emitJump(Op op) {
        emit(op);
        const size_t at = code().size();
        writeI32(code(), 0);
        return at;
    }

    void patchJump(size_t at, int line) {
        const long long rel = static_cast<long long>(code().size()) - static_cast<long long>(at + 4);
        if (rel < INT32_MIN || rel > INT32_MAX) throw SourceError(line, "слишком далёкий переход");
        const int32_t value = static_cast<int32_t>(rel);
        for (int i = 0; i < 4; i++) {
            code()[at + static_cast<size_t>(i)] =
                static_cast<uint8_t>((static_cast<uint32_t>(value) >> (8 * i)) & 0xFF);
        }
    }

    void emitJumpTo(Op op, size_t target, int line) {
        emit(op);
        const size_t at = code().size();
        const long long rel = static_cast<long long>(target) - static_cast<long long>(at + 4);
        if (rel < INT32_MIN || rel > INT32_MAX) throw SourceError(line, "слишком далёкий переход");
        writeI32(code(), static_cast<int32_t>(rel));
    }

    uint16_t internString(const std::string& s, int line) {
        auto it = stringPool_.find(s);
        if (it != stringPool_.end()) return it->second;
        if (constants_.size() >= 0xFFFF) throw SourceError(line, "пул констант переполнен");
        const uint16_t idx = static_cast<uint16_t>(constants_.size());
        constants_.push_back(Constant::makeStr(s));
        stringPool_[s] = idx;
        return idx;
    }

    uint16_t internInt(int64_t v, int line) {
        auto it = intPool_.find(v);
        if (it != intPool_.end()) return it->second;
        if (constants_.size() >= 0xFFFF) throw SourceError(line, "пул констант переполнен");
        const uint16_t idx = static_cast<uint16_t>(constants_.size());
        constants_.push_back(Constant::makeInt(v));
        intPool_[v] = idx;
        return idx;
    }

    void beginScope() { scopeDepth_++; }

    void endScope() {
        while (!locals_.empty() && locals_.back().depth == scopeDepth_) locals_.pop_back();
        scopeDepth_--;
    }

    uint16_t declareLocal(const std::string& name, int line) {
        for (size_t i = locals_.size(); i-- > 0;) {
            if (locals_[i].depth != scopeDepth_) break;
            if (locals_[i].name == name) {
                throw SourceError(line, "переменная " + name + " уже объявлена в этом блоке");
            }
        }
        if (locals_.size() >= 0xFFFF) throw SourceError(line, "слишком много локальных переменных");

        const uint16_t slot = static_cast<uint16_t>(locals_.size());
        locals_.push_back(LocalVar{name, scopeDepth_});
        if (locals_.size() > maxLocals_) maxLocals_ = locals_.size();
        if (localNames_.size() < maxLocals_) localNames_.resize(maxLocals_);
        localNames_[slot] = name;
        return slot;
    }

    int resolveLocal(const std::string& name) const {
        for (size_t i = locals_.size(); i-- > 0;) {
            if (locals_[i].name == name) return static_cast<int>(i);
        }
        return -1;
    }

    void compileFunction(const FuncDecl& fn) {
        currentFunction_ = functionIndex_[fn.name];
        locals_.clear();
        localNames_.clear();
        maxLocals_ = 0;
        scopeDepth_ = 0;
        loops_.clear();

        for (const std::string& param : fn.params) declareLocal(param, fn.line);

        compileBlock(*fn.body);

        emit(Op::PUSH_NIL);
        emit(Op::RET);

        functions_[currentFunction_].numLocals = static_cast<uint16_t>(maxLocals_);
        functions_[currentFunction_].localNames = localNames_;
    }

    void compileInit(const Module& module) {
        currentFunction_ = initIndex_;
        locals_.clear();
        localNames_.clear();
        maxLocals_ = 0;
        scopeDepth_ = 0;
        loops_.clear();

        for (const GlobalDecl& g : module.globals) {
            compileExpr(*g.init);
            emitU16(Op::GSTORE, globalIndex_[g.name]);
        }

        emitU16(Op::CALL, functionIndex_["main"]);
        emit(Op::POP);
        emit(Op::HALT);

        functions_[initIndex_].numLocals = static_cast<uint16_t>(maxLocals_);
        functions_[initIndex_].localNames = localNames_;
    }

    void compileBlock(const BlockStmt& block) {
        beginScope();
        for (const StmtPtr& stmt : block.statements) compileStmt(*stmt);
        endScope();
    }

    void compileStmt(const Stmt& stmt) {
        if (auto* s = dynamic_cast<const BlockStmt*>(&stmt)) { compileBlock(*s); return; }

        if (auto* s = dynamic_cast<const VarStmt*>(&stmt)) {
            compileExpr(*s->init);
            const uint16_t slot = declareLocal(s->name, s->line);
            emitU16(Op::STORE, slot);
            return;
        }

        if (auto* s = dynamic_cast<const AssignStmt*>(&stmt)) {
            compileAssign(*s);
            return;
        }

        if (auto* s = dynamic_cast<const IfStmt*>(&stmt)) {
            compileExpr(*s->condition);
            const size_t toElse = emitJump(Op::JZ);
            compileBlock(*s->thenBranch);

            if (s->elseBranch) {
                const size_t toEnd = emitJump(Op::JMP);
                patchJump(toElse, s->line);
                compileBlock(*s->elseBranch);
                patchJump(toEnd, s->line);
            } else {
                patchJump(toElse, s->line);
            }
            return;
        }

        if (auto* s = dynamic_cast<const WhileStmt*>(&stmt)) {
            const size_t start = code().size();
            compileExpr(*s->condition);
            const size_t toEnd = emitJump(Op::JZ);

            loops_.push_back(LoopContext{start, true, {}, {}});
            compileBlock(*s->body);
            emitJumpTo(Op::JMP, start, s->line);
            patchJump(toEnd, s->line);

            for (size_t at : loops_.back().breakJumps) patchJump(at, s->line);
            loops_.pop_back();
            return;
        }

        if (auto* s = dynamic_cast<const ForStmt*>(&stmt)) {
            beginScope();
            if (s->init) compileStmt(*s->init);

            const size_t start = code().size();
            size_t toEnd = 0;
            const bool hasCondition = static_cast<bool>(s->condition);
            if (hasCondition) {
                compileExpr(*s->condition);
                toEnd = emitJump(Op::JZ);
            }

            loops_.push_back(LoopContext{0, false, {}, {}});
            compileBlock(*s->body);

            // В цикле for переход по continue ведёт к шагу цикла.
            for (size_t at : loops_.back().continueJumps) patchJump(at, s->line);
            if (s->step) compileStmt(*s->step);
            emitJumpTo(Op::JMP, start, s->line);

            if (hasCondition) patchJump(toEnd, s->line);
            for (size_t at : loops_.back().breakJumps) patchJump(at, s->line);
            loops_.pop_back();
            endScope();
            return;
        }

        if (auto* s = dynamic_cast<const ReturnStmt*>(&stmt)) {
            if (s->value) {
                compileExpr(*s->value);
            } else {
                emit(Op::PUSH_NIL);
            }
            emit(Op::RET);
            return;
        }

        if (auto* s = dynamic_cast<const BreakStmt*>(&stmt)) {
            if (loops_.empty()) throw SourceError(s->line, "break вне цикла");
            loops_.back().breakJumps.push_back(emitJump(Op::JMP));
            return;
        }

        if (auto* s = dynamic_cast<const ContinueStmt*>(&stmt)) {
            if (loops_.empty()) throw SourceError(s->line, "continue вне цикла");
            if (loops_.back().continueKnown) {
                emitJumpTo(Op::JMP, loops_.back().continueTarget, s->line);
            } else {
                loops_.back().continueJumps.push_back(emitJump(Op::JMP));
            }
            return;
        }

        if (auto* s = dynamic_cast<const ExprStmt*>(&stmt)) {
            compileExpr(*s->expr);
            emit(Op::POP);
            return;
        }

        throw SourceError(stmt.line, "внутренняя ошибка: неизвестный вид инструкции");
    }

    void compileAssign(const AssignStmt& s) {
        if (auto* target = dynamic_cast<const VarExpr*>(s.target.get())) {
            compileExpr(*s.value);
            const int local = resolveLocal(target->name);
            if (local >= 0) {
                emitU16(Op::STORE, static_cast<uint16_t>(local));
                return;
            }
            auto it = globalIndex_.find(target->name);
            if (it == globalIndex_.end()) {
                throw SourceError(s.line, "неизвестная переменная " + target->name);
            }
            emitU16(Op::GSTORE, it->second);
            return;
        }

        if (auto* target = dynamic_cast<const IndexExpr*>(s.target.get())) {
            compileExpr(*target->array);
            compileExpr(*target->index);
            compileExpr(*s.value);
            emit(Op::ASTORE);
            return;
        }

        throw SourceError(s.line, "слева от = должна быть переменная или элемент массива");
    }

    void compileExpr(const Expr& expr) {
        if (auto* e = dynamic_cast<const IntLit*>(&expr)) {
            if (e->value >= INT32_MIN && e->value <= INT32_MAX) {
                emitI32(Op::PUSH_INT, static_cast<int32_t>(e->value));
            } else {
                emitU16(Op::CONST, internInt(e->value, e->line));
            }
            return;
        }

        if (auto* e = dynamic_cast<const StrLit*>(&expr)) {
            emitU16(Op::CONST, internString(e->value, e->line));
            return;
        }

        if (auto* e = dynamic_cast<const BoolLit*>(&expr)) {
            emit(e->value ? Op::PUSH_TRUE : Op::PUSH_FALSE);
            return;
        }

        if (dynamic_cast<const NilLit*>(&expr)) {
            emit(Op::PUSH_NIL);
            return;
        }

        if (auto* e = dynamic_cast<const VarExpr*>(&expr)) {
            const int local = resolveLocal(e->name);
            if (local >= 0) {
                emitU16(Op::LOAD, static_cast<uint16_t>(local));
                return;
            }
            auto it = globalIndex_.find(e->name);
            if (it == globalIndex_.end()) {
                throw SourceError(e->line, "неизвестная переменная " + e->name);
            }
            emitU16(Op::GLOAD, it->second);
            return;
        }

        if (auto* e = dynamic_cast<const IndexExpr*>(&expr)) {
            compileExpr(*e->array);
            compileExpr(*e->index);
            emit(Op::ALOAD);
            return;
        }

        if (auto* e = dynamic_cast<const UnaryExpr*>(&expr)) {
            compileExpr(*e->operand);
            emit(e->op == "-" ? Op::NEG : Op::NOT);
            return;
        }

        if (auto* e = dynamic_cast<const BinaryExpr*>(&expr)) {
            compileBinary(*e);
            return;
        }

        if (auto* e = dynamic_cast<const CallExpr*>(&expr)) {
            compileCall(*e);
            return;
        }

        throw SourceError(expr.line, "внутренняя ошибка: неизвестный вид выражения");
    }

    void compileBinary(const BinaryExpr& e) {
        if (e.op == "&&" || e.op == "||") {
            compileExpr(*e.left);
            emit(Op::DUP);
            const size_t shortCircuit = emitJump(e.op == "&&" ? Op::JZ : Op::JNZ);
            emit(Op::POP);
            compileExpr(*e.right);
            patchJump(shortCircuit, e.line);
            return;
        }

        compileExpr(*e.left);
        compileExpr(*e.right);

        static const std::map<std::string, Op> ops = {
            {"+", Op::ADD}, {"-", Op::SUB}, {"*", Op::MUL}, {"/", Op::DIV},
            {"%", Op::MOD}, {"==", Op::EQ}, {"!=", Op::NE}, {"<", Op::LT},
            {"<=", Op::LE}, {">", Op::GT}, {">=", Op::GE},
        };
        auto it = ops.find(e.op);
        if (it == ops.end()) throw SourceError(e.line, "неизвестная операция " + e.op);
        emit(it->second);
    }

    void compileCall(const CallExpr& e) {
        auto builtin = builtins().find(e.name);
        if (builtin != builtins().end()) {
            if (e.args.size() != builtin->second.arity) {
                throw SourceError(e.line, e.name + " ожидает " +
                                              std::to_string(builtin->second.arity) +
                                              " аргументов, передано " +
                                              std::to_string(e.args.size()));
            }
            for (const ExprPtr& arg : e.args) compileExpr(*arg);
            emit(builtin->second.op);
            if (!builtin->second.pushesResult) emit(Op::PUSH_NIL);
            return;
        }

        auto it = functionIndex_.find(e.name);
        if (it == functionIndex_.end()) throw SourceError(e.line, "неизвестная функция " + e.name);

        const size_t arity = functionArity_[e.name];
        if (e.args.size() != arity) {
            throw SourceError(e.line, "функция " + e.name + " ожидает " + std::to_string(arity) +
                                          " аргументов, передано " + std::to_string(e.args.size()));
        }
        for (const ExprPtr& arg : e.args) compileExpr(*arg);
        emitU16(Op::CALL, it->second);
    }

    std::vector<Constant> constants_;
    std::map<std::string, uint16_t> stringPool_;
    std::map<int64_t, uint16_t> intPool_;

    std::vector<Function> functions_;
    std::map<std::string, uint16_t> functionIndex_;
    std::map<std::string, size_t> functionArity_;
    uint16_t initIndex_ = 0;

    std::vector<std::string> globalNames_;
    std::map<std::string, uint16_t> globalIndex_;

    size_t currentFunction_ = 0;
    std::vector<LocalVar> locals_;
    std::vector<std::string> localNames_;
    size_t maxLocals_ = 0;
    int scopeDepth_ = 0;
    std::vector<LoopContext> loops_;
};

} // namespace

Program compileSource(const std::string& source) {
    Codegen gen;
    return gen.compile(parseModule(source));
}

} // namespace mvm
