/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the authorization of a UE to a user service by the UDM
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include "Udm.hh"

#include <curl/curl.h>

#include "Json.hh"

MBSSF_NAMESPACE_START

namespace {

std::size_t appendTo(char *data, std::size_t size, std::size_t n, void *out)
{
    static_cast<std::string *>(out)->append(data, size * n);
    return size * n;
}

std::string percentEncodeSegment(const std::string &text)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~';
        if (unreserved) {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

} // namespace

GetResult CurlGetter::get(const std::string &url)
{
    GetResult result;
    CURL *curl = curl_easy_init();
    if (!curl) {
        result.transport = false;
        result.error = "libcurl cannot start";
        return result;
    }
    char error[CURL_ERROR_SIZE] = {0};
    curl_slist *headers = curl_slist_append(nullptr, "Accept: application/json");
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendTo);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &result.body);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, static_cast<long>(m_options.timeout.count()));
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 3L);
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

UdmAuthorizer::UdmAuthorizer(LocalAuthorizer &local, UdmConfig config, std::unique_ptr<JsonGetter> getter)
    : m_local(local), m_config(std::move(config)), m_getter(std::move(getter))
{
}

std::string UdmAuthorizer::subscriptionDataUrl(const UdmConfig &config, const std::string &user_id)
{
    std::string root(config.udmUrl);
    while (!root.empty() && root.back() == '/') root.pop_back();
    return root + "/nudm-sdm/v2/" + percentEncodeSegment(user_id) + "/mbs-data";
}

bool UdmAuthorizer::readMbsAllowed(const GetResult &result, std::string *why)
{
    auto refuse = [why](const std::string &text) {
        if (why) *why = text;
        return false;
    };
    if (!result.transport) return refuse("the UDM did not answer: " + result.error);
    if (result.status != 200) return refuse("the UDM answered with status " + std::to_string(result.status));
    std::string problem;
    const auto json = parseJson(result.body, &problem);
    if (!json || json->type != JsonValue::Type::Object) return refuse("the answer of the UDM is not a JSON object");
    const JsonValue *allowed = json->find("mbsAllowed");
    if (!allowed || allowed->type != JsonValue::Type::Bool) return refuse("the UE is not authorized to receive MBS session data (mbsAllowed is absent, its default is false)");
    if (!allowed->boolean) return refuse("the UE is not authorized to receive MBS session data");
    return true;
}

bool UdmAuthorizer::mayRegister(const std::string &user_id, const std::string &service_id)
{
    /* The local configuration decides where it has a rule for the user.
       Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
    if (m_local.hasConfigurationFor(user_id)) return m_local.mayRegister(user_id, service_id);

    /* Without one the verification request goes to the UDM, and an answer that is not a clear authorization is a refusal.
       Basis: 3GPP TS 33.501 V19.7.0, clause W.4.1.3. */
    if (user_id.empty() || m_config.udmUrl.empty() || !m_getter) return false;
    m_requests++;
    const GetResult result = m_getter->get(subscriptionDataUrl(m_config, user_id));
    std::string why;
    const bool authorized = readMbsAllowed(result, &why);
    if (!authorized && logger) logger(1, "the UDM does not authorize the UE to the user service " + service_id + ": " + why);
    return authorized;
}

MBSSF_NAMESPACE_STOP
