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

#include "Gba.hh"

#include <cctype>
#include <cstdio>
#include <ctime>

#include <curl/curl.h>

#include "Json.hh"
#include "TimeText.hh"

MBSSF_NAMESPACE_START

namespace gba {

const char *const kUaSecurityProtocolId = "0100000001";

Bytes kdf(crypto::ByteView key, crypto::ByteView s)
{
    return crypto::hmacSha256(key, s);
}

Bytes mrkFromNafKey(crypto::ByteView naf_key)
{
    /* FC, P0 and L0 are those of the MRK derivation.
       Basis: 3GPP TS 33.246 V19.0.0, clause F. */
    static const char p0[] = "mbms-mrk";
    Bytes s;
    s.push_back(0x01);
    s.insert(s.end(), p0, p0 + 8);
    s.push_back(0x00);
    s.push_back(0x08);
    return kdf(naf_key, s);
}

} // namespace gba

namespace {

std::size_t appendTo(char *data, std::size_t size, std::size_t n, void *out)
{
    static_cast<std::string *>(out)->append(data, size * n);
    return size * n;
}

} // namespace

PostResult CurlPoster::post(const std::string &url, const std::string &body)
{
    PostResult result;
    CURL *curl = curl_easy_init();
    if (!curl) {
        result.error = "libcurl cannot start";
        return result;
    }
    char error[CURL_ERROR_SIZE] = {0};
    curl_slist *headers = curl_slist_append(nullptr, "Content-Type: application/json");
    headers = curl_slist_append(headers, "Accept: application/json");
    headers = curl_slist_append(headers, "Expect:");
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &result.body);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(m_options.timeout.count()));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 3L);
    curl_easy_setopt(curl, CURLOPT_POSTREDIR, static_cast<long>(CURL_REDIR_POST_ALL));
    curl_easy_setopt(curl, CURLOPT_MAXFILESIZE, 1048576L);
    if (m_options.http2PriorKnowledge) curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, static_cast<long>(CURL_HTTP_VERSION_2_PRIOR_KNOWLEDGE));
    if (!m_options.caFile.empty()) curl_easy_setopt(curl, CURLOPT_CAINFO, m_options.caFile.c_str());
    const CURLcode code = curl_easy_perform(curl);
    if (code == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &result.status);
    } else {
        result.transport = false;
        result.error = error[0] ? error : curl_easy_strerror(code);
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return result;
}

GbaCredentialProvider::GbaCredentialProvider(GbaConfig config, JsonPoster &poster, std::function<TimePoint()> clock)
    : m_config(std::move(config)), m_poster(poster), m_clock(std::move(clock))
{
}

GbaCredentialProvider::GbaCredentialProvider(GbaConfig config, std::unique_ptr<JsonPoster> poster, std::function<TimePoint()> clock)
    : m_config(std::move(config)), m_owned(std::move(poster)), m_poster(*m_owned), m_clock(std::move(clock))
{
}

void GbaCredentialProvider::log(int level, const std::string &text) const
{
    if (logger) logger(level, text);
}

std::size_t GbaCredentialProvider::bsfRequests() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_requests;
}

CredentialLookup GbaCredentialProvider::find(const std::string &btid)
{
    CredentialLookup lookup;
    lookup.status = CredentialLookup::Status::Unavailable;
    const TimePoint now = m_clock();
    if (auto cached = m_cache.get(btid, now)) {
        lookup.status = CredentialLookup::Status::Found;
        lookup.credentials = std::move(*cached);
        return lookup;
    }
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_requests++;
    }

    /* The request has the B-TID, the NAF-Id and, when UICC key management is required, the GBA_U awareness flag.
       Basis: 3GPP TS 29.309 V19.1.0, clause 5.2.2.2.2. */
    std::string request = "{\"btId\":" + jsonQuote(btid) + ",\"nafId\":{\"nafFqdn\":" + jsonQuote(m_config.nafFqdn) + ",\"uaSecProtId\":" + jsonQuote(m_config.uaSecurityProtocolId) + "}";
    if (m_config.uiccKeyManagement) request += ",\"gbaUAware\":true";
    request += "}";
    const PostResult response = m_poster.post(m_config.bsfUrl + "/nbsp-gba/v1/bootstrapping-info-retrieval", request);
    if (!response.transport) {
        log(1, "The BSF did not answer: " + response.error);
        return lookup;
    }
    if (response.status == 404) {
        lookup.status = CredentialLookup::Status::Unknown;
        return lookup;
    }
    if (response.status != 200) {
        log(1, "The BSF answered " + std::to_string(response.status) + " to the key request of a B-TID");
        return lookup;
    }
    std::string why;
    const auto json = parseJson(response.body, &why);
    if (!json || json->type != JsonValue::Type::Object) {
        log(1, "The answer of the BSF is not a JSON object: " + why);
        return lookup;
    }
    const auto me_text = json->stringAt("meKeyMaterial");
    const auto me_key = me_text ? crypto::fromHex(*me_text) : std::nullopt;
    if (!me_key || me_key->size() != 32) {
        log(1, "The answer of the BSF has no usable meKeyMaterial");
        return lookup;
    }
    std::optional<Bytes> uicc_key;
    if (const auto uicc_text = json->stringAt("uiccKeyMaterial")) {
        uicc_key = crypto::fromHex(*uicc_text);
        if (!uicc_key || uicc_key->size() != 32) {
            log(1, "The answer of the BSF has an uiccKeyMaterial that cannot be used");
            return lookup;
        }
    }
    /* A 2G GBA key is refused unless the SecurityDescription permits it.
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.10. */
    if (json->stringAt("gbaType").value_or("") == "2G_GBA" && !m_config.allow2gGba) {
        lookup.status = CredentialLookup::Status::Forbidden;
        return lookup;
    }

    /* With UICC key management the MUK is Ks_int_NAF and the MRK is Ks_ext_NAF; otherwise the MUK is the key of the ME and the MRK is derived from it.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.1. */
    UeCredentials credentials;
    if (uicc_key && m_config.uiccKeyManagement) {
        credentials.muk = *uicc_key;
        credentials.mrk = *me_key;
    } else {
        credentials.muk = *me_key;
        credentials.mrk = gba::mrkFromNafKey(*me_key);
    }
    credentials.userId = json->stringAt("impi").value_or("");

    /* A key that has expired is not used: the UE is asked to bootstrap again, as for an unknown B-TID.
       Basis: 3GPP TS 24.109 V19.0.0, clause 5.2.5. */
    TimePoint expires = now + m_config.maxCacheAge;
    if (const auto expiry = json->stringAt("keyExpiryTime")) {
        if (const auto t = parseTimeText(*expiry)) {
            if (*t <= now) {
                lookup.status = CredentialLookup::Status::Unknown;
                return lookup;
            }
            expires = std::min(expires, *t);
        }
    }
    m_cache.put(btid, credentials, expires, now);
    lookup.status = CredentialLookup::Status::Found;
    lookup.credentials = std::move(credentials);
    return lookup;
}

MBSSF_NAMESPACE_STOP
