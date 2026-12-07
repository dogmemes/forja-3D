// Forja 3D — ver json.h
#include "json.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

const Json& Json::operator[](const std::string& k) const {
    static Json nul;
    if (type != OBJ) return nul;
    for (auto& p : o) if (p.first == k) return p.second;
    return nul;
}

Json& Json::operator[](const std::string& k) {
    if (type != OBJ) { type = OBJ; o.clear(); }
    for (auto& p : o) if (p.first == k) return p.second;
    o.emplace_back(k, Json());
    return o.back().second;
}

namespace {
struct Parser {
    const std::string& t;
    size_t i = 0;
    bool ok = true;
    void ws() { while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) i++; }
    void utf8(std::string& out, unsigned c) {
        if (c < 0x80) out += (char)c;
        else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 63)); out += (char)(0x80 | (c & 63)); }
        else { out += (char)(0xF0 | (c >> 18)); out += (char)(0x80 | ((c >> 12) & 63)); out += (char)(0x80 | ((c >> 6) & 63)); out += (char)(0x80 | (c & 63)); }
    }
    std::string string() {
        std::string out;
        i++;   // "
        while (i < t.size() && t[i] != '"') {
            char c = t[i++];
            if (c != '\\') { out += c; continue; }
            if (i >= t.size()) break;
            char e = t[i++];
            switch (e) {
                case 'n': out += '\n'; break; case 't': out += '\t'; break; case 'r': out += '\r'; break;
                case 'b': out += '\b'; break; case 'f': out += '\f'; break;
                case 'u': {
                    unsigned c1 = (unsigned)strtoul(t.substr(i, 4).c_str(), nullptr, 16); i += 4;
                    if (c1 >= 0xD800 && c1 < 0xDC00 && i + 6 <= t.size() && t[i] == '\\' && t[i + 1] == 'u') {
                        unsigned c2 = (unsigned)strtoul(t.substr(i + 2, 4).c_str(), nullptr, 16); i += 6;
                        c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                    }
                    utf8(out, c1);
                    break;
                }
                default: out += e;
            }
        }
        i++;
        return out;
    }
    Json value() {
        ws();
        if (i >= t.size()) { ok = false; return Json(); }
        char c = t[i];
        if (c == '{') {
            Json j = Json::object(); i++; ws();
            if (i < t.size() && t[i] == '}') { i++; return j; }
            while (ok && i < t.size()) {
                ws();
                if (t[i] != '"') { ok = false; break; }
                std::string k = string(); ws();
                if (i >= t.size() || t[i] != ':') { ok = false; break; }
                i++;
                j.o.emplace_back(k, value()); ws();
                if (i < t.size() && t[i] == ',') { i++; continue; }
                if (i < t.size() && t[i] == '}') { i++; break; }
                ok = false;
            }
            return j;
        }
        if (c == '[') {
            Json j = Json::array(); i++; ws();
            if (i < t.size() && t[i] == ']') { i++; return j; }
            while (ok && i < t.size()) {
                j.a.push_back(value()); ws();
                if (i < t.size() && t[i] == ',') { i++; continue; }
                if (i < t.size() && t[i] == ']') { i++; break; }
                ok = false;
            }
            return j;
        }
        if (c == '"') return Json(string());
        if (t.compare(i, 4, "true") == 0) { i += 4; return Json(true); }
        if (t.compare(i, 5, "false") == 0) { i += 5; return Json(false); }
        if (t.compare(i, 4, "null") == 0) { i += 4; return Json(); }
        char* end = nullptr;
        double d = strtod(t.c_str() + i, &end);
        if (end == t.c_str() + i) { ok = false; return Json(); }
        i = end - t.c_str();
        return Json(d);
    }
};

void esc(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break; case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break; case '\r': out += "\\r"; break; case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); out += b; }
                else out += (char)c;
        }
    }
    out += '"';
}

void dumpTo(const Json& j, std::string& out, int indent, int depth) {
    auto nl = [&](int d) { if (indent >= 0) { out += '\n'; out.append((size_t)(indent * d), ' '); } };
    switch (j.type) {
        case Json::NUL: out += "null"; break;
        case Json::BOOL: out += j.b ? "true" : "false"; break;
        case Json::NUM: {
            char b[40];
            if (std::isfinite(j.n) && j.n == std::floor(j.n) && std::fabs(j.n) < 1e15) snprintf(b, sizeof b, "%.0f", j.n);
            else snprintf(b, sizeof b, "%.9g", std::isfinite(j.n) ? j.n : 0.0);
            out += b;
            break;
        }
        case Json::STR: esc(out, j.s); break;
        case Json::ARR: {
            out += '[';
            for (size_t k = 0; k < j.a.size(); k++) { if (k) out += ','; nl(depth + 1); dumpTo(j.a[k], out, indent, depth + 1); }
            if (!j.a.empty()) nl(depth);
            out += ']';
            break;
        }
        case Json::OBJ: {
            out += '{';
            for (size_t k = 0; k < j.o.size(); k++) {
                if (k) out += ',';
                nl(depth + 1);
                esc(out, j.o[k].first);
                out += indent >= 0 ? ": " : ":";
                dumpTo(j.o[k].second, out, indent, depth + 1);
            }
            if (!j.o.empty()) nl(depth);
            out += '}';
            break;
        }
    }
}
}

Json Json::parse(const std::string& text, bool* ok) {
    Parser p{text};
    Json j = p.value();
    if (ok) *ok = p.ok;
    return j;
}

std::string Json::dump(int indent) const {
    std::string out;
    dumpTo(*this, out, indent, 0);
    return out;
}
