/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: a small XML reader and writer for the MBS-10 payloads
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "Xml.hh"

#include <cstdlib>
#include <map>

MBSSF_NAMESPACE_START

std::vector<const XmlElement *> XmlElement::childrenNamed(std::string_view ns_uri, std::string_view local_name) const
{
    std::vector<const XmlElement *> out;
    for (const auto &child : children) {
        if (child.ns == ns_uri && child.name == local_name) out.push_back(&child);
    }
    return out;
}

namespace {

class Parser {
public:
    Parser(std::string_view doc, int max_depth) : m_doc(doc), m_maxDepth(max_depth) {}

    std::optional<XmlElement> run(std::string *why)
    {
        m_why = why;
        skipProlog();
        if (m_failed) return std::nullopt;
        std::vector<std::map<std::string, std::string>> scopes;
        scopes.push_back({{"xml", "http://www.w3.org/XML/1998/namespace"}});
        auto root = element(scopes, 1);
        if (!root) return std::nullopt;
        skipMisc();
        if (m_failed) return std::nullopt;
        if (m_pos != m_doc.size()) { error("content after the root element"); return std::nullopt; }
        return root;
    }

private:
    bool eof() const { return m_pos >= m_doc.size(); }
    char peek() const { return eof() ? '\0' : m_doc[m_pos]; }
    bool startsWith(std::string_view s) const { return m_doc.substr(m_pos, s.size()) == s; }
    void error(const char *what)
    {
        if (!m_failed && m_why) *m_why = what;
        m_failed = true;
    }
    void skipSpace() { while (!eof() && (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n')) m_pos++; }

    /** Comments and processing instructions between the elements. */
    void skipMisc()
    {
        for (;;) {
            skipSpace();
            if (startsWith("<!--")) {
                const auto end = m_doc.find("-->", m_pos + 4);
                if (end == std::string_view::npos) { error("a comment that is not closed"); return; }
                m_pos = end + 3;
            } else if (startsWith("<?")) {
                const auto end = m_doc.find("?>", m_pos + 2);
                if (end == std::string_view::npos) { error("a processing instruction that is not closed"); return; }
                m_pos = end + 2;
            } else {
                return;
            }
        }
    }

    void skipProlog()
    {
        skipMisc();
        if (!m_failed && startsWith("<!DOCTYPE")) error("a document type declaration");
    }

    static bool nameChar(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == ':' || (c & 0x80);
    }

    std::string name()
    {
        const std::size_t start = m_pos;
        while (!eof() && nameChar(peek())) m_pos++;
        return std::string(m_doc.substr(start, m_pos - start));
    }

    /** Decode the references in \p raw: the five entities of XML and the character references. */
    std::optional<std::string> decode(std::string_view raw)
    {
        std::string out;
        for (std::size_t i = 0; i < raw.size(); i++) {
            if (raw[i] != '&') { out += raw[i]; continue; }
            const auto semi = raw.find(';', i);
            if (semi == std::string_view::npos) { error("a reference that is not closed"); return std::nullopt; }
            const std::string_view ref = raw.substr(i + 1, semi - i - 1);
            if (ref == "lt") out += '<';
            else if (ref == "gt") out += '>';
            else if (ref == "amp") out += '&';
            else if (ref == "quot") out += '"';
            else if (ref == "apos") out += '\'';
            else if (ref.size() > 1 && ref[0] == '#') {
                const bool hexa = ref[1] == 'x';
                const std::string digits(ref.substr(hexa ? 2 : 1));
                char *end = nullptr;
                const unsigned long cp = digits.empty() ? 0 : std::strtoul(digits.c_str(), &end, hexa ? 16 : 10);
                if (digits.empty() || *end != '\0' || cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) { error("a character reference that is not valid"); return std::nullopt; }
                appendUtf8(out, static_cast<std::uint32_t>(cp));
            } else {
                error("an entity that is not one of the five of XML");
                return std::nullopt;
            }
            i = semi;
        }
        return out;
    }

    static void appendUtf8(std::string &out, std::uint32_t cp)
    {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xC0 | cp >> 6); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += static_cast<char>(0xE0 | cp >> 12); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
        else { out += static_cast<char>(0xF0 | cp >> 18); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    }

    static std::string resolve(const std::vector<std::map<std::string, std::string>> &scopes, const std::string &prefix, bool is_attribute)
    {
        if (prefix.empty() && is_attribute) return std::string();
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto found = it->find(prefix);
            if (found != it->end()) return found->second;
        }
        return std::string();
    }

    std::optional<XmlElement> element(std::vector<std::map<std::string, std::string>> &scopes, int depth)
    {
        if (depth > m_maxDepth) { error("elements nested too deep"); return std::nullopt; }
        if (peek() != '<') { error("an element was expected"); return std::nullopt; }
        m_pos++;
        const std::string qname = name();
        if (qname.empty()) { error("an element without a name"); return std::nullopt; }

        std::map<std::string, std::string> declared;
        for (;;) {
            skipSpace();
            if (eof()) { error("an element that is not closed"); return std::nullopt; }
            if (peek() == '>' || startsWith("/>")) break;
            const std::string attr = name();
            if (attr.empty()) { error("an attribute that is not valid"); return std::nullopt; }
            skipSpace();
            if (peek() != '=') { error("an attribute without a value"); return std::nullopt; }
            m_pos++;
            skipSpace();
            const char quote = peek();
            if (quote != '"' && quote != '\'') { error("an attribute value without quotes"); return std::nullopt; }
            const auto end = m_doc.find(quote, m_pos + 1);
            if (end == std::string_view::npos) { error("an attribute value that is not closed"); return std::nullopt; }
            const auto value = decode(m_doc.substr(m_pos + 1, end - m_pos - 1));
            if (!value) return std::nullopt;
            m_pos = end + 1;
            if (attr == "xmlns") declared[""] = *value;
            else if (attr.rfind("xmlns:", 0) == 0) declared[attr.substr(6)] = *value;
        }
        scopes.push_back(declared);

        XmlElement el;
        const auto colon = qname.find(':');
        el.name = colon == std::string::npos ? qname : qname.substr(colon + 1);
        el.ns = resolve(scopes, colon == std::string::npos ? std::string() : qname.substr(0, colon), false);

        if (startsWith("/>")) {
            m_pos += 2;
            scopes.pop_back();
            return el;
        }
        m_pos++;   // '>'

        for (;;) {
            if (eof()) { error("an element that is not closed"); return std::nullopt; }
            if (startsWith("</")) {
                m_pos += 2;
                const std::string closing = name();
                skipSpace();
                if (closing != qname || peek() != '>') { error("an end tag that does not match"); return std::nullopt; }
                m_pos++;
                break;
            }
            if (startsWith("<!--") || startsWith("<?")) {
                skipMisc();
                if (m_failed) return std::nullopt;
                continue;
            }
            if (startsWith("<![CDATA[")) {
                const auto end = m_doc.find("]]>", m_pos + 9);
                if (end == std::string_view::npos) { error("a CDATA section that is not closed"); return std::nullopt; }
                el.text += std::string(m_doc.substr(m_pos + 9, end - m_pos - 9));
                m_pos = end + 3;
                continue;
            }
            if (startsWith("<!")) { error("a declaration inside an element"); return std::nullopt; }
            if (peek() == '<') {
                auto child = element(scopes, depth + 1);
                if (!child) return std::nullopt;
                el.children.push_back(std::move(*child));
                continue;
            }
            const auto next = m_doc.find('<', m_pos);
            const std::size_t end = next == std::string_view::npos ? m_doc.size() : next;
            const auto text = decode(m_doc.substr(m_pos, end - m_pos));
            if (!text) return std::nullopt;
            el.text += *text;
            m_pos = end;
        }
        scopes.pop_back();
        return el;
    }

    std::string_view m_doc;
    int m_maxDepth;
    std::size_t m_pos = 0;
    bool m_failed = false;
    std::string *m_why = nullptr;
};

}  // namespace

std::optional<XmlElement> parseXml(std::string_view document, std::string *why, std::size_t max_size, int max_depth)
{
    if (document.size() > max_size) {
        if (why) *why = "a document that is too large";
        return std::nullopt;
    }
    /* A byte order mark is allowed in front of the document. */
    if (document.substr(0, 3) == "\xEF\xBB\xBF") document.remove_prefix(3);
    Parser parser(document, max_depth);
    return parser.run(why);
}

std::string xmlEscape(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out += c;
        }
    }
    return out;
}

MBSSF_NAMESPACE_STOP
