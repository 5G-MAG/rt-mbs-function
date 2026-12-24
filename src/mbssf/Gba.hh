#ifndef _MBSSF_GBA_HH_
#define _MBSSF_GBA_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: GBA, the BM-SC as a NAF that asks the BSF over Nbsp_GBA
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "Crypto.hh"
#include "KeyStore.hh"
#include "Mbssf.hh"

MBSSF_NAMESPACE_START

namespace gba {

/** The key derivation function of the GBA (TS 33.220 Annex B.2): HMAC-SHA-256 with the key and the string S. */
Bytes kdf(crypto::ByteView key, crypto::ByteView s);

/** MRK = KDF(Ks_NAF, "mbms-mrk"), with FC 0x01, P0 the eight octets of the string and L0 0x0008 (TS 33.246 Annex F). */
Bytes mrkFromNafKey(crypto::ByteView naf_key);

/** The Ua security protocol identifier of the Ua security protocols according to TS 33.246, five octets as ten hexadecimal characters, which is how the NafId of
 *  the Nbsp_GBA service carries it (TS 33.220 annex H.3). TS 33.220 has a second one for HTTP-based security procedures for MBMS user services (0100000003),
 *  which the configuration can select, as the specifications do not say which one the MBS key management uses. */
extern const char *const kUaSecurityProtocolId;

} // namespace gba

/** The result of one HTTP exchange with the BSF. */
struct PostResult {
    bool transport = true;               //!< false when no response came (connection, TLS or timeout)
    long status = 0;
    std::string body;
    std::string error;
};

/** The POST of a JSON body, so that the exchange with the BSF can be replaced in a test. */
class JsonPoster {
public:
    virtual ~JsonPoster() = default;
    virtual PostResult post(const std::string &url, const std::string &body) = 0;
};

/** libcurl. A response of 307 or 308 is followed with the same method and body (TS 29.309 clause 6.1.4.2.2). */
class CurlPoster : public JsonPoster {
public:
    struct Options {
        std::chrono::seconds timeout{5};
        bool http2PriorKnowledge = false;    //!< HTTP/2 without an upgrade, as the service based interface of the 5GC is used over cleartext
        std::string caFile;                  //!< the certificates that are trusted for an https URL, libcurl's own when empty
    };
    explicit CurlPoster(Options options) : m_options(std::move(options)) {}
    CurlPoster() : CurlPoster(Options{}) {}
    PostResult post(const std::string &url, const std::string &body) override;

private:
    Options m_options;
};

struct GbaConfig {
    std::string bsfUrl;                              //!< the apiRoot of the BSF, such as https://bsf.example.org:7777
    std::string nafFqdn;                             //!< the FQDN of this NAF, as the UE used it
    std::string uaSecurityProtocolId = gba::kUaSecurityProtocolId;
    bool uiccKeyManagement = false;                  //!< the UEs manage the MBMS keys on the UICC: the BSF is told that this NAF is GBA_U aware, Ks_int_NAF is the MUK and Ks_ext_NAF the MRK
    bool allow2gGba = false;                         //!< keys of a 2G GBA run are accepted
    std::chrono::seconds maxCacheAge{30};            //!< how long the keys of a B-TID are kept, at most (and never past the key expiry time of the BSF)
};

/** The keys of the UEs, from the BSF. The B-TID that the UE gives as the Digest username is sent to the BSF in the bootstrapping-info-retrieval operation of
 *  Nbsp_GBA (TS 29.309 clause 5.2.2.2), with the NAF-Id of this server; the key that comes back is the Ks_NAF (or Ks_ext_NAF and Ks_int_NAF). MUK and MRK are
 *  made from it as TS 33.246 clause 6.1 and annex F say. */
class GbaCredentialProvider : public CredentialProvider {
public:
    /** The provider asks the BSF through \p poster, which has to outlive it. */
    GbaCredentialProvider(GbaConfig config, JsonPoster &poster, std::function<TimePoint()> clock = [] { return std::chrono::system_clock::now(); });
    /** The provider owns \p poster. */
    GbaCredentialProvider(GbaConfig config, std::unique_ptr<JsonPoster> poster, std::function<TimePoint()> clock = [] { return std::chrono::system_clock::now(); });

    CredentialLookup find(const std::string &btid) override;

    /** The number of requests that went to the BSF (for the tests and the statistics). */
    std::size_t bsfRequests() const;

private:
    struct Cached {
        UeCredentials credentials;
        TimePoint expires;
    };
    void log(int level, const std::string &text) const;

    GbaConfig m_config;
    std::unique_ptr<JsonPoster> m_owned;
    JsonPoster &m_poster;
    std::function<TimePoint()> m_clock;
    mutable std::mutex m_mutex;
    std::map<std::string, Cached> m_cache;
    std::size_t m_requests = 0;

public:
    std::function<void(int level, const std::string &message)> logger;
};

MBSSF_NAMESPACE_STOP

#endif /* _MBSSF_GBA_HH_ */
