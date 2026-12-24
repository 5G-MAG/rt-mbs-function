/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: HTTP Digest authentication of the UE with the bootstrapped security association
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "Digest.hh"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "Crypto.hh"

MBSSF_NAMESPACE_START

namespace digest {

namespace {

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string hashHex(Algorithm algorithm, std::string_view data)
{
    const crypto::ByteView in = crypto::view(data);
    return crypto::toHex(algorithm == Algorithm::SHA256 ? crypto::sha256(in) : crypto::md5(in));
}

std::optional<Algorithm> algorithmOf(const std::string &token)
{
    /* RFC 7616 clause 3.3 names the algorithms MD5 and SHA-256. TS 24.109 annex B writes the second one SHA2-256, and a client that follows the
       annex sends that. The -sess variants need a stored H(A1) and are not offered. */
    const std::string t = lower(token);
    if (t.empty() || t == "md5") return Algorithm::MD5;
    if (t == "sha-256" || t == "sha2-256") return Algorithm::SHA256;
    return std::nullopt;
}

std::uint32_t parseNc(const std::string &nc, bool &ok)
{
    ok = false;
    if (nc.size() != 8) return 0;
    char *end = nullptr;
    const unsigned long v = std::strtoul(nc.c_str(), &end, 16);
    if (*end != '\0') return 0;
    ok = true;
    return static_cast<std::uint32_t>(v);
}

/** The request target with its percent-encoded octets decoded, so that the uri of a client that encoded a space and the target as a server rebuilt it compare. */
std::string percentDecoded(std::string_view s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1])) && std::isxdigit(static_cast<unsigned char>(s[i + 2]))) {
            out += static_cast<char>(std::stoi(std::string(s.substr(i + 1, 2)), nullptr, 16));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

std::string quote(const std::string &s)
{
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"";
}

}  // namespace

const char *name(Algorithm algorithm) { return algorithm == Algorithm::SHA256 ? "SHA-256" : "MD5"; }

std::optional<std::map<std::string, std::string>> parseAuthorization(std::string_view header)
{
    std::size_t pos = 0;
    while (pos < header.size() && header[pos] == ' ') pos++;
    if (header.size() < pos + 6 || lower(std::string(header.substr(pos, 6))) != "digest" || (header.size() > pos + 6 && header[pos + 6] != ' ')) return std::nullopt;
    pos += 6;
    std::map<std::string, std::string> fields;
    while (pos < header.size()) {
        while (pos < header.size() && (header[pos] == ' ' || header[pos] == ',' || header[pos] == '\t')) pos++;
        if (pos >= header.size()) break;
        const auto eq = header.find('=', pos);
        if (eq == std::string_view::npos) return std::nullopt;
        std::string key = lower(std::string(header.substr(pos, eq - pos)));
        while (!key.empty() && key.back() == ' ') key.pop_back();
        pos = eq + 1;
        std::string value;
        if (pos < header.size() && header[pos] == '"') {
            pos++;
            bool closed = false;
            while (pos < header.size()) {
                if (header[pos] == '\\' && pos + 1 < header.size()) { value += header[pos + 1]; pos += 2; continue; }
                if (header[pos] == '"') { closed = true; pos++; break; }
                value += header[pos++];
            }
            if (!closed) return std::nullopt;
        } else {
            while (pos < header.size() && header[pos] != ',') value += header[pos++];
            while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.pop_back();
        }
        if (key.empty() || fields.count(key)) return std::nullopt;
        fields[key] = value;
    }
    return fields;
}

Server::Server(std::string realm_prefix, std::string naf_fqdn, std::vector<Algorithm> offered, std::chrono::seconds nonce_lifetime)
    : m_realm(realm_prefix + "@" + naf_fqdn), m_fqdn(naf_fqdn), m_offered(std::move(offered)), m_lifetime(nonce_lifetime), m_secret(crypto::randomBytes(32))
{
    if (m_offered.empty()) m_offered = {Algorithm::SHA256, Algorithm::MD5};
    m_realms.push_back(m_realm);
}

std::size_t Server::addRealmPrefix(const std::string &realm_prefix)
{
    m_realms.push_back(realm_prefix + "@" + m_fqdn);
    return m_realms.size() - 1;
}

std::optional<std::size_t> Server::realmIndex(const std::map<std::string, std::string> &fields) const
{
    const auto it = fields.find("realm");
    if (it == fields.end()) return std::nullopt;
    for (std::size_t i = 0; i < m_realms.size(); i++) {
        if (m_realms[i] == it->second) return i;
    }
    return std::nullopt;
}

std::string Server::makeNonce(TimePoint now) const
{
    const std::uint64_t t = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count());
    Bytes stamp(8);
    for (int i = 0; i < 8; i++) stamp[i] = static_cast<std::uint8_t>(t >> (56 - 8 * i));
    Bytes random = crypto::randomBytes(8);
    Bytes mac_input = stamp;
    mac_input.insert(mac_input.end(), random.begin(), random.end());
    Bytes mac = crypto::hmacSha256(m_secret, mac_input);
    mac.resize(16);
    Bytes nonce = stamp;
    nonce.insert(nonce.end(), random.begin(), random.end());
    nonce.insert(nonce.end(), mac.begin(), mac.end());
    return crypto::toHex(nonce);
}

bool Server::nonceValid(const std::string &nonce, TimePoint now, bool &expired) const
{
    expired = false;
    const auto raw = crypto::fromHex(nonce);
    if (!raw || raw->size() != 32) return false;
    Bytes mac_input(raw->begin(), raw->begin() + 16);
    Bytes mac = crypto::hmacSha256(m_secret, mac_input);
    mac.resize(16);
    if (!crypto::constantTimeEqual(mac, crypto::ByteView(raw->data() + 16, 16))) return false;
    std::uint64_t t = 0;
    for (int i = 0; i < 8; i++) t = t << 8 | (*raw)[i];
    const auto issued = TimePoint(std::chrono::seconds(static_cast<std::int64_t>(t)));
    expired = now > issued + m_lifetime || now < issued - std::chrono::seconds(5);
    return true;
}

void Server::forgetExpired(TimePoint now)
{
    for (auto it = m_counts.begin(); it != m_counts.end();) {
        if (now > it->second.second) it = m_counts.erase(it);
        else ++it;
    }
}

std::vector<std::string> Server::challenges(TimePoint now, bool stale, std::size_t realm_index)
{
    const std::string &realm = realm_index < m_realms.size() ? m_realms[realm_index] : m_realm;
    forgetExpired(now);
    const std::string nonce = makeNonce(now);
    const std::string opaque = crypto::toHex(crypto::randomBytes(16));
    std::vector<std::string> out;
    for (const Algorithm algorithm : m_offered) {
        std::string c = "Digest realm=" + quote(realm) + ", nonce=" + quote(nonce) + ", algorithm=" + name(algorithm) + ", qop=\"auth,auth-int\", opaque=" + quote(opaque);
        if (stale) c += ", stale=true";
        out.push_back(c);
    }
    return out;
}

std::optional<std::string> Server::username(const std::map<std::string, std::string> &fields)
{
    const auto it = fields.find("username");
    if (it == fields.end() || it->second.empty()) return std::nullopt;
    return it->second;
}

Verdict Server::verify(const std::map<std::string, std::string> &fields, std::string_view method, std::string_view target, std::string_view request_body,
                       std::string_view password, TimePoint now)
{
    Verdict verdict;
    auto get = [&fields](const char *key) -> std::string {
        const auto it = fields.find(key);
        return it == fields.end() ? std::string() : it->second;
    };
    auto reject = [&verdict](const char *why) { verdict.outcome = Verdict::Rejected; verdict.why = why; return verdict; };

    /* Both the UE and the NAF check that the second part of the realm is the FQDN of the NAF.
       Basis: 3GPP TS 24.109 V19.0.0, clause 5.2.2.1. */
    const auto realm_index = realmIndex(fields);
    if (!realm_index) return reject("another realm");
    const std::string &realm = m_realms[*realm_index];
    if (get("userhash") == "true") return reject("a hashed username");
    const auto algorithm = algorithmOf(get("algorithm"));
    if (!algorithm || std::find(m_offered.begin(), m_offered.end(), *algorithm) == m_offered.end()) return reject("an algorithm that is not offered");
    const std::string qop = lower(get("qop"));
    if (qop != "auth" && qop != "auth-int") return reject("a quality of protection that is not auth or auth-int");
    const std::string nonce = get("nonce");
    const std::string cnonce = get("cnonce");
    if (cnonce.empty()) return reject("no cnonce");
    bool nc_ok = false;
    const std::uint32_t nc = parseNc(get("nc"), nc_ok);
    if (!nc_ok) return reject("a nonce count that is not eight hexadecimal digits");
    const std::string uri = get("uri");
    if (percentDecoded(uri) != percentDecoded(target)) return reject("a uri that is not the request target");

    bool expired = false;
    if (!nonceValid(nonce, now, expired)) return reject("a nonce that this server did not issue");
    if (expired) { verdict.outcome = Verdict::Stale; verdict.why = "a nonce that has expired"; return verdict; }

    const std::string ha1 = hashHex(*algorithm, std::string(get("username")) + ":" + realm + ":" + std::string(password));
    /* The uri is hashed as the client wrote it. */
    std::string a2 = std::string(method) + ":" + uri;
    if (qop == "auth-int") a2 += ":" + hashHex(*algorithm, request_body);
    const std::string ha2 = hashHex(*algorithm, a2);
    const std::string expected = hashHex(*algorithm, ha1 + ":" + nonce + ":" + get("nc") + ":" + cnonce + ":" + qop + ":" + ha2);
    const std::string given = lower(get("response"));
    if (!crypto::constantTimeEqual(crypto::view(expected), crypto::view(given))) return reject("a response that does not match");

    /* A nonce count that does not go up is a replay of a request. */
    auto it = m_counts.find(nonce);
    if (it != m_counts.end() && nc <= it->second.first) return reject("a nonce count that does not go up");
    if (it == m_counts.end() && m_counts.size() >= 100000) return reject("too many nonces in use");
    const auto expires = now + m_lifetime;
    m_counts[nonce] = {nc, expires};

    verdict.outcome = Verdict::Accepted;
    return verdict;
}

std::string Server::authenticationInfo(const std::map<std::string, std::string> &fields, std::string_view response_body, std::string_view password) const
{
    auto get = [&fields](const char *key) -> std::string {
        const auto it = fields.find(key);
        return it == fields.end() ? std::string() : it->second;
    };
    const Algorithm algorithm = algorithmOf(get("algorithm")).value_or(Algorithm::MD5);
    const std::string qop = lower(get("qop"));
    /* The realm is the one that the credentials were computed with, which verify() has found to be one of this server's. */
    const std::string ha1 = hashHex(algorithm, get("username") + ":" + get("realm") + ":" + std::string(password));
    std::string a2 = ":" + get("uri");
    if (qop == "auth-int") a2 += ":" + hashHex(algorithm, response_body);
    const std::string rspauth = hashHex(algorithm, ha1 + ":" + get("nonce") + ":" + get("nc") + ":" + get("cnonce") + ":" + qop + ":" + hashHex(algorithm, a2));
    return "qop=" + qop + ", rspauth=" + quote(rspauth) + ", cnonce=" + quote(get("cnonce")) + ", nc=" + get("nc");
}

} /* namespace digest */

MBSSF_NAMESPACE_STOP
