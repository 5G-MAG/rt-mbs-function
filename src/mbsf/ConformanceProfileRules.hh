#ifndef _MBS_F_CONFORMANCE_PROFILE_RULES_HH_
#define _MBS_F_CONFORMANCE_PROFILE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the conformance profiles of a Distribution Session
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the “License”).  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an “AS IS” BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <algorithm>
#include <cctype>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <strings.h>

#include "common.hh"

MBSF_NAMESPACE_START

/** The conformance profiles that a Distribution Session Description states (TS 26.517 clause 5.2.4), and the Baseline profile that stands for a description
 * which states none.
 *
 * Pure functions, so the rules can be exercised without a live Open5GS. The discovery of User Service Descriptions by profile applies them.
 */
namespace conformanceprofile {

/** The URI of the Baseline MBS Distribution Session Profile.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause C.2.
 */
inline const std::string &baseline()
{
    static const std::string uri("urn:3GPP:26517:17:baseline");
    return uri;
}

inline std::optional<std::string> canonical(const std::string &identifier);

/** Whether a Distribution Session Description whose conformanceProfiles are @p profiles conforms to the profile @p wanted: it conforms to every profile that it
 * lists, and a description that lists none (the property absent, or an empty list) conforms to the Baseline profile.
 *
 * @p Profiles is the optional list of optional URIs that the generated model gives, or any other container of them.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.4.
 */
template <typename Profiles>
inline bool conforms(const Profiles &profiles, const std::string &wanted)
{
    /* A client may ask in the percent-encoded form of the profiles* parameter, which names the same profile. */
    const std::string asked = canonical(wanted).value_or(wanted);
    if (!profiles.has_value() || profiles.value().empty()) return asked == baseline();
    for (const auto &profile : profiles.value()) {
        if (profile.has_value() && profile.value() == asked) return true;
    }
    return false;
}

/** The term identifiers of conformance profiles (TS 26.517 clause 12.2) as the MBSF accepts and gives them: a URN (RFC 8141) or a URL (RFC 3986), written in the productions of
 * clause 4.5 of RFC 6381. The productions are the ones of the profiles parameter without its name and without the enclosing double quotes, that is unencodedv (one or more
 * id-simple, whose characters are the token characters of RFC 2045: a colon, a slash or an equals sign are none) or encodedv (the extended form of RFC 2231: a charset and a
 * language, both optional, between two apostrophes, then one or more id-encoded, whose characters are the attribute characters or a percent-encoded octet, and whose
 * dot-separated elements are not empty).
 *
 * A URN has colons and a URL has colons and slashes, so neither is an unencodedv as it stands: it is carried in its encodedv form, the identifier with the characters that
 * are not attribute characters percent-encoded (percentEncode()), as the query parameter of the discovery of User Service Descriptions carries it (TS 26.517 table 9.2.2-2:
 * with appropriate URL encoding applied). validTermIdentifier() accepts the identifier whose URI is a URN or a URL and whose encoded form is an encodedv.
 */
namespace detail {

inline bool isAlpha(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
inline bool isDigit(unsigned char c) { return c >= '0' && c <= '9'; }
inline bool isHex(unsigned char c) { return isDigit(c) || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'); }

/** The tspecials of RFC 2045, which are not token characters and not attribute characters. */
inline bool isTspecial(unsigned char c)
{
    return c != 0 && std::strchr("()<>@,;:\\\"/[]?=", c) != nullptr;
}

/** A token character of RFC 2045: any US-ASCII character except space, the control characters and the tspecials. */
inline bool isTokenChar(unsigned char c) { return c > 0x20 && c < 0x7F && !isTspecial(c); }

/** An attribute character of RFC 2231: a token character that is not an asterisk, an apostrophe or a percent sign. */
inline bool isAttributeChar(unsigned char c) { return isTokenChar(c) && c != '*' && c != '\'' && c != '%'; }

/** A percent-encoded octet of RFC 2231 (ext-octet) at @p at: a percent sign and two hexadecimal digits in digits or capitals. */
inline bool isExtOctetAt(const std::string &text, std::string::size_type at)
{
    auto upper_hex = [](unsigned char c) { return isDigit(c) || (c >= 'A' && c <= 'F'); };
    return at + 2 < text.size() && text[at] == '%' && upper_hex(text[at + 1]) && upper_hex(text[at + 2]);
}

/** id-simple: element, which is one or more token characters. */
inline bool isIdSimple(const std::string &text)
{
    if (text.empty()) return false;
    for (unsigned char c : text) if (!isTokenChar(c)) return false;
    return true;
}

/** id-encoded: encoded-elm and then any number of a dot and another encoded-elm, each element one or more attribute characters or percent-encoded octets. */
inline bool isIdEncoded(const std::string &text)
{
    bool element_has_octet = false;
    for (std::string::size_type i = 0; i < text.size(); i++) {
        const unsigned char c = text[i];
        if (c == '.') {
            if (!element_has_octet) return false;
            element_has_octet = false;
        } else if (c == '%') {
            if (!isExtOctetAt(text, i)) return false;
            i += 2;
            element_has_octet = true;
        } else if (isAttributeChar(c)) {
            element_has_octet = true;
        } else {
            return false;
        }
    }
    return element_has_octet;
}

inline std::vector<std::string> splitOn(const std::string &text, char separator)
{
    std::vector<std::string> parts;
    std::string::size_type begin = 0;
    for (;;) {
        const auto at = text.find(separator, begin);
        if (at == std::string::npos) { parts.push_back(text.substr(begin)); break; }
        parts.push_back(text.substr(begin, at - begin));
        begin = at + 1;
    }
    return parts;
}

/** The number of characters of the pchar of RFC 3986 (and RFC 8141) at @p at (a percent-encoded octet takes three), or none. */
inline std::optional<std::string::size_type> pcharLength(const std::string &text, std::string::size_type at)
{
    if (at >= text.size()) return std::nullopt;
    const unsigned char c = text[at];
    if (isAlpha(c) || isDigit(c) || (c != 0 && std::strchr("-._~!$&'()*+,;=:@", c))) return 1;
    if (c == '%' && at + 2 < text.size() && isHex(text[at + 1]) && isHex(text[at + 2])) return 3;
    return std::nullopt;
}

/** Whether @p text is made of pchar and the characters in @p extra only, and is not empty when @p non_empty. */
inline bool onlyPchar(const std::string &text, const char *extra, bool non_empty)
{
    if (non_empty && text.empty()) return false;
    for (std::string::size_type i = 0; i < text.size();) {
        if (const auto length = pcharLength(text, i)) { i += *length; continue; }
        if (text[i] != '\0' && std::strchr(extra, text[i])) { i++; continue; }
        return false;
    }
    return true;
}

} // namespace detail

/** unencodedv without the enclosing double quotes: one id-simple, or several separated by commas. */
inline bool unencodedv(const std::string &text)
{
    for (const auto &part : detail::splitOn(text, ',')) if (!detail::isIdSimple(part)) return false;
    return true;
}

/** encodedv without the enclosing double quotes: an optional charset, an apostrophe, an optional language, an apostrophe, and one id-encoded or several separated by commas. */
inline bool encodedv(const std::string &text)
{
    const auto first = text.find('\'');
    if (first == std::string::npos) return false;
    const auto second = text.find('\'', first + 1);
    if (second == std::string::npos) return false;
    for (unsigned char c : text.substr(0, first)) if (!detail::isAttributeChar(c)) return false;
    for (unsigned char c : text.substr(first + 1, second - first - 1)) if (!detail::isAttributeChar(c)) return false;
    for (const auto &part : detail::splitOn(text.substr(second + 1), ',')) if (!detail::isIdEncoded(part)) return false;
    return true;
}

/** The form of an identifier in which an encodedv carries it: the empty charset and language, and the identifier with the characters that are not attribute characters
 * percent-encoded, each octet as a percent sign and two hexadecimal digits in capitals. */
inline std::string percentEncode(const std::string &identifier)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string encoded("''");
    for (unsigned char c : identifier) {
        if (detail::isAttributeChar(c)) {
            encoded += static_cast<char>(c);
        } else {
            encoded += '%';
            encoded += hex[c >> 4];
            encoded += hex[c & 0x0F];
        }
    }
    return encoded;
}

/** A URN of RFC 8141: urn, a colon, the namespace identifier (two to 32 letters, digits and hyphens, not starting or ending with a hyphen), a colon and the namespace
 * specific string, then the optional r-component after a question mark and a plus sign, the optional q-component after a question mark and an equals sign, and the optional
 * f-component after a number sign. The word urn and the namespace identifier are case-insensitive. */
inline bool isUrn(const std::string &text)
{
    if (text.size() < 4 || strncasecmp(text.c_str(), "urn:", 4) != 0) return false;
    const auto nid_end = text.find(':', 4);
    if (nid_end == std::string::npos) return false;
    const std::string nid = text.substr(4, nid_end - 4);
    if (nid.size() < 2 || nid.size() > 32) return false;
    for (std::string::size_type i = 0; i < nid.size(); i++) {
        const unsigned char c = nid[i];
        const bool alphanumeric = detail::isAlpha(c) || detail::isDigit(c);
        if (!(alphanumeric || (c == '-' && i != 0 && i + 1 != nid.size()))) return false;
    }
    std::string rest = text.substr(nid_end + 1);
    if (const auto hash = rest.find('#'); hash != std::string::npos) {
        if (!detail::onlyPchar(rest.substr(hash + 1), "/?", false)) return false;
        rest.erase(hash);
    }
    std::string components;
    if (const auto question = rest.find('?'); question != std::string::npos) {
        components = rest.substr(question);
        rest.erase(question);
    }
    /* The namespace specific string starts with a pchar and goes on with pchar and slashes. */
    if (!detail::onlyPchar(rest, "/", true) || rest[0] == '/') return false;
    if (components.empty()) return true;
    /* ?+ r-component, then ?= q-component, each at most once and in that order, each starting with a pchar. */
    std::string r_component, q_component;
    bool has_r = false, has_q = false;
    if (components.compare(0, 2, "?+") == 0) {
        has_r = true;
        const auto q = components.find("?=", 2);
        r_component = components.substr(2, q == std::string::npos ? std::string::npos : q - 2);
        if (q != std::string::npos) { has_q = true; q_component = components.substr(q + 2); }
    } else if (components.compare(0, 2, "?=") == 0) {
        has_q = true;
        q_component = components.substr(2);
    } else {
        return false;
    }
    for (const auto &[present, component] : {std::pair<bool, std::string>(has_r, r_component), std::pair<bool, std::string>(has_q, q_component)}) {
        if (!present) continue;
        if (!detail::onlyPchar(component, "/?", true) || !detail::pcharLength(component, 0)) return false;
    }
    return true;
}

/** A URI of RFC 3986 with a scheme: the scheme (a letter, then letters, digits, plus signs, hyphens and dots), a colon and the rest, made of the characters that the RFC
 * allows in a URI (unreserved, reserved, percent-encoded octets) with at most one number sign, and a host after the double slash of an http or https URL. */
inline bool isUri(const std::string &text)
{
    const auto colon = text.find(':');
    if (colon == std::string::npos || colon == 0 || !detail::isAlpha(text[0])) return false;
    for (std::string::size_type i = 1; i < colon; i++) {
        const unsigned char c = text[i];
        if (!(detail::isAlpha(c) || detail::isDigit(c) || c == '+' || c == '-' || c == '.')) return false;
    }
    const std::string rest = text.substr(colon + 1);
    if (rest.empty()) return false;
    if (std::count(rest.begin(), rest.end(), '#') > 1) return false;
    if (!detail::onlyPchar(rest, "/?#[]", false)) return false;
    std::string scheme = text.substr(0, colon);
    std::transform(scheme.begin(), scheme.end(), scheme.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if ((scheme == "http" || scheme == "https") && (rest.compare(0, 2, "//") != 0 || rest.size() < 3 || rest[2] == '/' || rest[2] == '?' || rest[2] == '#')) return false;
    return true;
}

/** A URL: a URI of RFC 3986 that is not a URN. */
inline bool isUrl(const std::string &text)
{
    return isUri(text) && strncasecmp(text.c_str(), "urn:", 4) != 0;
}

/** Whether the URL contains a date specifier in the form YYYY-MM (a month from 01 to 12), which it should. */
inline bool hasDateSpecifier(const std::string &url)
{
    for (std::string::size_type i = 0; i + 7 <= url.size(); i++) {
        if (!detail::isDigit(url[i]) || !detail::isDigit(url[i + 1]) || !detail::isDigit(url[i + 2]) || !detail::isDigit(url[i + 3]) || url[i + 4] != '-' ||
                !detail::isDigit(url[i + 5]) || !detail::isDigit(url[i + 6])) continue;
        const int month = (url[i + 5] - '0') * 10 + (url[i + 6] - '0');
        const bool before_digit = i > 0 && detail::isDigit(url[i - 1]);
        const bool after_digit = i + 7 < url.size() && detail::isDigit(url[i + 7]);
        if (month >= 1 && month <= 12 && !before_digit && !after_digit) return true;
    }
    return false;
}

/** The identifier that an encodedv carries: the percent-encoded octets decoded, for an encodedv of one identifier with the empty charset or UTF-8 (the language is not
 * used); nothing for any other text. */
inline std::optional<std::string> fromEncodedv(const std::string &text)
{
    if (!encodedv(text) || text.find(',') != std::string::npos) return std::nullopt;
    const auto first = text.find('\'');
    const auto second = text.find('\'', first + 1);
    const std::string charset = text.substr(0, first);
    if (!charset.empty() && strcasecmp(charset.c_str(), "UTF-8") != 0) return std::nullopt;
    std::string decoded;
    for (std::string::size_type i = second + 1; i < text.size(); i++) {
        if (text[i] == '%') {
            decoded += static_cast<char>(std::stoi(text.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            decoded += text[i];
        }
    }
    return decoded;
}

/** The identifier of a term as a URN or a URL, from the identifier as it is given in either form: as the URN or the URL itself (urn:3GPP:26517:17:baseline), or in the
 * percent-encoded form of the profiles* parameter, the encodedv (''urn%3A3GPP%3A26517%3A17%3Abaseline). Nothing when it is neither, or the identifier is not a URN or a URL
 * that can be written as an encodedv.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 12.2. */
inline std::optional<std::string> canonical(const std::string &identifier)
{
    auto valid_raw = [](const std::string &raw) {
        if (!isUrn(raw) && !isUrl(raw)) return false;
        return unencodedv(raw) || encodedv(percentEncode(raw));
    };
    if (valid_raw(identifier)) return identifier;
    const auto decoded = fromEncodedv(identifier);
    if (decoded && valid_raw(*decoded)) return decoded;
    return std::nullopt;
}

/** Whether @p identifier is a term identifier that a conformance profile may have: a URN (RFC 8141) or a URL (RFC 3986) that is carried as an encodedv (RFC 6381), given as it
 * is or in its percent-encoded form. The identifiers that the present document defines are URNs and the external ones are URNs or URLs, so the same test serves both.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 12.2. */
inline bool validTermIdentifier(const std::string &identifier)
{
    return canonical(identifier).has_value();
}

/** The conformance profiles that the MBSF lists for a Distribution Session: those configured that are term identifiers, as URNs or URLs, in the order given and without repeats. */
inline std::vector<std::string> listed(const std::vector<std::string> &configured)
{
    std::vector<std::string> profiles;
    for (const auto &configured_profile : configured) {
        const auto profile = canonical(configured_profile);
        if (!profile) continue;
        if (std::find(profiles.begin(), profiles.end(), *profile) == profiles.end()) profiles.push_back(*profile);
    }
    return profiles;
}

} // namespace conformanceprofile

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_CONFORMANCE_PROFILE_RULES_HH_ */
