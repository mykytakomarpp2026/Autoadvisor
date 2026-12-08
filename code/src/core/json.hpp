#pragma once
// Мінімальний JSON-парсер (об'єкти, масиви, рядки, числа як «сирий» текст, true/false/null).
// Числа не перетворюються в double: їх читають через parseScaled() без похибок.
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

namespace aa {

struct Json {
    enum Type { Null, Bool, Num, Str, Arr, Obj } t = Null;
    std::string s;  // рядок, «сирий» текст числа або true/false
    std::vector<Json> a;
    std::vector<std::string> keys;
    std::vector<Json> vals;
    const Json* get(const std::string& k) const {
        for (size_t i = 0; i < keys.size(); ++i)
            if (keys[i] == k) return &vals[i];
        return nullptr;
    }
};

struct JsonParser {
    const std::string& s;
    size_t i = 0;
    int depth = 0;
    std::string err;
    explicit JsonParser(const std::string& text) : s(text) {}

    void ws() {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) ++i;
    }
    bool fail(const std::string& m) {
        if (err.empty()) err = m + " (позиція " + std::to_string(i) + ")";
        return false;
    }
    static void utf8(std::string& o, unsigned cp) {
        if (cp < 0x80) {
            o += (char)cp;
        } else if (cp < 0x800) {
            o += (char)(0xC0 | (cp >> 6));
            o += (char)(0x80 | (cp & 0x3F));
        } else {
            o += (char)(0xE0 | (cp >> 12));
            o += (char)(0x80 | ((cp >> 6) & 0x3F));
            o += (char)(0x80 | (cp & 0x3F));
        }
    }
    bool parseString(std::string& out) {
        ++i;  // "
        while (i < s.size() && s[i] != '"') {
            if (s[i] == '\\') {
                if (++i >= s.size()) return fail("обірваний рядок");
                char e = s[i];
                if (e == 'n') out += '\n';
                else if (e == 't') out += '\t';
                else if (e == 'r') out += '\r';
                else if (e == 'u') {
                    if (i + 4 >= s.size()) return fail("поганий \\u");
                    unsigned cp = (unsigned)std::strtoul(s.substr(i + 1, 4).c_str(), nullptr, 16);
                    utf8(out, cp);
                    i += 4;
                } else out += e;  // \" \\ \/
            } else {
                out += s[i];
            }
            ++i;
        }
        if (i >= s.size()) return fail("рядок без закритих лапок");
        ++i;
        return true;
    }
    bool parseValue(Json& j) {
        ws();
        if (i >= s.size()) return fail("несподіваний кінець");
        if (++depth > 32) return fail("надто глибока вкладеність");
        bool ok = inner(j);
        --depth;
        return ok;
    }
    bool inner(Json& j) {
        char c = s[i];
        if (c == '{') {
            j.t = Json::Obj;
            ++i;
            ws();
            if (i < s.size() && s[i] == '}') {
                ++i;
                return true;
            }
            for (;;) {
                ws();
                if (i >= s.size() || s[i] != '"') return fail("очікувався ключ у лапках");
                std::string k;
                if (!parseString(k)) return false;
                ws();
                if (i >= s.size() || s[i] != ':') return fail("очікувалось ':'");
                ++i;
                Json v;
                if (!parseValue(v)) return false;
                j.keys.push_back(k);
                j.vals.push_back(v);
                ws();
                if (i < s.size() && s[i] == ',') {
                    ++i;
                    continue;
                }
                if (i < s.size() && s[i] == '}') {
                    ++i;
                    return true;
                }
                return fail("очікувалось ',' або '}'");
            }
        }
        if (c == '[') {
            j.t = Json::Arr;
            ++i;
            ws();
            if (i < s.size() && s[i] == ']') {
                ++i;
                return true;
            }
            for (;;) {
                Json v;
                if (!parseValue(v)) return false;
                j.a.push_back(v);
                ws();
                if (i < s.size() && s[i] == ',') {
                    ++i;
                    continue;
                }
                if (i < s.size() && s[i] == ']') {
                    ++i;
                    return true;
                }
                return fail("очікувалось ',' або ']'");
            }
        }
        if (c == '"') {
            j.t = Json::Str;
            return parseString(j.s);
        }
        if (c == '-' || std::isdigit((unsigned char)c)) {
            j.t = Json::Num;
            size_t st = i;
            while (i < s.size() && (std::isdigit((unsigned char)s[i]) || s[i] == '-' || s[i] == '+' || s[i] == '.' || s[i] == 'e' || s[i] == 'E')) ++i;
            j.s = s.substr(st, i - st);
            return true;
        }
        if (s.compare(i, 4, "true") == 0) {
            j.t = Json::Bool;
            j.s = "true";
            i += 4;
            return true;
        }
        if (s.compare(i, 5, "false") == 0) {
            j.t = Json::Bool;
            j.s = "false";
            i += 5;
            return true;
        }
        if (s.compare(i, 4, "null") == 0) {
            i += 4;
            return true;
        }
        return fail("незрозумілий символ");
    }
};

}  // namespace aa
