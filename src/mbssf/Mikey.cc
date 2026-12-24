/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the MIKEY messages that carry the MSK and the MTK
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "Mikey.hh"

#include <algorithm>
#include <array>
#include <cstring>

MBSSF_NAMESPACE_START

namespace mikey {

namespace {

using crypto::ByteView;

constexpr std::uint8_t kVersion = 1;
constexpr std::uint8_t kExtensionKeyId = 3;               // RFC 4563 table 1
constexpr std::size_t kMacLen = 20;                       // HMAC-SHA-1-160
constexpr std::array<std::uint8_t, 4> kConstEncr = {0x15, 0x05, 0x33, 0xE1};
constexpr std::array<std::uint8_t, 4> kConstAuth = {0x2D, 0x22, 0xAC, 0x75};
constexpr std::array<std::uint8_t, 4> kConstSalt = {0x29, 0xB8, 0x89, 0x16};

void put8(Bytes &out, std::uint8_t v) { out.push_back(v); }
void put16(Bytes &out, std::uint16_t v) { out.push_back(static_cast<std::uint8_t>(v >> 8)); out.push_back(static_cast<std::uint8_t>(v)); }
void put32(Bytes &out, std::uint32_t v) { put16(out, static_cast<std::uint16_t>(v >> 16)); put16(out, static_cast<std::uint16_t>(v)); }
void putBytes(Bytes &out, ByteView v) { out.insert(out.end(), v.begin(), v.end()); }

/** A reader over the octets of a message that never goes beyond the end. */
class Reader {
public:
    explicit Reader(ByteView data) : m_data(data) {}
    bool ok() const { return m_ok; }
    std::size_t position() const { return m_pos; }
    std::size_t remaining() const { return m_data.size() - m_pos; }
    std::uint8_t u8() { return take(1) ? m_data[m_pos - 1] : 0; }
    std::uint16_t u16() { return take(2) ? static_cast<std::uint16_t>(m_data[m_pos - 2] << 8 | m_data[m_pos - 1]) : 0; }
    std::uint32_t u32() { const std::uint32_t hi = u16(); return hi << 16 | u16(); }
    ByteView bytes(std::size_t n) { return take(n) ? m_data.subspan(m_pos - n, n) : ByteView(); }

private:
    bool take(std::size_t n)
    {
        if (!m_ok || n > m_data.size() - m_pos) { m_ok = false; return false; }
        m_pos += n;
        return true;
    }
    ByteView m_data;
    std::size_t m_pos = 0;
    bool m_ok = true;
};

bool fail(std::string *why, const char *what)
{
    if (why) *why = what;
    return false;
}

/** The payloads of a message in the order in which they are written: each one is its type and its octets without the Next payload octet. */
struct Pending {
    std::uint8_t type;
    Bytes body;
};

Bytes headerOctets(std::uint8_t data_type, std::uint8_t next, bool ack, std::uint32_t csb_id, std::uint8_t num_cs, std::uint8_t map_type,
                   const std::optional<SrtpSession> &session)
{
    Bytes out;
    put8(out, kVersion);
    put8(out, data_type);
    put8(out, next);
    put8(out, static_cast<std::uint8_t>((ack ? 0x80 : 0x00) | 0x00));    // the V bit, and PRF function MIKEY-1 (zero)
    put32(out, csb_id);
    put8(out, num_cs);
    put8(out, map_type);
    if (session) {
        put8(out, session->policyNo);
        put32(out, session->ssrc);
        put32(out, session->roc);
    }
    return out;
}

Pending extensionPayload(const KeyDomainId &domain, const std::optional<MskId> &msk, const std::optional<MtkId> &mtk)
{
    Bytes info;
    put8(info, KEY_ID_DOMAIN);
    put8(info, 3);
    putBytes(info, domain.octets);
    if (msk) {
        put8(info, KEY_ID_MSK);
        put8(info, 4);
        putBytes(info, msk->bytes());
    }
    if (mtk) {
        put8(info, KEY_ID_MTK);
        put8(info, 2);
        put16(info, *mtk);
    }
    Bytes body;
    put8(body, kExtensionKeyId);
    put16(body, static_cast<std::uint16_t>(info.size()));
    putBytes(body, info);
    return {PAYLOAD_GENERAL_EXTENSION, body};
}

Pending timestampPayload(std::uint32_t counter)
{
    Bytes body;
    put8(body, TS_COUNTER);
    put32(body, counter);
    return {PAYLOAD_T, body};
}

Pending randPayload(ByteView rand)
{
    Bytes body;
    put8(body, static_cast<std::uint8_t>(rand.size()));
    putBytes(body, rand);
    return {PAYLOAD_RAND, body};
}

/** An ID payload with the ID type NAI (zero), TS 33.246 clause 6.4.5.1. */
Pending idPayload(const std::string &id)
{
    Bytes body;
    put8(body, 0);
    put16(body, static_cast<std::uint16_t>(id.size()));
    putBytes(body, crypto::view(id));
    return {PAYLOAD_ID, body};
}

Pending policyPayload(const SrtpPolicy &policy)
{
    Bytes params;
    for (const auto &[type, value] : policy.params) {
        put8(params, type);
        put8(params, static_cast<std::uint8_t>(value.size()));
        putBytes(params, value);
    }
    Bytes body;
    put8(body, policy.policyNo);
    put8(body, 0);                                  // protocol type SRTP
    put16(body, static_cast<std::uint16_t>(params.size()));
    putBytes(body, params);
    return {PAYLOAD_SP, body};
}

/** One Key data sub-payload (RFC 3830 clause 6.13), the last one of the KEMAC payload. */
Bytes keyDataSubPayload(KeyType type, KeyValidity kv, ByteView key, const std::optional<Bytes> &salt, const std::optional<std::pair<MtkId, MtkId>> &interval)
{
    Bytes out;
    put8(out, PAYLOAD_LAST);
    put8(out, static_cast<std::uint8_t>(type << 4 | kv));
    put16(out, static_cast<std::uint16_t>(key.size()));
    putBytes(out, key);
    if (salt) {
        put16(out, static_cast<std::uint16_t>(salt->size()));
        putBytes(out, *salt);
    }
    if (kv == KV_INTERVAL && interval) {
        put8(out, 2);
        put16(out, interval->first);
        put8(out, 2);
        put16(out, interval->second);
    }
    return out;
}

/** The 64 bit timestamp of the IV and the labels: the 32 bit counter padded with leading zeros (RFC 3830 table 6.6). */
std::array<std::uint8_t, 8> paddedCounter(std::uint32_t counter)
{
    return {0, 0, 0, 0, static_cast<std::uint8_t>(counter >> 24), static_cast<std::uint8_t>(counter >> 16), static_cast<std::uint8_t>(counter >> 8),
            static_cast<std::uint8_t>(counter)};
}

/** The IV of the key data transport encryption: (S XOR (0x0000 || CSB ID || T)) || 0x0000 (RFC 3830 clause 4.2.3). */
std::array<std::uint8_t, 16> keyTransportIv(ByteView salt, std::uint32_t csb_id, std::uint32_t counter)
{
    std::array<std::uint8_t, 14> mask{};
    mask[2] = static_cast<std::uint8_t>(csb_id >> 24);
    mask[3] = static_cast<std::uint8_t>(csb_id >> 16);
    mask[4] = static_cast<std::uint8_t>(csb_id >> 8);
    mask[5] = static_cast<std::uint8_t>(csb_id);
    const auto t = paddedCounter(counter);
    std::copy(t.begin(), t.end(), mask.begin() + 6);
    std::array<std::uint8_t, 16> iv{};
    for (std::size_t i = 0; i < 14; i++) iv[i] = static_cast<std::uint8_t>(salt[i] ^ mask[i]);
    return iv;
}

/** Put the pending payloads after the common header (which names the first of them), chain the Next payload octets, and end with the KEMAC
 *  payload (encrypted key data in \p encrypted_keys, possibly empty). The MAC is appended to the result. */
Bytes assemble(std::uint8_t data_type, bool ack, std::uint32_t csb_id, std::uint8_t num_cs, std::uint8_t map_type,
               const std::optional<SrtpSession> &session, std::vector<Pending> payloads, const Bytes &encrypted_keys,
               ByteView mac_key)
{
    Bytes kemac;
    put8(kemac, ENCR_AES_CM_128);
    put16(kemac, static_cast<std::uint16_t>(encrypted_keys.size()));
    putBytes(kemac, encrypted_keys);
    put8(kemac, MAC_HMAC_SHA_1_160);
    payloads.push_back({PAYLOAD_KEMAC, kemac});

    Bytes out = headerOctets(data_type, payloads.front().type, ack, csb_id, num_cs, map_type, session);
    for (std::size_t i = 0; i < payloads.size(); i++) {
        put8(out, i + 1 < payloads.size() ? payloads[i + 1].type : static_cast<std::uint8_t>(PAYLOAD_LAST));
        putBytes(out, payloads[i].body);
    }
    putBytes(out, crypto::hmacSha1(mac_key, out));
    return out;
}

}  // namespace

SrtpPolicy SrtpPolicy::streamingDefault(std::uint16_t roc_rate)
{
    SrtpPolicy p;
    p.policyNo = 0;
    auto one = [&p](SrtpParam type, std::uint8_t value) { p.params.push_back({type, Bytes{value}}); };
    one(SRTP_ENCR_ALG, 1);               // AES-CM
    one(SRTP_ENCR_KEY_LEN, 16);
    one(SRTP_AUTH_ALG, 3);               // RCCm2, RFC 4771 table 1: every packet protected, the ROC in every R-th
    one(SRTP_AUTH_KEY_LEN, 20);
    one(SRTP_SALT_KEY_LEN, 14);
    one(SRTP_PRF, 0);                    // AES-CM
    one(SRTP_KEY_DERIVATION_RATE, 0);
    one(SRTP_ENCRYPTION, 1);
    one(SRTCP_ENCRYPTION, 1);
    one(SRTP_AUTHENTICATION, 1);
    p.params.push_back({SRTP_ROC_TRANSMISSION_RATE, Bytes{static_cast<std::uint8_t>(roc_rate >> 8), static_cast<std::uint8_t>(roc_rate)}});
    return p;
}

Bytes prf(ByteView inkey, ByteView label, std::size_t out_len)
{
    /* inkey is split in blocks of 256 bits, the last one possibly shorter, and each block drives P(s, label, m); the outputs are XORed. */
    const std::size_t m = (out_len + 19) / 20;
    Bytes result(m * 20, 0);
    const std::size_t block = 32;
    const std::size_t n = std::max<std::size_t>(1, (inkey.size() + block - 1) / block);
    for (std::size_t i = 0; i < n; i++) {
        const ByteView s = inkey.subspan(std::min(i * block, inkey.size()), std::min(block, inkey.size() - std::min(i * block, inkey.size())));
        Bytes a(label.begin(), label.end());               // A_0 = label
        Bytes p;
        for (std::size_t j = 0; j < m; j++) {
            a = crypto::hmacSha1(s, a);                    // A_j = HMAC(s, A_(j-1))
            Bytes input = a;
            putBytes(input, label);
            const Bytes part = crypto::hmacSha1(s, input); // HMAC(s, A_j || label)
            putBytes(p, part);
        }
        for (std::size_t k = 0; k < result.size(); k++) result[k] ^= p[k];
    }
    result.resize(out_len);
    return result;
}

MessageKeys deriveKeys(ByteView pre_shared_key, std::uint32_t csb_id, ByteView rand)
{
    auto label = [&](const std::array<std::uint8_t, 4> &constant) {
        Bytes l(constant.begin(), constant.end());
        put8(l, 0xFF);
        put32(l, csb_id);
        putBytes(l, rand);
        return l;
    };
    MessageKeys keys;
    keys.encryption = prf(pre_shared_key, label(kConstEncr), 16);
    keys.authentication = prf(pre_shared_key, label(kConstAuth), 20);
    keys.salt = prf(pre_shared_key, label(kConstSalt), 14);
    return keys;
}

std::optional<Bytes> buildMskMessage(const MskMessage &m, ByteView muk)
{
    const bool pull = m.mskId.isCurrent();
    if (m.rand.size() != 16 || m.idInitiator.size() > 0xFFFF || m.idResponder.size() > 0xFFFF) return std::nullopt;
    if (!pull && m.msk.size() != 16) return std::nullopt;
    if (pull && !m.msk.empty()) return std::nullopt;
    /* The solicited pull message is sent without the V bit.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.2.2.4. */
    if (pull && m.ackRequested) return std::nullopt;
    /* SEQl above SEQu makes the key invalid, which is how a UE that deregistered loses it; SEQu itself is never the largest value.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.2.1B. */
    if (m.seqUpper == 0xFFFF) return std::nullopt;
    if (!m.streaming && m.policy) return std::nullopt;    // the SP payload is for streaming only

    const MessageKeys keys = deriveKeys(muk, m.csbId, m.rand);

    Bytes encrypted;
    if (!pull) {
        /* The key is a TEK and its validity is the interval of MTK IDs SEQl to SEQu.
           Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.5.1. */
        const Bytes sub = keyDataSubPayload(KEY_TEK, KV_INTERVAL, m.msk, std::nullopt, std::make_pair(m.seqLower, m.seqUpper));
        encrypted = crypto::aesCtr128(keys.encryption, keyTransportIv(keys.salt, m.csbId, m.counter), sub);
    }

    std::vector<Pending> payloads;
    payloads.push_back(extensionPayload(m.domain, m.mskId, std::nullopt));
    payloads.push_back(timestampPayload(m.counter));
    payloads.push_back(randPayload(m.rand));
    payloads.push_back(idPayload(m.idInitiator));
    payloads.push_back(idPayload(m.idResponder));
    if (m.policy) payloads.push_back(policyPayload(*m.policy));

    /* A streaming service has one crypto session in the CS ID map info, a download service none and the Empty map.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.5.1. */
    const std::uint8_t num_cs = m.streaming ? 1 : 0;
    const std::uint8_t map_type = m.streaming ? CS_MAP_SRTP_ID : CS_MAP_EMPTY;
    return assemble(DATA_PSK_INIT, m.ackRequested, m.csbId, num_cs, map_type, m.streaming, std::move(payloads), encrypted, keys.authentication);
}

std::optional<Bytes> buildMtkMessage(const MtkMessage &m, ByteView msk, ByteView rand)
{
    if (m.mtk.size() != 16 || rand.size() != 16 || msk.size() != 16) return std::nullopt;
    if (m.salt && m.salt->size() != 14) return std::nullopt;

    const MessageKeys keys = deriveKeys(msk, m.csbId, rand);

    /* A streaming service sends the MTK with its salt (TEK+salt), a download service the MTK alone (TGK); the key validity is NULL.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.5.3. */
    const Bytes sub = keyDataSubPayload(m.salt ? KEY_TEK_SALT : KEY_TGK, KV_NULL, m.mtk, m.salt, std::nullopt);
    const Bytes encrypted = crypto::aesCtr128(keys.encryption, keyTransportIv(keys.salt, m.csbId, m.counter), sub);

    std::vector<Pending> payloads;
    payloads.push_back(extensionPayload(m.domain, m.mskId, m.mtkId));
    payloads.push_back(timestampPayload(m.counter));
    return assemble(DATA_PSK_INIT, false, m.csbId, 0, CS_MAP_EMPTY, std::nullopt, std::move(payloads), encrypted, keys.authentication);
}

namespace {

struct ParsedKemac {
    std::uint8_t encrAlg = 0;
    Bytes encrypted;
    std::uint8_t macAlg = 0;
    Bytes mac;
    std::size_t macOffset = 0;   //!< where the MAC starts in the message
};

struct ParsedSubPayload {
    KeyType type = KEY_TEK;
    KeyValidity kv = KV_NULL;
    Bytes key;
    std::optional<Bytes> salt;
    std::optional<std::pair<MtkId, MtkId>> interval;
};

struct Parsed {
    std::uint8_t dataType = 0;
    bool ack = false;
    std::uint32_t csbId = 0;
    std::uint8_t numCs = 0;
    std::uint8_t mapType = 0;
    std::optional<SrtpSession> session;
    std::optional<KeyDomainId> domain;
    std::optional<MskId> mskId;
    std::optional<MtkId> mtkId;
    std::optional<std::uint32_t> counter;
    Bytes counterOctets;
    std::optional<Bytes> rand;
    std::vector<std::string> ids;           //!< the ID payloads in the order of the message
    std::optional<SrtpPolicy> policy;
    std::optional<ParsedKemac> kemac;
    std::optional<std::pair<std::uint8_t, Bytes>> verification;   //!< the V payload: the MAC alg and the data
    std::size_t verificationOffset = 0;
};

bool parseExtension(Reader &r, std::size_t len, Parsed &out, std::string *why)
{
    Reader body(r.bytes(len));
    if (!r.ok()) return fail(why, "an extension payload that is cut short");
    while (body.remaining() > 0) {
        const std::uint8_t type = body.u8();
        const std::uint8_t id_len = body.u8();
        const ByteView id = body.bytes(id_len);
        if (!body.ok()) return fail(why, "a Key ID sub-payload that is cut short");
        if (type == KEY_ID_DOMAIN) {
            out.domain = KeyDomainId::fromBytes(id);
            if (!out.domain) return fail(why, "a Key Domain ID that is not three octets");
        } else if (type == KEY_ID_MSK) {
            out.mskId = MskId::fromBytes(id);
            if (!out.mskId) return fail(why, "an MSK ID that is not four octets or has a Key Group of zero");
        } else if (type == KEY_ID_MTK) {
            if (id.size() != 2) return fail(why, "an MTK ID that is not two octets");
            out.mtkId = static_cast<MtkId>(id[0] << 8 | id[1]);
        }
        /* Other Key ID types are not for this module: they are skipped, the MAC still covers them. */
    }
    return true;
}

bool parsePolicy(Reader &r, Parsed &out, std::string *why)
{
    SrtpPolicy policy;
    policy.policyNo = r.u8();
    const std::uint8_t protocol = r.u8();
    const std::uint16_t len = r.u16();
    Reader params(r.bytes(len));
    if (!r.ok()) return fail(why, "a Security Policy payload that is cut short");
    if (protocol != 0) return fail(why, "a Security Policy payload for a protocol other than SRTP");
    while (params.remaining() > 0) {
        const std::uint8_t type = params.u8();
        const std::uint8_t plen = params.u8();
        const ByteView value = params.bytes(plen);
        if (!params.ok()) return fail(why, "a policy parameter that is cut short");
        policy.params.push_back({type, Bytes(value.begin(), value.end())});
    }
    out.policy = policy;
    return true;
}

bool parse(ByteView message, Parsed &out, std::string *why)
{
    Reader r(message);
    const std::uint8_t version = r.u8();
    out.dataType = r.u8();
    std::uint8_t next = r.u8();
    const std::uint8_t v_prf = r.u8();
    out.csbId = r.u32();
    out.numCs = r.u8();
    out.mapType = r.u8();
    if (!r.ok()) return fail(why, "a common header that is cut short");
    if (version != kVersion) return fail(why, "a MIKEY version that is not 1");
    out.ack = (v_prf & 0x80) != 0;
    if ((v_prf & 0x7F) != 0) return fail(why, "a PRF function that is not MIKEY-1");
    if (out.mapType == CS_MAP_SRTP_ID) {
        if (out.numCs > 1) return fail(why, "more than one crypto session");
        if (out.numCs == 1) {
            SrtpSession s;
            s.policyNo = r.u8();
            s.ssrc = r.u32();
            s.roc = r.u32();
            if (!r.ok()) return fail(why, "an SRTP-ID that is cut short");
            out.session = s;
        }
    } else if (out.mapType == CS_MAP_EMPTY) {
        if (out.numCs != 0) return fail(why, "an Empty map with crypto sessions");
    } else {
        return fail(why, "a CS ID map type that is not known");
    }

    while (next != PAYLOAD_LAST) {
        const std::uint8_t this_type = next;
        next = r.u8();
        switch (this_type) {
        case PAYLOAD_GENERAL_EXTENSION: {
            const std::uint8_t type = r.u8();
            const std::uint16_t len = r.u16();
            if (type == kExtensionKeyId) {
                if (!parseExtension(r, len, out, why)) return false;
            } else {
                r.bytes(len);
            }
            break;
        }
        case PAYLOAD_T: {
            const std::uint8_t ts_type = r.u8();
            if (ts_type != TS_COUNTER) return fail(why, "a timestamp that is not a counter");
            const ByteView value = r.bytes(4);
            if (r.ok()) {
                out.counter = static_cast<std::uint32_t>(value[0]) << 24 | static_cast<std::uint32_t>(value[1]) << 16 | static_cast<std::uint32_t>(value[2]) << 8 | value[3];
                out.counterOctets.assign(value.begin(), value.end());
            }
            break;
        }
        case PAYLOAD_RAND: {
            const std::uint8_t len = r.u8();
            const ByteView value = r.bytes(len);
            if (r.ok()) out.rand = Bytes(value.begin(), value.end());
            break;
        }
        case PAYLOAD_ID: {
            r.u8();    // the ID type: ignored for IDi, and NAI for IDr
            const std::uint16_t len = r.u16();
            const ByteView value = r.bytes(len);
            if (r.ok()) out.ids.push_back(crypto::text(value));
            break;
        }
        case PAYLOAD_SP:
            if (!parsePolicy(r, out, why)) return false;
            break;
        case PAYLOAD_KEMAC: {
            ParsedKemac k;
            k.encrAlg = r.u8();
            const std::uint16_t len = r.u16();
            const ByteView enc = r.bytes(len);
            k.macAlg = r.u8();
            if (!r.ok()) return fail(why, "a KEMAC payload that is cut short");
            k.encrypted.assign(enc.begin(), enc.end());
            if (k.macAlg == MAC_HMAC_SHA_1_160) {
                k.macOffset = r.position();
                const ByteView mac = r.bytes(kMacLen);
                if (!r.ok()) return fail(why, "a MAC that is cut short");
                k.mac.assign(mac.begin(), mac.end());
            }
            out.kemac = k;
            break;
        }
        case PAYLOAD_V: {
            out.verificationOffset = r.position();
            const std::uint8_t alg = r.u8();
            if (alg != MAC_HMAC_SHA_1_160) return fail(why, "a verification payload that does not use HMAC-SHA-1-160");
            const ByteView data = r.bytes(kMacLen);
            if (!r.ok()) return fail(why, "a verification payload that is cut short");
            out.verification = std::make_pair(alg, Bytes(data.begin(), data.end()));
            break;
        }
        default:
            return fail(why, "a payload that is not known");
        }
        if (!r.ok()) return fail(why, "a payload that is cut short");
    }
    if (r.remaining() != 0) return fail(why, "octets after the last payload");
    return true;
}

bool openKemac(const Parsed &p, ByteView message, ByteView key, ByteView rand, std::string *why, std::vector<ParsedSubPayload> &subs)
{
    if (!p.kemac) return fail(why, "no KEMAC payload");
    const ParsedKemac &k = *p.kemac;
    /* The NULL algorithm is not allowed for the encryption and not for the MAC.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.5.1. */
    if (k.encrAlg != ENCR_AES_CM_128) return fail(why, "an encryption algorithm that is not AES-CM-128");
    if (k.macAlg != MAC_HMAC_SHA_1_160) return fail(why, "a MAC algorithm that is not HMAC-SHA-1-160");
    if (!p.counter) return fail(why, "no timestamp");

    const MessageKeys keys = deriveKeys(key, p.csbId, rand);
    const Bytes mac = crypto::hmacSha1(keys.authentication, message.subspan(0, k.macOffset));
    if (!crypto::constantTimeEqual(mac, k.mac)) return fail(why, "a MAC that does not match");

    if (k.encrypted.empty()) return true;
    const Bytes plain = crypto::aesCtr128(keys.encryption, keyTransportIv(keys.salt, p.csbId, *p.counter), k.encrypted);
    Reader r(plain);
    std::uint8_t next = PAYLOAD_KEMAC;    // anything but the last payload, to enter the loop
    while (next != PAYLOAD_LAST) {
        ParsedSubPayload s;
        next = r.u8();
        const std::uint8_t type_kv = r.u8();
        const std::uint16_t key_len = r.u16();
        const ByteView key_data = r.bytes(key_len);
        if (!r.ok()) return fail(why, "a Key data sub-payload that is cut short");
        s.type = static_cast<KeyType>(type_kv >> 4);
        s.kv = static_cast<KeyValidity>(type_kv & 0x0F);
        s.key.assign(key_data.begin(), key_data.end());
        if (s.type == KEY_TGK_SALT || s.type == KEY_TEK_SALT) {
            const std::uint16_t salt_len = r.u16();
            const ByteView salt = r.bytes(salt_len);
            if (!r.ok()) return fail(why, "a salt that is cut short");
            s.salt = Bytes(salt.begin(), salt.end());
        }
        if (s.kv == KV_INTERVAL) {
            const std::uint8_t vf_len = r.u8();
            const ByteView vf = r.bytes(vf_len);
            const std::uint8_t vt_len = r.u8();
            const ByteView vt = r.bytes(vt_len);
            if (!r.ok() || vf_len != 2 || vt_len != 2) return fail(why, "a key validity interval that is not two octets each");
            s.interval = std::make_pair(static_cast<MtkId>(vf[0] << 8 | vf[1]), static_cast<MtkId>(vt[0] << 8 | vt[1]));
        } else if (s.kv == KV_SPI) {
            const std::uint8_t len = r.u8();
            r.bytes(len);
            if (!r.ok()) return fail(why, "an SPI that is cut short");
        }
        subs.push_back(std::move(s));
    }
    if (r.remaining() != 0) return fail(why, "octets after the last Key data sub-payload");
    return true;
}

}  // namespace

std::optional<Peek> peek(ByteView message, std::string *why)
{
    Parsed p;
    if (!parse(message, p, why)) return std::nullopt;
    Peek out;
    out.dataType = p.dataType;
    out.ackRequested = p.ack;
    out.csbId = p.csbId;
    out.domain = p.domain;
    out.mskId = p.mskId;
    out.mtkId = p.mtkId;
    out.rand = p.rand;
    out.counter = p.counter;
    if (p.ids.size() >= 1) out.idInitiator = p.ids[0];
    if (p.ids.size() >= 2) out.idResponder = p.ids[1];
    else if (p.ids.size() == 1 && p.dataType == DATA_PSK_VERIFICATION) { out.idInitiator.reset(); out.idResponder = p.ids[0]; }
    return out;
}

std::optional<MskMessage> openMskMessage(ByteView message, ByteView muk, std::string *why)
{
    Parsed p;
    if (!parse(message, p, why)) return std::nullopt;
    if (p.dataType != DATA_PSK_INIT) { fail(why, "not an initiator message"); return std::nullopt; }
    if (!p.domain || !p.mskId || !p.rand || p.ids.size() != 2) { fail(why, "an MSK message without its identifiers, RAND or identities"); return std::nullopt; }
    if (p.mtkId) { fail(why, "an MTK ID in an MSK message"); return std::nullopt; }
    std::vector<ParsedSubPayload> subs;
    if (!openKemac(p, message, muk, *p.rand, why, subs)) return std::nullopt;

    MskMessage m;
    m.csbId = p.csbId;
    m.ackRequested = p.ack;
    m.counter = *p.counter;
    m.domain = *p.domain;
    m.mskId = *p.mskId;
    m.rand = *p.rand;
    m.idInitiator = p.ids[0];
    m.idResponder = p.ids[1];
    m.streaming = p.session;
    m.policy = p.policy;
    if (m.mskId.isCurrent()) {
        if (!subs.empty()) { fail(why, "a key in a solicited pull message"); return std::nullopt; }
        return m;
    }
    if (subs.size() != 1) { fail(why, "an MSK message that does not carry exactly one key"); return std::nullopt; }
    const ParsedSubPayload &s = subs[0];
    if (s.type != KEY_TEK || s.kv != KV_INTERVAL || !s.interval || s.key.size() != 16) { fail(why, "a key that is not an MSK as TS 33.246 clause 6.4.5.1 has it"); return std::nullopt; }
    m.msk = s.key;
    m.seqLower = s.interval->first;
    m.seqUpper = s.interval->second;
    return m;
}

std::optional<MtkMessage> openMtkMessage(ByteView message, ByteView msk, ByteView rand, std::string *why)
{
    Parsed p;
    if (!parse(message, p, why)) return std::nullopt;
    if (p.dataType != DATA_PSK_INIT) { fail(why, "not an initiator message"); return std::nullopt; }
    if (!p.domain || !p.mskId || !p.mtkId) { fail(why, "an MTK message without its key identifiers"); return std::nullopt; }
    if (p.numCs != 0) { fail(why, "crypto sessions in an MTK message"); return std::nullopt; }
    if (p.policy || p.rand || !p.ids.empty()) { fail(why, "payloads that an MTK message does not have"); return std::nullopt; }
    std::vector<ParsedSubPayload> subs;
    if (!openKemac(p, message, msk, rand, why, subs)) return std::nullopt;
    if (subs.size() != 1) { fail(why, "an MTK message that does not carry exactly one key"); return std::nullopt; }
    const ParsedSubPayload &s = subs[0];
    if (s.kv != KV_NULL || s.interval || s.key.size() != 16) { fail(why, "a key that is not an MTK as TS 33.246 clause 6.4.5.3 has it"); return std::nullopt; }
    const bool streaming = s.type == KEY_TEK_SALT;
    if (!streaming && s.type != KEY_TGK) { fail(why, "an MTK of a type that is neither TEK+salt nor TGK"); return std::nullopt; }
    if (streaming && (!s.salt || s.salt->size() != 14)) { fail(why, "a salt that is not 112 bits"); return std::nullopt; }

    MtkMessage m;
    m.csbId = p.csbId;
    m.counter = *p.counter;
    m.domain = *p.domain;
    m.mskId = *p.mskId;
    m.mtkId = *p.mtkId;
    m.mtk = s.key;
    m.salt = s.salt;
    return m;
}

namespace {

/** The MAC of the verification message and of its check: over the message up to the V payload's data, then IDi, IDr and the timestamp. */
Bytes verificationMac(ByteView key_auth, ByteView message_without_mac, const std::string &id_i, const std::string &id_r, ByteView timestamp_value)
{
    Bytes input(message_without_mac.begin(), message_without_mac.end());
    putBytes(input, crypto::view(id_i));
    putBytes(input, crypto::view(id_r));
    putBytes(input, timestamp_value);
    return crypto::hmacSha1(key_auth, input);
}

}  // namespace

std::optional<Bytes> buildVerificationMessage(const MskMessage &received, ByteView muk)
{
    const MessageKeys keys = deriveKeys(muk, received.csbId, received.rand);

    /* The same CSB ID as the MSK message, no crypto session, and the Empty map; the payloads are TS, IDr and V.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.5.2. */
    const Pending timestamp = timestampPayload(received.counter);
    const Pending responder = idPayload(received.idResponder);
    Bytes out = headerOctets(DATA_PSK_VERIFICATION, PAYLOAD_T, false, received.csbId, 0, CS_MAP_EMPTY, std::nullopt);
    put8(out, PAYLOAD_ID);                       // the next payload of T
    putBytes(out, timestamp.body);
    put8(out, PAYLOAD_V);                        // the next payload of IDr
    putBytes(out, responder.body);
    put8(out, PAYLOAD_LAST);                     // the V payload, its MAC to follow
    put8(out, MAC_HMAC_SHA_1_160);
    Bytes ts;
    put32(ts, received.counter);
    putBytes(out, verificationMac(keys.authentication, out, received.idInitiator, received.idResponder, ts));
    return out;
}

bool checkVerification(ByteView reply, const MskMessage &sent, ByteView muk, std::string *why)
{
    Parsed p;
    if (!parse(reply, p, why)) return false;
    if (p.dataType != DATA_PSK_VERIFICATION) return fail(why, "not a verification message");
    if (p.csbId != sent.csbId) return fail(why, "another CSB ID than the MSK message");
    if (!p.counter || *p.counter != sent.counter) return fail(why, "another timestamp than the MSK message");
    if (p.ids.size() != 1 || p.ids[0] != sent.idResponder) return fail(why, "another identity than the UE of the MSK message");
    if (!p.verification) return fail(why, "no verification payload");
    const MessageKeys keys = deriveKeys(muk, sent.csbId, sent.rand);
    const ByteView head = reply.subspan(0, p.verificationOffset + 1);
    const Bytes mac = verificationMac(keys.authentication, head, sent.idInitiator, sent.idResponder, p.counterOctets);
    if (!crypto::constantTimeEqual(mac, p.verification->second)) return fail(why, "a verification MAC that does not match");
    return true;
}

} /* namespace mikey */

MBSSF_NAMESPACE_STOP
