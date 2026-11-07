#include "loader.h"

#include <fstream>
#include <sstream>

#include "common.h"

namespace mvm {
namespace {

class Reader {
public:
    Reader(const std::vector<uint8_t>& data) : data_(data) {}

    void need(size_t n, const char* what) {
        if (pos_ + n > data_.size()) {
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
        std::string s(reinterpret_cast<const char*>(&data_[pos_]), n);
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
    writeU16(out, program.numLocals);

    writeU32(out, static_cast<uint32_t>(program.constants.size()));
    for (const Constant& c : program.constants) writeI64(out, c.intValue);

    writeU32(out, static_cast<uint32_t>(program.code.size()));
    out.insert(out.end(), program.code.begin(), program.code.end());

    writeU16(out, static_cast<uint16_t>(program.localNames.size()));
    for (const std::string& n : program.localNames) writeString(out, n);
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
    r.u16("флаги");

    Program p;
    p.numGlobals = r.u16("число глобальных переменных");
    p.numLocals = r.u16("число локальных переменных");

    uint32_t constCount = r.u32("размер пула констант");
    p.constants.reserve(constCount);
    for (uint32_t i = 0; i < constCount; i++) {
        p.constants.push_back(Constant::makeInt(r.i64("целая константа")));
    }

    uint32_t codeLen = r.u32("длина кода");
    if (codeLen == 0) throw LoadError("в программе нет кода");
    p.code = r.bytes(codeLen, "код программы");

    uint16_t localNameCount = r.u16("число имён локальных переменных");
    for (uint16_t i = 0; i < localNameCount; i++) {
        p.localNames.push_back(readString(r, "имя локальной переменной"));
    }

    uint16_t globalNameCount = r.u16("число имён глобальных переменных");
    for (uint16_t i = 0; i < globalNameCount; i++) {
        p.globalNames.push_back(readString(r, "имя глобальной переменной"));
    }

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
    return parseProgram(readFileBytes(path));
}

} // namespace mvm
