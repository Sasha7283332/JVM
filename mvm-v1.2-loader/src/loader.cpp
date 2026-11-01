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

    std::vector<uint8_t> bytes(size_t n, const char* what) {
        need(n, what);
        std::vector<uint8_t> v(data_.begin() + static_cast<long>(pos_),
                               data_.begin() + static_cast<long>(pos_ + n));
        pos_ += n;
        return v;
    }

private:
    const std::vector<uint8_t>& data_;
    size_t pos_ = 0;
};

} // namespace

std::vector<uint8_t> serializeProgram(const Program& program) {
    std::vector<uint8_t> out;
    for (uint8_t b : kMagic) out.push_back(b);
    writeU16(out, kFormatVersion);
    writeU16(out, 0);  // флаги, зарезервировано

    writeU32(out, static_cast<uint32_t>(program.code.size()));
    out.insert(out.end(), program.code.begin(), program.code.end());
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
    uint32_t codeLen = r.u32("длина кода");
    if (codeLen == 0) throw LoadError("в программе нет кода");
    p.code = r.bytes(codeLen, "код программы");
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
