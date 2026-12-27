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

#include "Akma.hh"

#include <algorithm>

#include "Json.hh"
#include "TimeText.hh"

MBSSF_NAMESPACE_START

namespace akma {

std::string afId(const std::string &fqdn, const std::string &ua_security_protocol_id)
{
    return fqdn + "." + ua_security_protocol_id;
}

} // namespace akma

namespace {

/** KAF is 256 bits; the encoding of the "kaf" string is not given, so the two usual ones are read: 64 hexadecimal characters and the Base64 of the 32 octets. */
std::optional<Bytes> readKaf(const std::string &text)
{
    if (text.size() == 64) {
        auto key = crypto::fromHex(text);
        if (key && key->size() == 32) return key;
    }
    auto key = crypto::base64Decode(text);
    if (key && key->size() == 32) return key;
    return std::nullopt;
}

} // namespace

AkmaCredentialProvider::AkmaCredentialProvider(AkmaConfig config, JsonPoster &poster, std::function<TimePoint()> clock)
    : m_config(std::move(config)), m_poster(poster), m_clock(std::move(clock))
{
}

AkmaCredentialProvider::AkmaCredentialProvider(AkmaConfig config, std::unique_ptr<JsonPoster> poster, std::function<TimePoint()> clock)
    : m_config(std::move(config)), m_owned(std::move(poster)), m_poster(*m_owned), m_clock(std::move(clock))
{
}

void AkmaCredentialProvider::log(int level, const std::string &text) const
{
    if (logger) logger(level, text);
}

std::size_t AkmaCredentialProvider::aanfRequests() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_requests;
}

CredentialLookup AkmaCredentialProvider::find(const std::string &a_kid)
{
    CredentialLookup lookup;
    lookup.status = CredentialLookup::Status::Unavailable;
    const TimePoint now = m_clock();
    if (auto cached = m_cache.get(a_kid, now)) {
        lookup.status = CredentialLookup::Status::Found;
        lookup.credentials = std::move(*cached);
        return lookup;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_requests++;
    }

    /* The request has the identification of the AF and the A-KID, and the features that this AF handles: the GPSI as the user, and the refusal of roaming UEs.
       Basis: 3GPP TS 29.535 V19.5.0, clause 4.2.2.3.2. */
    const std::string request = "{\"afId\":" + jsonQuote(akma::afId(m_config.afFqdn, m_config.uaSecurityProtocolId)) + ",\"aKId\":" + jsonQuote(a_kid) + ",\"suppFeat\":\"3\"}";
    const PostResult response = m_poster.post(m_config.aanfUrl + "/naanf-akma/v1/retrieve-applicationkey", request);
    if (!response.transport) {
        log(1, "The AAnF did not answer: " + response.error);
        return lookup;
    }
    if (response.status == 204 || response.status == 404) {
        lookup.status = CredentialLookup::Status::Unknown;
        return lookup;
    }
    if (response.status == 403) {
        /* KAKMA that is not present is a key that the UE has to renew by its primary authentication; a roaming UE that the AAnF will not serve is refused; any other
           403 (this AF is not authorized at the AAnF) is a fault of this side.
           Basis: 3GPP TS 29.535 V19.5.0, clause 5.1.7.3. */
        const auto problem = parseJson(response.body);
        const std::string cause = problem ? problem->stringAt("cause").value_or("") : std::string();
        if (cause == "K_AKMA_NOT_PRESENT") {
            lookup.status = CredentialLookup::Status::Unknown;
        } else if (cause == "ROAMING_AKMA_SERVICE_DENIED") {
            lookup.status = CredentialLookup::Status::Forbidden;
        } else {
            log(1, "The AAnF refused the key request of this AF" + (cause.empty() ? std::string() : ": " + cause));
        }
        return lookup;
    }
    if (response.status != 200) {
        log(1, "The AAnF answered " + std::to_string(response.status) + " to the key request of an A-KID");
        return lookup;
    }
    std::string why;
    const auto json = parseJson(response.body, &why);
    if (!json || json->type != JsonValue::Type::Object) {
        log(1, "The answer of the AAnF is not a JSON object: " + why);
        return lookup;
    }
    const auto kaf = readKaf(json->stringAt("kaf").value_or(""));
    if (!kaf) {
        log(1, "The answer of the AAnF has no usable kaf");
        return lookup;
    }
    const auto expiry = json->stringAt("expiry") ? parseTimeText(*json->stringAt("expiry")) : std::nullopt;
    if (!expiry) {
        log(1, "The answer of the AAnF has no usable expiry time of KAF");
        return lookup;
    }
    /* KAF that has expired is not used. */
    if (*expiry <= now) {
        lookup.status = CredentialLookup::Status::Unknown;
        return lookup;
    }

    /* The MUK is KAF and the MRK is derived from it as for a GBA_ME run; the user is the GPSI that the AAnF gives (the SUPI when it gave that).
       Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
    UeCredentials credentials;
    credentials.muk = *kaf;
    credentials.mrk = akma::mrkFromKaf(*kaf);
    credentials.userId = json->stringAt("gpsi").value_or(json->stringAt("supi").value_or(""));
    m_cache.put(a_kid, credentials, std::min(now + m_config.maxCacheAge, *expiry), now);
    lookup.status = CredentialLookup::Status::Found;
    lookup.credentials = std::move(credentials);
    return lookup;
}

MBSSF_NAMESPACE_STOP
