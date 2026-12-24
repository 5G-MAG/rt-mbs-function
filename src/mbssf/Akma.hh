#ifndef _MBSSF_AKMA_HH_
#define _MBSSF_AKMA_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: AKMA, the MBSSF as an AF that asks the AAnF for KAF over Naanf_AKMA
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
#include <memory>
#include <mutex>
#include <string>

#include "common.hh"
#include "CredentialCache.hh"
#include "Gba.hh"
#include "Mbssf.hh"

MBSSF_NAMESPACE_START

namespace akma {

/** The identification of the AF in the request to the AAnF: "<FQDN>.<Ua* security protocol id>", the identifier as ten hexadecimal characters
 *  (TS 29.522 clause 5.14.5.4.2, the AfId). */
std::string afId(const std::string &fqdn, const std::string &ua_security_protocol_id);

/** MRK = KDF(KAF, "mbms-mrk"): the derivation of TS 33.246 annex F with KAF in the place of Ks_NAF of a GBA_ME run (TS 33.501 clause W.4.1.3). */
inline Bytes mrkFromKaf(crypto::ByteView kaf) { return gba::mrkFromNafKey(kaf); }

} // namespace akma

struct AkmaConfig {
    std::string aanfUrl;                             //!< the apiRoot of the AAnF, such as https://aanf.example.org:7777
    std::string afFqdn;                              //!< the FQDN of this AF, as the UE used it
    std::string uaSecurityProtocolId = gba::kUaSecurityProtocolId;
    std::chrono::seconds maxCacheAge{30};            //!< how long the key of an A-KID is kept, at most (and never past the KAF expiry time)
};

/** The keys of the UEs that authenticate with AKMA. The A-KID that the UE gives as the Digest username is sent to the AAnF in the AKMA Application Key request
 *  of Naanf_AKMA (TS 29.535 clause 4.2.2.3.2) with the identification of this AF; KAF comes back. With AKMA the MUK is KAF and the MRK is derived from it, and the
 *  user for the authorization is the GPSI that the AAnF gives (TS 33.501 clause W.4.1.3). */
class AkmaCredentialProvider : public CredentialProvider {
public:
    /** The provider asks the AAnF through \p poster, which has to outlive it. */
    AkmaCredentialProvider(AkmaConfig config, JsonPoster &poster, std::function<TimePoint()> clock = [] { return std::chrono::system_clock::now(); });
    /** The provider owns \p poster. */
    AkmaCredentialProvider(AkmaConfig config, std::unique_ptr<JsonPoster> poster, std::function<TimePoint()> clock = [] { return std::chrono::system_clock::now(); });

    CredentialLookup find(const std::string &a_kid) override;

    /** The number of requests that went to the AAnF (for the tests and the statistics). */
    std::size_t aanfRequests() const;

    std::function<void(int level, const std::string &message)> logger;   //!< 0 error, 1 warning, 2 info, 3 debug

private:
    void log(int level, const std::string &text) const;

    AkmaConfig m_config;
    std::unique_ptr<JsonPoster> m_owned;
    JsonPoster &m_poster;
    std::function<TimePoint()> m_clock;
    CredentialCache m_cache;
    mutable std::mutex m_mutex;                      //!< guards m_requests
    std::size_t m_requests = 0;
};

MBSSF_NAMESPACE_STOP

#endif /* _MBSSF_AKMA_HH_ */
