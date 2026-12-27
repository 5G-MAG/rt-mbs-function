#ifndef _MBS_F_MBSSF_SETTINGS_HH_
#define _MBS_F_MBSSF_SETTINGS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the configuration of the MBSSF module (the mbssf root key)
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

#include <cctype>
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "Open5GSYamlIter.hh"
#include "SecurityDescriptionRules.hh"

#include "Akma.hh"
#include "Gba.hh"
#include "Runtime.hh"

MBSF_NAMESPACE_START

/** The configuration of the MBS Security Function that runs as a module of the MBSF (TS 26.502 clause 4.3.4A). The root key mbssf of the configuration file is
 * this implementation's own configuration and not a specified interface: where the key management server listens and is announced, which Distribution Sessions
 * are protected, the Key Domain of the operator, how often keys are renewed, and which users may register for which user services. */
namespace mbssfconfig {

/** A node of the configuration: a scalar, a mapping or a sequence. The YAML of the configuration file is read into it once, so that the rules on its content
 * are plain functions of the tree. */
struct Node {
    enum class Kind { None, Scalar, Map, Seq } kind = Kind::None;
    std::string scalar;
    std::map<std::string, Node> map;
    std::vector<Node> seq;

    const Node *find(const std::string &key) const
    {
        const auto it = map.find(key);
        return it == map.end() ? nullptr : &it->second;
    }
};

/** Read the value at the current entry of @p parent (after its next()) into a tree. */
inline Node readNode(Open5GSYamlIter &parent)
{
    Node node;
    Open5GSYamlIter child(parent);
    switch (child.type()) {
    case YAML_SCALAR_NODE:
        node.kind = Node::Kind::Scalar;
        node.scalar = parent.value() ? parent.value() : "";
        break;
    case YAML_MAPPING_NODE:
        node.kind = Node::Kind::Map;
        while (child.next()) {
            const std::string key(child.key() ? child.key() : "");
            node.map[key] = readNode(child);
        }
        break;
    case YAML_SEQUENCE_NODE:
        node.kind = Node::Kind::Seq;
        while (child.next()) node.seq.push_back(readNode(child));
        break;
    default:
        break;
    }
    return node;
}

/** What the configuration says. */
struct Settings {
    bool protectAll = true;                          //!< every Distribution Session is protected (the alternative is none)
    securitydesc::Settings description;              //!< what the SecurityDescription announces
    mbssf::RuntimeConfig runtime;                    //!< the server, the delivery of keys, the keys
    std::string tlsPrivateKeyFile;
    std::string tlsCertificateFile;

    /** The BSF that GBA gets the keys of the UEs from (the NAF role of the MBSSF, TS 33.246 clause 6.1). Without a BSF address GBA is not offered. */
    struct Gba {
        bool enabled = false;
        std::string bsfUrl;
        std::string uaSecurityProtocolId = mbssf::gba::kUaSecurityProtocolId;
        unsigned maxCacheAge = 30;                   //!< seconds
        unsigned timeout = 5;                        //!< seconds
        bool http2PriorKnowledge = false;
        std::string caFile;
    } gba;

    /** The AAnF that AKMA gets KAF from (the AF role of the MBSSF, TS 33.535 clause 6.2). Without an AAnF address AKMA is not offered. */
    struct Akma {
        bool enabled = false;
        std::string aanfUrl;
        std::string uaSecurityProtocolId = mbssf::gba::kUaSecurityProtocolId;
        unsigned maxCacheAge = 30;                   //!< seconds
        unsigned timeout = 5;                        //!< seconds
        bool http2PriorKnowledge = false;
        std::string caFile;
    } akma;

    /** The UDM that authorizes a UE to the user services where the local configuration has no rule for the user (TS 33.501 clause W.4.1.3). Without a UDM address the local
     * configuration decides alone. */
    struct Udm {
        bool enabled = false;
        std::string udmUrl;
        unsigned timeout = 5;                        //!< seconds
        bool http2PriorKnowledge = false;
        std::string caFile;
    } udm;
};

namespace detail {

inline bool parseUnsigned(const std::string &text, unsigned long long max, unsigned long long &out)
{
    if (text.empty() || text.size() > 10) return false;
    for (char c : text) if (c < '0' || c > '9') return false;
    out = std::stoull(text);
    return out <= max;
}

inline std::string hostOf(const std::string &url)
{
    const auto start = url.find("://");
    if (start == std::string::npos) return std::string();
    auto host = url.substr(start + 3);
    host = host.substr(0, host.find_first_of("/?#"));
    if (!host.empty() && host.front() == '[') {
        const auto end = host.find(']');
        return end == std::string::npos ? std::string() : host.substr(1, end - 1);
    }
    return host.substr(0, host.find(':'));
}

} // namespace detail

/** The settings of the root key @p mbssf, or what is wrong with it (the key path in the text). The caller treats a problem as one of the configuration
 * file: the MBSF does not start on it.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.10. */
inline std::optional<std::string> parse(const Node &mbssf, Settings &out)
{
    Settings s;
    if (mbssf.kind != Node::Kind::Map) return "mbssf: a mapping is expected";

    auto number = [&](const Node &parent, const char *name, unsigned long long max, const std::string &path, std::optional<unsigned long long> &value) -> std::optional<std::string> {
        const Node *n = parent.find(name);
        if (!n) return std::nullopt;
        unsigned long long v = 0;
        if (n->kind != Node::Kind::Scalar || !detail::parseUnsigned(n->scalar, max, v)) return path + "." + name + ": a whole number up to " + std::to_string(max) + " is expected";
        value = v;
        return std::nullopt;
    };
    auto boolean = [&](const Node &parent, const char *name, const std::string &path, bool &value) -> std::optional<std::string> {
        const Node *n = parent.find(name);
        if (!n) return std::nullopt;
        if (n->kind != Node::Kind::Scalar || (n->scalar != "true" && n->scalar != "false")) return path + "." + name + ": true or false is expected";
        value = n->scalar == "true";
        return std::nullopt;
    };
    auto text = [&](const Node &parent, const char *name, const std::string &path, std::string &value) -> std::optional<std::string> {
        const Node *n = parent.find(name);
        if (!n) return std::nullopt;
        if (n->kind != Node::Kind::Scalar || n->scalar.empty()) return path + "." + name + ": a string is expected";
        value = n->scalar;
        return std::nullopt;
    };

    static const std::vector<std::string> known = {"protection", "nafFqdn", "keyDomain", "keyManagement", "server", "mikey", "keys", "users", "gba", "akma", "udm"};
    for (const auto &[key, node] : mbssf.map) {
        bool ok = false;
        for (const auto &k : known) ok = ok || k == key;
        if (!ok) return "mbssf." + key + ": unknown key";
    }

    if (const Node *n = mbssf.find("protection")) {
        if (n->kind != Node::Kind::Scalar || (n->scalar != "all" && n->scalar != "none")) return "mbssf.protection: all or none is expected";
        s.protectAll = n->scalar == "all";
    }

    /* The Key Domain is the operator's MCC and MNC. */
    {
        const Node *kd = mbssf.find("keyDomain");
        if (!kd || kd->kind != Node::Kind::Map) return "mbssf.keyDomain: a mapping of mcc and mnc is expected";
        std::string mcc, mnc;
        if (auto e = text(*kd, "mcc", "mbssf.keyDomain", mcc)) return e;
        if (auto e = text(*kd, "mnc", "mbssf.keyDomain", mnc)) return e;
        const auto domain = mbssf::KeyDomainId::fromPlmn(mcc, mnc);
        if (!domain) return "mbssf.keyDomain: mcc is three digits and mnc two or three";
        s.runtime.keyDomain = *domain;
    }

    /* What is announced. */
    {
        const Node *km = mbssf.find("keyManagement");
        if (!km || km->kind != Node::Kind::Map) return "mbssf.keyManagement: a mapping with the addresses is expected";
        const Node *addresses = km->find("addresses");
        if (!addresses || addresses->kind != Node::Kind::Seq) return "mbssf.keyManagement.addresses: a list of URLs is expected";
        for (const Node &a : addresses->seq) {
            if (a.kind != Node::Kind::Scalar) return "mbssf.keyManagement.addresses: a list of URLs is expected";
            s.description.mbssfAddresses.push_back(a.scalar);
        }
        if (auto e = boolean(*km, "uiccKeyManagement", "mbssf.keyManagement", s.description.uiccKeyManagement)) return e;
        if (auto e = boolean(*km, "gba2gAllowed", "mbssf.keyManagement", s.description.gba2gAllowed)) return e;
        if (const Node *b = km->find("backOff")) {
            if (b->kind != Node::Kind::Map) return "mbssf.keyManagement.backOff: a mapping is expected";
            std::optional<unsigned long long> offset, random;
            if (auto e = number(*b, "offsetTime", 86400, "mbssf.keyManagement.backOff", offset)) return e;
            if (auto e = number(*b, "randomTimePeriod", 86400, "mbssf.keyManagement.backOff", random)) return e;
            if (!offset && !random) return "mbssf.keyManagement.backOff: offsetTime or randomTimePeriod is needed";
            if (offset) s.description.backOffOffsetTime = static_cast<int>(*offset);
            if (random) s.description.backOffRandomTimePeriod = static_cast<int>(*random);
        }
        if (auto problem = securitydesc::violation(s.description)) return "mbssf.keyManagement: " + *problem;
    }

    s.runtime.mbssf.nafFqdn = detail::hostOf(s.description.mbssfAddresses.front());
    if (auto e = text(mbssf, "nafFqdn", "mbssf", s.runtime.mbssf.nafFqdn)) return e;
    if (s.runtime.mbssf.nafFqdn.empty()) return "mbssf.nafFqdn: the host of the first address is empty";

    /* Where the key management endpoint listens. */
    if (const Node *srv = mbssf.find("server")) {
        if (srv->kind != Node::Kind::Map) return "mbssf.server: a mapping is expected";
        std::optional<unsigned long long> port;
        if (auto e = text(*srv, "address", "mbssf.server", s.runtime.http.address)) return e;
        if (auto e = number(*srv, "port", 65535, "mbssf.server", port)) return e;
        if (port) s.runtime.http.port = static_cast<std::uint16_t>(*port);
        std::optional<unsigned long long> max_body, threads;
        if (auto e = number(*srv, "maxBody", 1048576, "mbssf.server", max_body)) return e;
        if (auto e = number(*srv, "threads", 64, "mbssf.server", threads)) return e;
        if (max_body) s.runtime.http.maxBody = static_cast<std::size_t>(*max_body);
        if (threads && *threads > 0) s.runtime.http.threads = static_cast<unsigned>(*threads);
        if (const Node *tls = srv->find("tls")) {
            if (tls->kind != Node::Kind::Map) return "mbssf.server.tls: a mapping is expected";
            if (auto e = text(*tls, "privateKey", "mbssf.server.tls", s.tlsPrivateKeyFile)) return e;
            if (auto e = text(*tls, "certificate", "mbssf.server.tls", s.tlsCertificateFile)) return e;
            if (s.tlsPrivateKeyFile.empty() != s.tlsCertificateFile.empty()) return "mbssf.server.tls: privateKey and certificate go together";
        }
    }

    /* The delivery of the MSK to the UE. */
    if (const Node *mk = mbssf.find("mikey")) {
        if (mk->kind != Node::Kind::Map) return "mbssf.mikey: a mapping is expected";
        std::optional<unsigned long long> bind_port, ue_port, interval, attempts;
        if (auto e = text(*mk, "bindAddress", "mbssf.mikey", s.runtime.mikeyBindAddress)) return e;
        if (auto e = number(*mk, "bindPort", 65535, "mbssf.mikey", bind_port)) return e;
        if (auto e = number(*mk, "uePort", 65535, "mbssf.mikey", ue_port)) return e;
        if (auto e = number(*mk, "retransmitInterval", 3600, "mbssf.mikey", interval)) return e;
        if (auto e = number(*mk, "maxAttempts", 100, "mbssf.mikey", attempts)) return e;
        if (auto e = boolean(*mk, "requestAck", "mbssf.mikey", s.runtime.mikey.requestAck)) return e;
        if (bind_port) s.runtime.mikeyBindPort = static_cast<std::uint16_t>(*bind_port);
        if (ue_port && *ue_port > 0) s.runtime.mikey.uePort = static_cast<std::uint16_t>(*ue_port);
        if (interval && *interval > 0) s.runtime.mikey.retransmitInterval = std::chrono::seconds(*interval);
        if (attempts && *attempts > 0) s.runtime.mikey.maxAttempts = static_cast<unsigned>(*attempts);
    }

    /* The lifetimes of the keys. */
    if (const Node *ks = mbssf.find("keys")) {
        if (ks->kind != Node::Kind::Map) return "mbssf.keys: a mapping is expected";
        std::optional<unsigned long long> msk, mtk, first, step;
        if (auto e = number(*ks, "mskLifetime", 31536000, "mbssf.keys", msk)) return e;
        if (auto e = number(*ks, "mtkLifetime", 31536000, "mbssf.keys", mtk)) return e;
        if (auto e = number(*ks, "firstMtkId", 0xFFFE, "mbssf.keys", first)) return e;
        if (auto e = number(*ks, "mtkIdIncrement", 0xFFFE, "mbssf.keys", step)) return e;
        if (msk && *msk > 0) s.runtime.keyPolicy.mskLifetime = std::chrono::seconds(*msk);
        if (mtk && *mtk > 0) s.runtime.keyPolicy.mtkLifetime = std::chrono::seconds(*mtk);
        if (first) {
            if (*first == 0) return "mbssf.keys.firstMtkId: greater than zero is expected";
            s.runtime.keyPolicy.firstMtkId = static_cast<mbssf::MtkId>(*first);
        }
        if (step) {
            if (*step == 0) return "mbssf.keys.mtkIdIncrement: greater than zero is expected";
            s.runtime.keyPolicy.mtkIdIncrement = static_cast<mbssf::MtkId>(*step);
        }
    }

    /* The BSF. */
    if (const Node *g = mbssf.find("gba")) {
        if (g->kind != Node::Kind::Map) return "mbssf.gba: a mapping is expected";
        const Node *url = g->find("bsfUrl");
        if (!url || url->kind != Node::Kind::Scalar || (url->scalar.rfind("http://", 0) != 0 && url->scalar.rfind("https://", 0) != 0) || detail::hostOf(url->scalar).empty())
            return "mbssf.gba.bsfUrl: the http or https URL of the BSF is expected";
        s.gba.enabled = true;
        s.gba.bsfUrl = url->scalar;
        while (s.gba.bsfUrl.size() > 1 && s.gba.bsfUrl.back() == '/') s.gba.bsfUrl.pop_back();
        if (auto e = text(*g, "uaSecurityProtocolId", "mbssf.gba", s.gba.uaSecurityProtocolId)) return e;
        if (s.gba.uaSecurityProtocolId.size() != 10) return "mbssf.gba.uaSecurityProtocolId: ten hexadecimal characters are expected";
        for (char c : s.gba.uaSecurityProtocolId) if (!std::isxdigit(static_cast<unsigned char>(c))) return "mbssf.gba.uaSecurityProtocolId: ten hexadecimal characters are expected";
        std::optional<unsigned long long> age, timeout;
        if (auto e = number(*g, "maxCacheAge", 86400, "mbssf.gba", age)) return e;
        if (auto e = number(*g, "timeout", 300, "mbssf.gba", timeout)) return e;
        if (age) s.gba.maxCacheAge = static_cast<unsigned>(*age);
        if (timeout) {
            if (*timeout == 0) return "mbssf.gba.timeout: greater than zero is expected";
            s.gba.timeout = static_cast<unsigned>(*timeout);
        }
        if (auto e = boolean(*g, "http2PriorKnowledge", "mbssf.gba", s.gba.http2PriorKnowledge)) return e;
        if (auto e = text(*g, "caFile", "mbssf.gba", s.gba.caFile)) return e;
    }

    /* The AAnF. */
    if (const Node *a = mbssf.find("akma")) {
        if (a->kind != Node::Kind::Map) return "mbssf.akma: a mapping is expected";
        const Node *url = a->find("aanfUrl");
        if (!url || url->kind != Node::Kind::Scalar || (url->scalar.rfind("http://", 0) != 0 && url->scalar.rfind("https://", 0) != 0) || detail::hostOf(url->scalar).empty())
            return "mbssf.akma.aanfUrl: the http or https URL of the AAnF is expected";
        s.akma.enabled = true;
        s.akma.aanfUrl = url->scalar;
        while (s.akma.aanfUrl.size() > 1 && s.akma.aanfUrl.back() == '/') s.akma.aanfUrl.pop_back();
        if (auto e = text(*a, "uaSecurityProtocolId", "mbssf.akma", s.akma.uaSecurityProtocolId)) return e;
        if (s.akma.uaSecurityProtocolId.size() != 10) return "mbssf.akma.uaSecurityProtocolId: ten hexadecimal characters are expected";
        for (char c : s.akma.uaSecurityProtocolId) if (!std::isxdigit(static_cast<unsigned char>(c))) return "mbssf.akma.uaSecurityProtocolId: ten hexadecimal characters are expected";
        std::optional<unsigned long long> age, timeout;
        if (auto e = number(*a, "maxCacheAge", 86400, "mbssf.akma", age)) return e;
        if (auto e = number(*a, "timeout", 300, "mbssf.akma", timeout)) return e;
        if (age) s.akma.maxCacheAge = static_cast<unsigned>(*age);
        if (timeout) {
            if (*timeout == 0) return "mbssf.akma.timeout: greater than zero is expected";
            s.akma.timeout = static_cast<unsigned>(*timeout);
        }
        if (auto e = boolean(*a, "http2PriorKnowledge", "mbssf.akma", s.akma.http2PriorKnowledge)) return e;
        if (auto e = text(*a, "caFile", "mbssf.akma", s.akma.caFile)) return e;
    }

    /* The UDM. */
    if (const Node *u = mbssf.find("udm")) {
        if (u->kind != Node::Kind::Map) return "mbssf.udm: a mapping is expected";
        const Node *url = u->find("url");
        if (!url || url->kind != Node::Kind::Scalar || (url->scalar.rfind("http://", 0) != 0 && url->scalar.rfind("https://", 0) != 0) || detail::hostOf(url->scalar).empty())
            return "mbssf.udm.url: the http or https URL of the UDM is expected";
        s.udm.enabled = true;
        s.udm.udmUrl = url->scalar;
        while (s.udm.udmUrl.size() > 1 && s.udm.udmUrl.back() == '/') s.udm.udmUrl.pop_back();
        std::optional<unsigned long long> timeout;
        if (auto e = number(*u, "timeout", 300, "mbssf.udm", timeout)) return e;
        if (timeout) {
            if (*timeout == 0) return "mbssf.udm.timeout: greater than zero is expected";
            s.udm.timeout = static_cast<unsigned>(*timeout);
        }
        if (auto e = boolean(*u, "http2PriorKnowledge", "mbssf.udm", s.udm.http2PriorKnowledge)) return e;
        if (auto e = text(*u, "caFile", "mbssf.udm", s.udm.caFile)) return e;
    }

    /* The indication of the authentication methods that the description of the service protection is to include with the user-plane procedure: the methods that are offered. */
    s.description.authentication.gba = s.gba.enabled;
    s.description.authentication.akma = s.akma.enabled;

    /* Which user may register for which user service. */
    if (const Node *users = mbssf.find("users")) {
        if (users->kind == Node::Kind::Map) {
            if (auto e = boolean(*users, "allowAll", "mbssf.users", s.runtime.allowAllUsers)) return e;
            if (const Node *list = users->find("list")) {
                if (list->kind != Node::Kind::Seq) return "mbssf.users.list: a list is expected";
                for (const Node &entry : list->seq) {
                    const Node *user = entry.kind == Node::Kind::Map ? entry.find("user") : nullptr;
                    const Node *services = entry.kind == Node::Kind::Map ? entry.find("services") : nullptr;
                    if (!user || user->kind != Node::Kind::Scalar || !services || services->kind != Node::Kind::Seq) return "mbssf.users.list: user and services are expected";
                    for (const Node &svc : services->seq) {
                        if (svc.kind != Node::Kind::Scalar) return "mbssf.users.list: a service identifier is expected";
                        s.runtime.allowedUsers.push_back({user->scalar, svc.scalar});
                    }
                }
            }
        } else {
            return "mbssf.users: a mapping is expected";
        }
    }

    out = std::move(s);
    return std::nullopt;
}

} // namespace mbssfconfig

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBSSF_SETTINGS_HH_ */
