#include "loader.h"

#include <fstream>
#include <sstream>

#include "common.h"
#include "verifier.h"

namespace mvm {
namespace {

class Reader {
public:
    Reader(const std::vector<uint8_t>& data) : data_(data) {}

    void need(size_t n, const char* what) {
        if (n > left()) {
            throw LoadError("файл обрывается на поле \"" + std::string(what) +
                            "\" (смещение " + std::to_string(pos_) + ")");
        }
    }

    uint8_t u8(const char* what) {
        need(1, what);
        return data_[pos_++];
    }

    uint16_t u16(const char* what) {
        need(2, what);
        uint16_t v = readU16(&data_[pos_]);
        pos_ += 2;
        return v;
    }

    uint32_t u32(const char* what) {
        need(4, what);
        uint32_t v = readU32(&data_[pos_]);
        pos_ += 4;
        return v;
    }

    int64_t i64(const char* what) {
        need(8, what);
        int64_t v = readI64(&data_[pos_]);
        pos_ += 8;
        return v;
    }

    std::string str(size_t n, const char* what) {
        need(n, what);
        std::string s(reinterpret_cast<const char*>(data_.data() + pos_), n);
        pos_ += n;
        return s;
    }

    std::vector<uint8_t> bytes(size_t n, const char* what) {
        need(n, what);
        std::vector<uint8_t> v(data_.begin() + static_cast<long>(pos_),
                               data_.begin() + static_cast<long>(pos_ + n));
        pos_ += n;
        return v;
    }

    size_t pos() const { return pos_; }
    size_t left() const { return data_.size() - pos_; }

private:
    const std::vector<uint8_t>& data_;
    size_t pos_ = 0;
};

void writeString(std::vector<uint8_t>& out, const std::string& s) {
    if (s.size() > 0xFFFF) throw LoadError("строка длиннее 65535 байт не помещается в формат");
    writeU16(out, static_cast<uint16_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}

std::string readString(Reader& r, const char* what) {
    uint16_t len = r.u16(what);
    return r.str(len, what);
}

} // namespace

std::vector<uint8_t> serializeProgram(const Program& program) {
    std::vector<uint8_t> out;
    for (uint8_t b : kMagic) out.push_back(b);
    writeU16(out, kFormatVersion);
    writeU16(out, 0);  // флаги, зарезервировано
    writeU16(out, program.numGlobals);
    writeU16(out, program.entry);

    writeU32(out, static_cast<uint32_t>(program.constants.size()));
    for (const Constant& c : program.constants) {
        writeU8(out, static_cast<uint8_t>(c.tag));
        if (c.tag == ConstTag::Int) {
            writeI64(out, c.intValue);
        } else {
            writeU32(out, static_cast<uint32_t>(c.strValue.size()));
            out.insert(out.end(), c.strValue.begin(), c.strValue.end());
        }
    }

    writeU32(out, static_cast<uint32_t>(program.functions.size()));
    for (const Function& f : program.functions) {
        writeString(out, f.name);
        writeU16(out, f.arity);
        writeU16(out, f.numLocals);
        writeU16(out, static_cast<uint16_t>(f.localNames.size()));
        for (const std::string& n : f.localNames) writeString(out, n);
        writeU32(out, static_cast<uint32_t>(f.code.size()));
        out.insert(out.end(), f.code.begin(), f.code.end());
    }

    writeU16(out, static_cast<uint16_t>(program.globalNames.size()));
    for (const std::string& n : program.globalNames) writeString(out, n);
    return out;
}

Program parseProgram(const std::vector<uint8_t>& bytes) {
    Reader r(bytes);

    std::vector<uint8_t> magic = r.bytes(4, "сигнатура");
    for (int i = 0; i < 4; i++) {
        if (magic[static_cast<size_t>(i)] != kMagic[i]) {
            throw LoadError("это не файл программы ВМ: неверная сигнатура");
        }
    }

    uint16_t version = r.u16("версия формата");
    if (version != kFormatVersion) {
        throw LoadError("версия формата " + std::to_string(version) +
                        " не поддерживается, ожидается " + std::to_string(kFormatVersion));
    }
    if (r.u16("флаги") != 0) throw LoadError("неподдерживаемые флаги");

    Program p;
    p.numGlobals = r.u16("число глобальных переменных");
    p.entry = r.u16("точка входа");

    uint32_t constCount = r.u32("размер пула констант");
    if (constCount > r.left() / 5) throw LoadError("файл обрывается в пуле констант");
    p.constants.reserve(constCount);
    for (uint32_t i = 0; i < constCount; i++) {
        uint8_t tag = r.u8("тег константы");
        if (tag == static_cast<uint8_t>(ConstTag::Int)) {
            p.constants.push_back(Constant::makeInt(r.i64("целая константа")));
        } else if (tag == static_cast<uint8_t>(ConstTag::Str)) {
            uint32_t len = r.u32("длина строковой константы");
            p.constants.push_back(Constant::makeStr(r.str(len, "строковая константа")));
        } else {
            throw LoadError("неизвестный тег константы " + std::to_string(tag) +
                            " у константы номер " + std::to_string(i));
        }
    }

    uint32_t funcCount = r.u32("число функций");
    if (funcCount == 0) throw LoadError("в программе нет ни одной функции");
    if (funcCount > r.left() / 12) throw LoadError("файл обрывается в таблице функций");
    p.functions.reserve(funcCount);
    for (uint32_t i = 0; i < funcCount; i++) {
        Function f;
        f.name = readString(r, "имя функции");
        f.arity = r.u16("число параметров");
        f.numLocals = r.u16("число локальных переменных");
        uint16_t localNameCount = r.u16("число имён локальных переменных");
        for (uint16_t j = 0; j < localNameCount; j++) {
            f.localNames.push_back(readString(r, "имя локальной переменной"));
        }
        uint32_t codeLen = r.u32("длина кода функции");
        f.code = r.bytes(codeLen, "код функции");
        p.functions.push_back(std::move(f));
    }

    uint16_t globalNameCount = r.u16("число имён глобальных переменных");
    for (uint16_t i = 0; i < globalNameCount; i++) {
        p.globalNames.push_back(readString(r, "имя глобальной переменной"));
    }

    if (r.left()) throw LoadError("лишние данные после конца программы");
    return p;
}

std::vector<uint8_t> readFileBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw LoadError("не удалось открыть файл: " + path);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)),
                                std::istreambuf_iterator<char>());
}

void writeFileBytes(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw LoadError("не удалось открыть файл для записи: " + path);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<long>(bytes.size()));
    if (!out) throw LoadError("ошибка записи в файл: " + path);
}

std::string readFileText(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw LoadError("не удалось открыть файл: " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

Program loadProgramFromFile(const std::string& path) {
    Program p = parseProgram(readFileBytes(path));
    verifyProgram(p);
    return p;
}

} // namespace mvm
