// tiger.cpp — минимальная реализация класса tiger с поддержкой маппинга
// Работает с существующим tiger.h, не требует его правки.

#include "tiger.h"

#include <unordered_map>
#include <string>
#include <fstream>
#include <sstream>
#include <vector>
#include <cctype>

// Если у вас есть TTree из ROOT в заголовке, этот include не обязателен здесь,
// но пусть остаётся для совместимости сигнатуры конструктора.
#include <TTree.h>

namespace {
// Простой загрузчик (TID, CH) -> DET_ID
struct Mapping {
    std::unordered_map<unsigned int, unsigned int> tidch_to_det;

    static bool is_comment(const std::string& s) {
        size_t i = 0;
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        if (i >= s.size()) return true;
        if (s[i] == '#') return true;
        if (i + 1 < s.size() && s[i] == '/' && s[i+1] == '/') return true;
        return false;
    }

    static void tokenize(const std::string& line, std::vector<std::string>& out) {
        out.clear();
        std::string tok;
        for (char c : line) {
            if (c == ',' || c == ';' || std::isspace(static_cast<unsigned char>(c))) {
                if (!tok.empty()) { out.push_back(tok); tok.clear(); }
            } else {
                tok.push_back(c);
            }
        }
        if (!tok.empty()) out.push_back(tok);
    }

    bool load(const char* path) {
        tidch_to_det.clear();
        std::ifstream fin(path);
        if (!fin) return false;

        std::string line;
        std::vector<std::string> fields;
        while (std::getline(fin, line)) {
            if (is_comment(line)) continue;
            tokenize(line, fields);
            if (fields.size() < 3) continue;

            long long tid=-1, ch=-1, det=-1;
            try {
                tid = std::stoll(fields[0]);
                ch  = std::stoll(fields[1]);
                det = std::stoll(fields[2]);
            } catch (...) { continue; }

            if (tid < 0 || tid > 255 || ch < 0 || ch > 255 || det < 0 || det > 255) continue;

            unsigned int key = (static_cast<unsigned int>(tid) << 8) |
                               static_cast<unsigned int>(ch & 0xFFu);
            tidch_to_det[key] = static_cast<unsigned int>(det);
        }
        return !tidch_to_det.empty();
    }

    bool find(unsigned char tid, unsigned short ch, unsigned int* MM /*size>=1*/) const {
        unsigned int key = (static_cast<unsigned int>(tid) << 8) |
                           static_cast<unsigned int>(ch & 0xFFu);
        auto it = tidch_to_det.find(key);
        if (it == tidch_to_det.end()) return false;
        if (MM) MM[0] = it->second; // DET_ID
        return true;
    }
};

// Один общий инстанс на процесс — достаточно для ваших задач
Mapping& mapping() {
    static Mapping m;
    return m;
}
} // anonymous namespace

// ------------------------- Реализация методов tiger ---------------------------------

tiger::tiger(int /*grid*/, TTree* /*tree*/, const char* fn) {
    // Если конструктору дали путь к маппингу — загрузим сразу.
    if (fn && *fn) {
        mapping().load(fn);
    }
}

tiger::~tiger() = default;

bool tiger::GetMMTigerMapping(const char* path) {
    if (!path || !*path) return false;
    return mapping().load(path);
}

bool tiger::FindMMinforFromMap(unsigned char tid, unsigned short ch, unsigned int* MM) {
    return mapping().find(tid, ch, MM);
}
