/******************************************************************************
 * 5G-MAG Reference Tools: MBS Traffic Function: Network Function Server
 ******************************************************************************
 * Copyright: (C) 2024 British Broadcasting Corporation
 * Author: David Waring <david.waring2@bbc.co.uk>
 * License: 5G-MAG Public License (v1.0)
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

#include "ogs-sbi.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <map>
#include <sstream>
#include <string>
#include <string_view>

#include "common.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIServer.hh"
#include "Open5GSSBIStream.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"
#include "openapi/model/CJson.hh"
#include "mbsf-version.h"

#include "CaseInsensitiveTraits.hh"
#include "ContentCodingRules.hh"
#include "NfServer.hh"
#include "NfServerHeaderRules.hh"
#include "PeerInfoRules.hh"
#include "RedirectRules.hh"
#include "RequestLimitRules.hh"

using fiveg_mag_reftools::CJson;

MBSF_NAMESPACE_START

static Open5GSSBIResponse new_response(const NfServer::AppMetadata &app,
                                       const std::optional<NfServer::InterfaceMetadata> &interface = std::nullopt,
                                       const std::optional<std::string> &location = std::nullopt,
                                       const std::optional<std::string> &content_type = std::nullopt,
                                       const std::optional<NfServer::time_type> &last_modified = std::nullopt,
                                       const std::optional<std::string> &etag = std::nullopt, int cache_control_max_age = 0,
                                       const std::optional<std::string> &allow_methods = std::nullopt);
static bool send_problem(Open5GSSBIStream &stream, OpenAPI_problem_details_t *problem,
                         const std::optional<NfServer::InterfaceMetadata> &interface, const NfServer::AppMetadata &app,
                         const std::optional<std::string> &allow_methods = std::nullopt);
static Open5GSSBIResponse build_response(Open5GSSBIMessage &message, int status,
                                         const std::optional<NfServer::InterfaceMetadata> &interface,
                                         const NfServer::AppMetadata &app,
                                         const std::optional<std::string> &allow_methods = std::nullopt);
static bool build_content(ogs_sbi_http_message_t *http, Open5GSSBIMessage &message);
static char *build_json(Open5GSSBIMessage &message);

// NfServer::InterfaceMetadata class

NfServer::InterfaceMetadata::InterfaceMetadata(const std::string &api_title, const std::string &api_version)
    :m_apiTitle(api_title)
    ,m_apiVersion(api_version)
{
}

NfServer::InterfaceMetadata::InterfaceMetadata(const char *api_title, const char *api_version)
    :m_apiTitle(api_title)
    ,m_apiVersion(api_version)
{
}

NfServer::InterfaceMetadata::InterfaceMetadata(const NfServer::InterfaceMetadata &other)
    :m_apiTitle(other.apiTitle())
    ,m_apiVersion(other.apiVersion())
{
}

NfServer::InterfaceMetadata::~InterfaceMetadata()
{
}

NfServer::InterfaceMetadata &NfServer::InterfaceMetadata::operator=(const NfServer::InterfaceMetadata &other)
{
    m_apiTitle = other.apiTitle();
    m_apiVersion = other.apiVersion();
    return *this;
}

// NfServer::AppMetadata class

NfServer::AppMetadata::AppMetadata(const std::string &app_name, const std::string &app_version, const std::string &server_name)
    :m_appName(app_name)
    ,m_appVersion(app_version)
    ,m_serverName(server_name)
{
}

NfServer::AppMetadata::AppMetadata(const char *app_name, const char *app_version, const char *server_name)
    :m_appName(app_name)
    ,m_appVersion(app_version)
    ,m_serverName(server_name)
{
}

NfServer::AppMetadata::~AppMetadata()
{
}

// NfServer class

bool NfServer::sendError(Open5GSSBIStream &stream, int status, size_t number_of_components,
                         const Open5GSSBIMessage &message, const AppMetadata &app,
                         const std::optional<InterfaceMetadata> &interface,
                         const std::optional<std::string> &title, const std::optional<std::string> &detail,
                         const std::optional<CJson> &problem_detail_json,
                         const std::optional<std::map<std::string,std::string> > &invalid_params,
                         const std::optional<std::string> &problem_type,
                         const std::optional<std::string> &allow_methods)
{
    return __sendError(stream, status, std::nullopt, number_of_components, message, app, interface, title, detail, problem_detail_json, invalid_params, problem_type, allow_methods);
}

bool NfServer::sendError(Open5GSSBIStream &stream, const fiveg_mag_reftools::ProblemCause &cause, size_t number_of_components,
                         const Open5GSSBIMessage &message, const AppMetadata &app,
                         const std::optional<InterfaceMetadata> &interface,
                         const std::optional<std::string> &title, const std::optional<std::string> &detail,
                         const std::optional<CJson> &problem_detail_json,
                         const std::optional<std::map<std::string,std::string> > &invalid_params,
                         const std::optional<std::string> &problem_type,
                         const std::optional<std::string> &allow_methods)
{
    return __sendError(stream, cause.statusCode(), cause, number_of_components, message, app, interface, title?title:cause.reason(), detail, problem_detail_json, invalid_params, problem_type, allow_methods);
}

bool NfServer::__sendError(Open5GSSBIStream &stream, int status, const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                         size_t number_of_components,
                         const Open5GSSBIMessage &message, const AppMetadata &app,
                         const std::optional<InterfaceMetadata> &interface,
                         const std::optional<std::string> &title, const std::optional<std::string> &detail,
                         const std::optional<CJson> &problem_detail_json,
                         const std::optional<std::map<std::string,std::string> > &invalid_params,
                         const std::optional<std::string> &problem_type,
                         const std::optional<std::string> &allow_methods)
{
    OpenAPI_problem_details_t *problem = OpenAPI_problem_details_create(nullptr, nullptr, false, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
    OpenAPI_problem_details_t *problem_details = NULL;

    ogs_assert(stream);

    if (problem_detail_json) {
        CJson copy(problem_detail_json.value());
        cJSON *copy_impl(copy.exportCJSON());
        problem_details = OpenAPI_problem_details_parseFromJSON(copy_impl);
        problem->invalid_params = problem_details->invalid_params;
        problem_details->invalid_params = NULL;
        problem->supported_features = problem_details->supported_features;
        problem_details->supported_features = NULL;
        OpenAPI_problem_details_free(problem_details);
        cJSON_Delete(copy_impl);
    }

    if (cause) {
        problem->cause = ogs_strdup(cause->cause().c_str());
    }

    if (message) {
        if (problem_type) {
            problem->type = ogs_strdup(problem_type.value().c_str());
            ogs_expect(problem->type);
        }

        if (invalid_params) {
            if (problem->invalid_params) {
                OpenAPI_lnode_t *node;
                OpenAPI_list_for_each(problem->invalid_params, node) {
                    OpenAPI_invalid_param_free(reinterpret_cast<OpenAPI_invalid_param_t*>(node->data));
                }
                OpenAPI_list_clear(problem->invalid_params);
            }
            if (invalid_params->size() > 0) {
                if (!problem->invalid_params) {
                    problem->invalid_params = OpenAPI_list_create();
                }
                for (const auto& [key, value] : invalid_params.value()) {
                    OpenAPI_invalid_param_t *invalid_param = OpenAPI_invalid_param_create(ogs_strdup(key.c_str()), ogs_strdup(value.c_str()));
                    OpenAPI_list_add(problem->invalid_params, invalid_param);
                }
            } else {
                if (problem->invalid_params) {
                    OpenAPI_list_free(problem->invalid_params);
                    problem->invalid_params = nullptr;
                }
            }
        }

        std::ostringstream ostr;
        ostr << "/" << message.serviceName() << "/" << message.apiVersion();
        for (size_t i = 0; i <= number_of_components; i++) {
            const char *path_comp = message.resourceComponent(i);
            if (!path_comp) break;
            ostr << "/" << path_comp;
        }
        problem->instance = ogs_strdup(ostr.str().c_str());
    }

    if (status) {
        problem->is_status = true;
        problem->status = status;
    }

    if (title) problem->title = ogs_strdup(title->c_str());
    if (detail) problem->detail = ogs_strdup(detail->c_str());

    send_problem(stream, problem, interface, app, allow_methods);
    return true;
}

std::string NfServer::resourceUri(Open5GSSBIStream &stream, const Open5GSSBIMessage &message,
                                  const std::vector<std::string> &components)
{
    ogs_sbi_server_t *server = ogs_sbi_server_from_stream(stream.ogsSBIStream());
    if (!server) return std::string();

    ogs_sbi_header_t header;
    memset(&header, 0, sizeof(header));

    std::string service_name(message.serviceName());
    std::string api_version(message.apiVersion());
    header.service.name = const_cast<char*>(service_name.c_str());
    header.api.version = const_cast<char*>(api_version.c_str());

    /* ogs_sbi_header_t carries a fixed number of components; anything beyond it would be dropped
       silently, so the caller is given an empty string instead of a truncated URI. */
    if (components.size() > OGS_SBI_MAX_NUM_OF_RESOURCE_COMPONENT) return std::string();
    for (size_t i = 0; i < components.size(); i++) {
        header.resource.component[i] = const_cast<char*>(components[i].c_str());
    }

    char *uri = ogs_sbi_server_uri(server, &header);
    if (!uri) return std::string();
    std::string result(uri);
    ogs_free(uri);
    return result;
}

std::shared_ptr<Open5GSSBIResponse> NfServer::newResponse(const std::optional<std::string> &location,
                                        const std::optional<std::string> &content_type,
                                        const std::optional<NfServer::time_type> &last_modified,
                                        const std::optional<std::string> &etag, int cache_control_max_age,
                                        const std::optional<std::string> &allow_methods,
                                        const std::optional<InterfaceMetadata> &interface, const AppMetadata &app)
{
    return std::shared_ptr<Open5GSSBIResponse>(new Open5GSSBIResponse(new_response(app, interface, location, content_type,
                                                                                   last_modified, etag, cache_control_max_age,
                                                                                   allow_methods)));
}

bool NfServer::refuseUnsupportedPatchDocument(Open5GSSBIRequest &request, Open5GSSBIStream &stream,
                                              size_t number_of_components, Open5GSSBIMessage &message,
                                              const AppMetadata &app,
                                              const std::optional<InterfaceMetadata> &interface)
{
    static const char patch_media_type[] = "application/merge-patch+json";

    std::string content_type(request.headerValue(OGS_SBI_CONTENT_TYPE, std::string()));
    if (content_type == patch_media_type) return false;

    std::ostringstream err;
    err << "Patch document \"" << content_type << "\" is not supported; send " << patch_media_type;
    ogs_error("%s", err.str().c_str());

    std::shared_ptr<Open5GSSBIResponse> response(newResponse(std::nullopt, "application/problem+json",
                                                             std::nullopt, std::nullopt, 0, std::nullopt,
                                                             interface, app));
    ogs_assert(response);
    /* The header is what tells a consumer which patch document to send instead, and clause 5.2.7.2
       requires it on exactly this refusal. */
    ogs_sbi_header_set(response->ogsSBIResponse()->http.headers, "Accept-Patch", patch_media_type);

    CJson problem(CJson::newObject());
    problem.set("title", CJson::newString("Unsupported Media Type"));
    problem.set("status", CJson::newNumber(OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE));
    problem.set("detail", CJson::newString(err.str()));
    problem.set("cause", CJson::newString(fiveg_mag_reftools::ProblemCause::UNSPECIFIED_MSG_FAILURE.cause()));
    std::string body(problem.serialise());
    populateResponse(response, body, OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE);
    ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));

    return true;
}

bool NfServer::sendOverloadError(Open5GSSBIStream &stream, const fiveg_mag_reftools::ProblemCause &cause, size_t number_of_components,
                                 const Open5GSSBIMessage &message, const AppMetadata &app, const std::optional<InterfaceMetadata> &interface,
                                 const std::string &detail, const std::optional<unsigned> &retry_after)
{
    std::shared_ptr<Open5GSSBIResponse> response(newResponse(std::nullopt, "application/problem+json", std::nullopt, std::nullopt, 0, std::nullopt, interface, app));
    ogs_assert(response);
    if (retry_after) {
        ogs_sbi_header_set(response->ogsSBIResponse()->http.headers, "Retry-After", std::to_string(*retry_after).c_str());
    }

    std::ostringstream instance;
    instance << "/" << message.serviceName() << "/" << message.apiVersion();
    for (size_t i = 0; i <= number_of_components; i++) {
        const char *path_comp = message.resourceComponent(i);
        if (!path_comp) break;
        instance << "/" << path_comp;
    }

    CJson problem(CJson::newObject());
    problem.set("title", CJson::newString(cause.reason()));
    problem.set("status", CJson::newNumber(cause.statusCode()));
    problem.set("detail", CJson::newString(detail));
    problem.set("cause", CJson::newString(cause.cause()));
    problem.set("instance", CJson::newString(instance.str()));
    populateResponse(response, problem.serialise(), cause.statusCode());
    return Open5GSSBIServer::sendResponse(stream, *response);
}

bool NfServer::sendRedirect(Open5GSSBIStream &stream, int status, const std::string &location, const std::optional<std::string> &target_nf_id_header,
                            const std::optional<InterfaceMetadata> &interface, const AppMetadata &app)
{
    if (!redirect::validStatus(status) || location.empty()) return false;

    std::shared_ptr<Open5GSSBIResponse> response(newResponse(location, "application/json", std::nullopt, std::nullopt, 0, std::nullopt, interface, app));
    ogs_assert(response);
    /* The header names the instance the request is redirected to, for a consumer that selects the service instance by its ID. */
    if (target_nf_id_header && !target_nf_id_header->empty()) {
        ogs_sbi_header_set(response->ogsSBIResponse()->http.headers, OGS_SBI_CUSTOM_TARGET_NF_ID, target_nf_id_header->c_str());
    }
    populateResponse(response, redirect::responseContent(), status);
    return Open5GSSBIServer::sendResponse(stream, *response);
}

/** Removes the Content-Encoding field from the request's headers, whatever the case of its name, once the body has been decoded: a second look at the
 * request has then no coding to decode again. */
static void drop_content_encoding(ogs_sbi_request_t *request)
{
    if (!request || !request->http.headers) return;
    for (auto hi = ogs_hash_first(request->http.headers); hi; hi = ogs_hash_next(hi)) {
        char *key = const_cast<char *>(static_cast<const char *>(ogs_hash_this_key(hi)));
        if (std::string_view(key).size() != std::string_view("content-encoding").size()) continue;
        std::string lowered;
        for (const char *ch = key; *ch; ch++) lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(*ch))));
        if (lowered != "content-encoding") continue;
        char *value = static_cast<char *>(ogs_hash_this_val(hi));
        ogs_hash_set(request->http.headers, key, strlen(key), nullptr);
        ogs_free(key);
        ogs_free(value);
        return;
    }
}

bool NfServer::refuseUnsupportedContentCoding(Open5GSSBIRequest &request, Open5GSSBIStream &stream,
                                              size_t number_of_components, Open5GSSBIMessage &message,
                                              const AppMetadata &app,
                                              const std::optional<InterfaceMetadata> &interface,
                                              size_t max_body_size)
{
    /* This NF decodes the gzip coding and no other, so a Content-Encoding other than gzip or identity names one it cannot read. A gzip body is
       decoded here, in place, so that every handler reads the document itself; the body is read no further than the largest this NF takes, which
       is what makes the limit hold for the document and not for the few octets it was coded into. Without the test for the unsupported codings the
       encoded octets reach the JSON parser and the request is refused as malformed JSON, which tells the sender to look at its document rather
       than at its Content-Encoding.

       Basis: 3GPP TS 29.500 V19.7.1, clause 6.9.2.1. */
    const std::string coding(request.headerValue("Content-Encoding", std::string()));
    if (coding.empty()) return false;

    std::string decoded;
    const contentcoding::RequestBody outcome =
        contentcoding::readRequestBody(coding, request.content(), request.contentLength(), max_body_size, decoded);

    switch (outcome) {
    case contentcoding::RequestBody::AsSent:
        return false;
    case contentcoding::RequestBody::Decoded: {
        ogs_sbi_request_t *ogs_request = request.ogsSBIRequest();
        if (ogs_request->http.content) ogs_free(ogs_request->http.content);
        ogs_request->http.content = static_cast<char *>(ogs_malloc(decoded.size() + 1));
        ogs_assert(ogs_request->http.content);
        memcpy(ogs_request->http.content, decoded.data(), decoded.size());
        ogs_request->http.content[decoded.size()] = '\0';
        ogs_request->http.content_length = decoded.size();
        drop_content_encoding(ogs_request);
        return false;
    }
    case contentcoding::RequestBody::TooLarge: {
        std::ostringstream err;
        err << "Request body in the content coding \"" << coding << "\" is larger than the maximum of " << max_body_size << " bytes once decoded";
        ogs_error("%s", err.str().c_str());
        ogs_assert(true == sendError(stream, requestlimit::maxJsonSizeExceeded(), number_of_components, message, app, interface, std::nullopt, err.str()));
        return true;
    }
    case contentcoding::RequestBody::Corrupt: {
        std::ostringstream err;
        err << "Request body is not valid in the content coding \"" << coding << "\"";
        ogs_error("%s", err.str().c_str());
        ogs_assert(true == sendError(stream, fiveg_mag_reftools::ProblemCause::INVALID_MSG_FORMAT, number_of_components, message, app, interface,
                                     std::nullopt, err.str()));
        return true;
    }
    case contentcoding::RequestBody::UnsupportedCoding:
        break;
    }

    /* RFC 9110 section 15.5.16: "Servers that fail a request due to an unsupported content coding
       ought to respond with a 415 (Unsupported Media Type) status and include an Accept-Encoding
       header field in that response, allowing clients to distinguish between issues related to
       content codings and media types." */
    std::ostringstream err;
    err << "Content coding \"" << coding << "\" is not supported; send the content as gzip or uncompressed";
    ogs_error("%s", err.str().c_str());

    std::shared_ptr<Open5GSSBIResponse> response(newResponse(std::nullopt, "application/problem+json",
                                                             std::nullopt, std::nullopt, 0, std::nullopt,
                                                             interface, app));
    ogs_assert(response);
    ogs_sbi_header_set(response->ogsSBIResponse()->http.headers, "Accept-Encoding", "gzip, identity");

    CJson problem(CJson::newObject());
    problem.set("title", CJson::newString("Unsupported Media Type"));
    problem.set("status", CJson::newNumber(OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE));
    problem.set("detail", CJson::newString(err.str()));
    problem.set("cause", CJson::newString(fiveg_mag_reftools::ProblemCause::UNSPECIFIED_MSG_FAILURE.cause()));
    std::string body(problem.serialise());
    populateResponse(response, body, OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE);
    ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
    return true;
}

std::shared_ptr<Open5GSSBIResponse> NfServer::populateResponse(std::shared_ptr<Open5GSSBIResponse> &response, const std::string &content, int status)
{
    response->contentLength(content.size());
    response->content(ogs_strdup(content.c_str()));
    response->status(status);
    return response;
}

void NfServer::populateUpdateResponse(std::shared_ptr<Open5GSSBIResponse> &response, const std::string &body, const updateresponse::Answer &answer)
{
    if (answer.preferenceApplied) {
        ogs_sbi_header_set(response->ogsSBIResponse()->http.headers, "Preference-Applied", answer.preferenceApplied->c_str());
    }
    populateResponse(response, answer.withContent ? body : std::string(), answer.status);
}

std::map<std::string, std::string> NfServer::makeInvalidParams(const std::string &param, const std::string &reason)
{
    std::map<std::string, std::string> retval;

    retval.insert(std::make_pair(std::string(param), std::string(reason)));

    return retval;
}

namespace {

/* Media types and their subtypes compare without regard to case, so the comparison carries the rule
   rather than each call lower-casing a copy first. CaseInsensitiveTraits is the codebase's own, used
   here so there is one definition of what case-insensitive means. */
using CIStringView = std::basic_string_view<char, MBSF_NAMESPACE_NAME(CaseInsensitiveTraits)<char> >;

CIStringView ci_view(std::string_view sv)
{
    return CIStringView(sv.data(), sv.size());
}

void trim_view(CIStringView &sv)
{
    const auto first = sv.find_first_not_of(ci_view(" \t"));
    if (first == CIStringView::npos) {
        sv = CIStringView();
        return;
    }
    sv.remove_prefix(first);
    const auto last = sv.find_last_not_of(ci_view(" \t"));
    sv.remove_suffix(sv.size() - (last + 1));
}

}  // namespace

bool NfServer::acceptsMediaType(const std::optional<std::string> &accept_header, const std::string &media_type)
{
    if (!accept_header.has_value() || accept_header->empty()) return true;

    const CIStringView wanted = ci_view(media_type);
    const CIStringView wanted_type = wanted.substr(0, wanted.find('/'));

    CIStringView remaining = ci_view(*accept_header);
    while (!remaining.empty()) {
        const auto comma = remaining.find(',');
        CIStringView range = remaining.substr(0, comma);
        remaining = (comma == CIStringView::npos) ? CIStringView() : remaining.substr(comma + 1);

        /* Everything from the first ';' is a parameter, q= among them. This NF has one representation
           to offer, so a relative preference cannot change the outcome; only whether a compatible
           range is present at all. */
        range = range.substr(0, range.find(';'));
        trim_view(range);
        if (range.empty()) continue;

        if (range == ci_view("*/*") || range == wanted) return true;

        /* A subtype wildcard matches when the type before the '/' matches and the subtype is '*'. */
        const auto slash = range.find('/');
        if (slash != CIStringView::npos && range.substr(slash + 1) == ci_view("*") &&
            range.substr(0, slash) == wanted_type) {
            return true;
        }
    }
    return false;
}

// NfServer class private methods

static Open5GSSBIResponse new_response(const NfServer::AppMetadata &app,
                                       const std::optional<NfServer::InterfaceMetadata> &interface,
                                       const std::optional<std::string> &location,
                                       const std::optional<std::string> &content_type,
                                       const std::optional<NfServer::time_type> &last_modified,
                                       const std::optional<std::string> &etag, int cache_control_max_age,
                                       const std::optional<std::string> &allow_methods)
{
    ogs_sbi_response_t *response = NULL;

    response = ogs_sbi_response_new();
    ogs_expect(response);

    if (content_type) {
        ogs_sbi_header_set(response->http.headers, "Content-Type", content_type->c_str());
    }

    if (location) {
        ogs_sbi_header_set(response->http.headers, "Location", location->c_str());
    }

    if (last_modified) {
        std::string modified(std::format("{:%a, %d %b %Y %H:%M:%S %Z}", std::chrono::time_point_cast<std::chrono::seconds>(last_modified.value())));
        ogs_sbi_header_set(response->http.headers, "Last-Modified", modified.c_str());
    }

    if (etag) {
        /* An entity-tag is a quoted string, and the value this is given is a bare hash.
           RFC 9110 section 8.8.3 gives the grammar as “opaque-tag = DQUOTE *etagc DQUOTE”, so an
           unquoted tag is not an entity-tag at all: a client comparing it against an If-Match or
           If-None-Match value it quoted, as the same section requires, never matches, and
           conditional requests silently do nothing.

           Quoted here rather than at each caller so every response carries a well formed tag, and
           a value that already carries its quotes, or is a weak tag, is left alone. */
        std::string etag_value(*etag);
        if (etag_value.size() < 2 || etag_value.front() != '"' || etag_value.back() != '"') {
            if (!(etag_value.size() > 2 && etag_value.compare(0, 2, "W/") == 0)) {
                etag_value = std::string("\"") + etag_value + "\"";
            }
        }
        ogs_sbi_header_set(response->http.headers, "ETag", etag_value.c_str());
    }

    if (cache_control_max_age > 0) {
        std::ostringstream response_cache_control;
        response_cache_control << "max-age=" << cache_control_max_age;
        ogs_sbi_header_set(response->http.headers, "Cache-Control", response_cache_control.str().c_str());
    }

    if (allow_methods) {
        ogs_sbi_header_set(response->http.headers, "Allow", allow_methods->c_str());
    }

    std::ostringstream server;

    server << app.serverName() << "/" << FIVEG_API_RELEASE << " ";
    if (interface) {
        server << "(info.title=" << interface->apiTitle() << "; info.version=" << interface->apiVersion() << ") ";
    }
    server << app.appName() << "/" << app.appVersion();

    /* The header of an NF is its type and its NF Instance ID, as the configuration asks.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.2. */
    std::optional<std::string> nf_instance_id;
    if (ogs_sbi_self() && ogs_sbi_self()->nf_instance && ogs_sbi_self()->nf_instance->id) nf_instance_id = std::string(ogs_sbi_self()->nf_instance->id);
    ogs_sbi_header_set(response->http.headers, "Server", nfserverheader::value(nfserverheader::mode(), nf_instance_id, server.str()).c_str());

    /* The response names the MBSF as its source. There is no request at hand here to name the destination from.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.3.2.21. */
    const std::optional<std::string> peer_info = peerinfo::value(nf_instance_id);
    if (peer_info) ogs_sbi_header_set(response->http.headers, peerinfo::HEADER, peer_info->c_str());

    return Open5GSSBIResponse(response);
}

static bool send_problem(Open5GSSBIStream &stream, OpenAPI_problem_details_t *problem,
                         const std::optional<NfServer::InterfaceMetadata> &interface, const NfServer::AppMetadata &app,
                         const std::optional<std::string> &allow_methods)
{
    Open5GSSBIMessage message(new ogs_sbi_message_t({}), true);;
    char *content_type = ogs_strdup("application/problem+json");
    message.contentType(content_type);
    message.problemDetails(problem);

    Open5GSSBIResponse response(build_response(message, problem->status, interface, app, allow_methods));

    Open5GSSBIServer::sendResponse(stream, response);
    ogs_free(content_type);

    return true;
}


static Open5GSSBIResponse build_response(Open5GSSBIMessage &message, int status,
                                           const std::optional<NfServer::InterfaceMetadata> &interface, const NfServer::AppMetadata &app,
                                           const std::optional<std::string> &allow_methods)
{
    Open5GSSBIResponse response(new_response(app, interface, std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, allow_methods));

    response.status(status);

    if (status != OGS_SBI_HTTP_STATUS_NO_CONTENT) {
        ogs_expect(true == build_content(&response.ogsSBIResponse()->http, message));
    }

    if (message.location()) {
        response.headerSet("Location", message.location());
    }
    if (message.cacheControl()) {
        response.headerSet("Cache-Control", message.cacheControl());
    }

    return response;
}

static bool build_content(ogs_sbi_http_message_t *http, Open5GSSBIMessage &message)
{
    ogs_assert(http);

    char *content = build_json(message);
    if (content) {
        http->content = content;
        http->content_length = strlen(content);
        if (message.contentType()) {
            ogs_sbi_header_set(http->headers, OGS_SBI_CONTENT_TYPE, message.contentType());
        } else {
            ogs_sbi_header_set(http->headers, OGS_SBI_CONTENT_TYPE, OGS_SBI_CONTENT_JSON_TYPE);
        }
    }

    return true;
}

static char *build_json(Open5GSSBIMessage &message)
{
    char *content = NULL;
    cJSON *item = NULL;

    if (message.problemDetails()) {
        item = OpenAPI_problem_details_convertToJSON(message.problemDetails());
        ogs_assert(item);
    }
    if (item) {
        content = cJSON_Print(item);
        ogs_assert(content);
        ogs_log_print(OGS_LOG_TRACE, "%s", content);
        cJSON_Delete(item);
    }

    return content;
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
*/
