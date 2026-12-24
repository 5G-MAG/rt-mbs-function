/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: a small JSON reader for the bodies of the BSF and AAnF service operations
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "Json.hh"

#include <cstdlib>

MBSSF_NAMESPACE_START

namespace {

class Reader {
public:
    explicit Reader(std::string_view text) : m_text(text) {}

    std::optional<JsonValue> run(std::string *why)
    {
        m_why = why;
        if (m_text.size() > (1u << 20)) return fail("the text is too long");
        skip();
        auto value = parseValue(0);
        if (!value) return std::nullopt;
        skip();
        if (m_pos != m_text.size()) return fail("something follows the value");
        return value;
    }

private:
    std::optional<JsonValue> fail(const char *what)
    {
        if (m_why) *m_why = what;
        return std::nullopt;
    }
    void skip()
    {
        while (m_pos < m_text.size() && (m_text[m_pos] == ' ' || m_text[m_pos] == '\t' || m_text[m_pos] == '\r' || m_text[m_pos] == '\n')) m_pos++;
    }
    bool take(char c)
    {
        if (m_pos < m_text.size() && m_text[m_pos] == c) {
            m_pos++;
            return true;
        }
        return false;
    }
    bool word(std::string_view w)
    {
        if (m_text.substr(m_pos, w.size()) == w) {
            m_pos += w.size();
            return true;
        }
        return false;
    }

    std::optional<JsonValue> parseValue(int depth)
    {
        if (depth > 32) return fail("nesting is too deep");
        if (m_pos >= m_text.size()) return fail("the text ends early");
        JsonValue v;
        const char c = m_text[m_pos];
        if (c == '{') {
            m_pos++;
            v.type = JsonValue::Type::Object;
            skip();
            if (take('}')) return v;
            while (true) {
                skip();
                auto key = parseString();
                if (!key) return std::nullopt;
                skip();
                if (!take(':')) return fail("a colon is expected");
                skip();
                auto member = parseValue(depth + 1);
                if (!member) return std::nullopt;
                v.object[*key] = std::move(*member);
                skip();
                if (take(',')) continue;
                if (take('}')) return v;
                return fail("a comma or a closing brace is expected");
            }
        }
        if (c == '[') {
            m_pos++;
            v.type = JsonValue::Type::Array;
            skip();
            if (take(']')) return v;
            while (true) {
                skip();
                auto item = parseValue(depth + 1);
                if (!item) return std::nullopt;
                v.array.push_back(std::move(*item));
                skip();
                if (take(',')) continue;
                if (take(']')) return v;
                return fail("a comma or a closing bracket is expected");
            }
        }
        if (c == '"') {
            auto s = parseString();
            if (!s) return std::nullopt;
            v.type = JsonValue::Type::String;
            v.string = std::move(*s);
            return v;
        }
        if (word("true")) {
            v.type = JsonValue::Type::Bool;
            v.boolean = true;
            return v;
        }
        if (word("false")) {
            v.type = JsonValue::Type::Bool;
            return v;
        }
        if (word("null")) return v;
        if (c == '-' || (c >= '0' && c <= '9')) {
            const std::size_t start = m_pos;
            if (m_text[m_pos] == '-') m_pos++;
            while (m_pos < m_text.size() && ((m_text[m_pos] >= '0' && m_text[m_pos] <= '9') || m_text[m_pos] == '.' || m_text[m_pos] == 'e' || m_text[m_pos] == 'E' ||
                                             m_text[m_pos] == '+' || m_text[m_pos] == '-')) {
                m_pos++;
            }
            const std::string number(m_text.substr(start, m_pos - start));
            char *end = nullptr;
            v.number = std::strtod(number.c_str(), &end);
            if (number.empty() || number == "-" || end != number.c_str() + number.size()) return fail("a number is malformed");
            v.type = JsonValue::Type::Number;
            return v;
        }
        return fail("a value is expected");
    }

    static void appendUtf8(std::string &out, unsigned cp)
    {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    std::optional<unsigned> hex4()
    {
        if (m_pos + 4 > m_text.size()) return std::nullopt;
        unsigned v = 0;
        for (int i = 0; i < 4; i++) {
            const char c = m_text[m_pos++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
            else return std::nullopt;
        }
        return v;
    }

    std::optional<std::string> parseString()
    {
        if (!take('"')) {
            fail("a string is expected");
            return std::nullopt;
        }
        std::string out;
        while (m_pos < m_text.size()) {
            const unsigned char c = static_cast<unsigned char>(m_text[m_pos++]);
            if (c == '"') return out;
            if (c < 0x20) break;
            if (c != '\\') {
                out += static_cast<char>(c);
                continue;
            }
            if (m_pos >= m_text.size()) break;
            const char e = m_text[m_pos++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                auto cp = hex4();
                if (!cp) {
                    fail("a \\u escape is malformed");
                    return std::nullopt;
                }
                unsigned code = *cp;
                if (code >= 0xDC00 && code <= 0xDFFF) {
                    fail("a surrogate pair is malformed");
                    return std::nullopt;
                }
                if (code >= 0xD800 && code < 0xDC00) {
                    if (m_pos + 1 < m_text.size() && m_text[m_pos] == '\\' && m_text[m_pos + 1] == 'u') {
                        m_pos += 2;
                        auto low = hex4();
                        if (!low || *low < 0xDC00 || *low > 0xDFFF) {
                            fail("a surrogate pair is malformed");
                            return std::nullopt;
                        }
                        code = 0x10000 + ((code - 0xD800) << 10) + (*low - 0xDC00);
                    } else {
                        fail("a surrogate pair is malformed");
                        return std::nullopt;
                    }
                }
                appendUtf8(out, code);
                break;
            }
            default:
                fail("an escape is not known");
                return std::nullopt;
            }
        }
        fail("a string is not closed");
        return std::nullopt;
    }

    std::string_view m_text;
    std::size_t m_pos = 0;
    std::string *m_why = nullptr;
};

} // namespace

std::optional<JsonValue> parseJson(std::string_view text, std::string *why)
{
    return Reader(text).run(why);
}

std::string jsonQuote(std::string_view text)
{
    std::string out = "\"";
    for (const unsigned char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                static const char digits[] = "0123456789abcdef";
                out += "\\u00";
                out += digits[c >> 4];
                out += digits[c & 0xF];
            } else {
                out += static_cast<char>(c);
            }
        }
    }
    return out + "\"";
}

MBSSF_NAMESPACE_STOP
