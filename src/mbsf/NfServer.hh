#ifndef _MBSF_NF_SERVER_HH_
#define _MBSF_NF_SERVER_HH_
/*
 * License: 5G-MAG Public License (v1.0)
 * Author: Dev Audsin <dev.audsin@bbc.co.uk>
 * Copyright: (C) 2022-2025 British Broadcasting Corporation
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

#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/ProblemCause.hh"
#include "UpdateResponseRules.hh"

MBSF_NAMESPACE_START

class Open5GSSBIMessage;
class Open5GSSBIRequest;
class Open5GSSBIResponse;
class Open5GSSBIStream;

class NfServer {
public:
    using time_type = std::chrono::system_clock::time_point;

    class InterfaceMetadata {
    public:
        InterfaceMetadata(const std::string &api_title, const std::string &api_version);
        InterfaceMetadata(const char *api_title, const char *api_version);
        InterfaceMetadata(const InterfaceMetadata &);

        InterfaceMetadata() = delete;
        InterfaceMetadata(InterfaceMetadata &&) = delete;

        ~InterfaceMetadata();

        InterfaceMetadata &operator=(const InterfaceMetadata &);
        InterfaceMetadata &operator=(InterfaceMetadata &&) = delete;

        bool operator==(const InterfaceMetadata &other) const {
            return m_apiTitle == other.apiTitle() && m_apiVersion == other.apiVersion();
        };

        const std::string &apiTitle() const { return m_apiTitle; };
        const std::string &apiVersion() const { return m_apiVersion; };

    private:
        std::string m_apiTitle;
        std::string m_apiVersion;
    };

    class AppMetadata {
    public:
        AppMetadata(const std::string &app_name, const std::string &app_version, const std::string &server_name);
        AppMetadata(const char *app_name, const char *app_version, const char *server_name);

        AppMetadata() = delete;
        AppMetadata(AppMetadata &&) = delete;
        AppMetadata(const AppMetadata &) = delete;

        ~AppMetadata();

        AppMetadata &operator=(AppMetadata &&) = delete;
        AppMetadata &operator=(const AppMetadata &) = delete;

        const std::string &appName() const { return m_appName; };
        const std::string &appVersion() const { return m_appVersion; };
        const std::string &serverName() const { return m_serverName; };

        AppMetadata &appName(const std::string &app_name) { m_appName = app_name; return *this; };
        AppMetadata &appName(std::string &&app_name) { m_appName = std::move(app_name); return *this; };
        AppMetadata &appVersion(const std::string &app_version) { m_appVersion = app_version; return *this; };
        AppMetadata &appVersion(std::string &&app_version) { m_appVersion = std::move(app_version); return *this; };
        AppMetadata &serverName(const std::string &server_name) { m_serverName = server_name; return *this; };
        AppMetadata &serverName(std::string &&server_name) { m_serverName = std::move(server_name); return *this; };

    private:
        std::string m_appName;
        std::string m_appVersion;
        std::string m_serverName;
    };

    static const InterfaceMetadata nullInterfaceMetadata;

    static bool sendError(Open5GSSBIStream &stream, int status, size_t number_of_components,
                          const Open5GSSBIMessage &message, const AppMetadata &app,
                          const std::optional<InterfaceMetadata> &interface = std::nullopt,
                          const std::optional<std::string> &title = std::nullopt,
                          const std::optional<std::string> &detail = std::nullopt,
                          const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json = std::nullopt,
                          const std::optional<std::map<std::string,std::string> > &invalid_params = std::nullopt,
                          const std::optional<std::string> &problem_type = std::nullopt,
                          const std::optional<std::string> &allow_methods = std::nullopt);

    static bool sendError(Open5GSSBIStream &stream, const fiveg_mag_reftools::ProblemCause &cause, size_t number_of_components,
                          const Open5GSSBIMessage &message, const AppMetadata &app,
                          const std::optional<InterfaceMetadata> &interface = std::nullopt,
                          const std::optional<std::string> &title = std::nullopt,
                          const std::optional<std::string> &detail = std::nullopt,
                          const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json = std::nullopt,
                          const std::optional<std::map<std::string,std::string> > &invalid_params = std::nullopt,
                          const std::optional<std::string> &problem_type = std::nullopt,
                          const std::optional<std::string> &allow_methods = std::nullopt);

    /** The absolute URI of a resource served by the server that received this request.
     *
     * TS 29.580 V18.8.0 has each create respond “including an HTTP Location header field containing
     * the URI of the created resource”, and TS 29.500 V18.10.0 has a consumer take the apiRoot from
     * that header for later requests through an SCP. A path on its own carries no apiRoot, so it
     * cannot serve that purpose.
     *
     * The authority comes from the server the request arrived on, through its advertise address,
     * which is what that server tells the NRF it is reachable at.
     *
     * \param stream     The stream the request arrived on.
     * \param message    The request, for its service name and API version.
     * \param components The resource path components after the API version.
     * \return the absolute URI, or an empty string if the server cannot be identified.
     */
    static std::string resourceUri(Open5GSSBIStream &stream, const Open5GSSBIMessage &message,
                                   const std::vector<std::string> &components);

    static std::shared_ptr<Open5GSSBIResponse> newResponse(const std::optional<std::string> &location,
                                                           const std::optional<std::string> &content_type,
                                                           const std::optional<time_type> &last_modified,
                                                           const std::optional<std::string> &etag, int cache_control_max_age,
                                                           const std::optional<std::string> &allow_methods,
                                                           const std::optional<InterfaceMetadata> &interface,
                                                           const AppMetadata &app);

    static std::shared_ptr<Open5GSSBIResponse> populateResponse(std::shared_ptr<Open5GSSBIResponse> &response, const std::string &content, int status);

    /** Decode a request body in the gzip coding, and refuse one in a coding this NF does not decode.
     *
     * A request whose Content-Encoding is gzip has its body decoded in place (and the field removed), up to @p max_body_size octets; it returns false
     * and the handler reads the document as it would one sent without a coding. Answers 413 for a gzip body that decodes to more than that, 400 for
     * one that is not gzip, and 415 with an Accept-Encoding header naming what would have been accepted for any other coding, and returns true.
     * Returns false, having sent nothing, when the request carries no content coding or names the identity coding.
     */
    static bool refuseUnsupportedContentCoding(Open5GSSBIRequest &request, Open5GSSBIStream &stream,
                                               size_t number_of_components, Open5GSSBIMessage &message,
                                               const AppMetadata &app,
                                               const std::optional<InterfaceMetadata> &interface,
                                               size_t max_body_size);

    /** Refuse a PATCH whose request body is not a patch document this NF applies.
     *
     * Answers 415 with an Accept-Patch header naming what would have been accepted, and returns
     * true. Returns false, having sent nothing, when the Content-Type is
     * "application/merge-patch+json".
     *
     * TS 29.500 V18.10.0 clause 5.2.7.2: “If the HTTP PATCH method is rejected due to unsupported
     * patch document, the NF shall include the Accept-Patch header field set to the value of
     * supported patch document media types for a target resource i.e. to
     * "application/merge-patch+json" if the NF supports "JSON Merge Patch" and to
     * "application/json-patch+json" if the NF supports "JSON Patch".”
     *
     * This NF applies JSON Merge Patch and not JSON Patch, so the header names the one it applies.
     */
    static bool refuseUnsupportedPatchDocument(Open5GSSBIRequest &request, Open5GSSBIStream &stream,
                                               size_t number_of_components, Open5GSSBIMessage &message,
                                               const AppMetadata &app,
                                               const std::optional<InterfaceMetadata> &interface);

    /** Turn a request away for an overload, with the 429 or the 503 of the cause and the ProblemDetails that names it.
     *
     * \param cause       NF_CONGESTION_RISK, NF_SERVICE_CONGESTION_RISK, NF_CONGESTION or NF_SERVICE_CONGESTION.
     * \param detail      The reason, for the detail of the ProblemDetails.
     * \param retry_after The seconds for the Retry-After header field, which is left out when there are none.
     * \return true when the answer was sent.
     *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.4.2.1. */
    static bool sendOverloadError(Open5GSSBIStream &stream, const fiveg_mag_reftools::ProblemCause &cause, size_t number_of_components,
                                  const Open5GSSBIMessage &message, const AppMetadata &app, const std::optional<InterfaceMetadata> &interface,
                                  const std::string &detail, const std::optional<unsigned> &retry_after);

    /** Redirect a request to the same resource at another service instance, with a 307 or a 308.
     *
     * The answer carries the Location header with the URI of the resource at that instance, the 3gpp-Sbi-Target-Nf-Id header when that instance is named, and a
     * RedirectResponse that holds no attribute (the cause of the RedirectResponse is for the redirection of an SCP or a SEPP).
     *
     * \param stream               The stream the request arrived on.
     * \param status               307 (Temporary Redirect) or 308 (Permanent Redirect).
     * \param location             The URI of the resource at the other instance.
     * \param target_nf_id_header  The value of the 3gpp-Sbi-Target-Nf-Id header that names the other instance, when it is known (redirect::formatTargetNfId()).
     * \param interface            The API the request belongs to.
     * \param app                  The application, for the server header.
     * \return true when the answer was sent.
     */
    static bool sendRedirect(Open5GSSBIStream &stream, int status, const std::string &location, const std::optional<std::string> &target_nf_id_header,
                             const std::optional<InterfaceMetadata> &interface, const AppMetadata &app);

    /** Fill in the response to an update (PUT or PATCH) that succeeded, as the answer says: the representation with its status code, or no content with 204, and
     * the Preference-Applied header field when the request's Prefer header field was applied, see UpdateResponseRules.hh.
     * \param response The response, made with a content type only where @p answer has the content.
     * \param body     The representation.
     * \param answer   From updateresponse::answer(). */
    static void populateUpdateResponse(std::shared_ptr<Open5GSSBIResponse> &response, const std::string &body, const updateresponse::Answer &answer);

    static std::map<std::string, std::string> makeInvalidParams(const std::string &param, const std::string &reason);

    // TS 29.500 V18.10.0 table 5.2.7.1-1 marks HTTP 406 mandatory for GET, generically across the 5GC
    // SBI APIs (table 5.2.7.2-1 defines no named cause for it). RFC 9110 s12.5.1: "A request without
    // any Accept header field implies that the user agent will accept any media type in response" --
    // only present-and-incompatible Accept values make a response unacceptable. This checks whether
    // media_type (the single, fixed content type this NF is about to serve -- it never negotiates among
    // several) is compatible with one of accept_header's comma-separated media ranges, ignoring any
    // ";q=..."/other parameters (this NF has only one representation to offer, so relative preference
    // never changes the outcome, only presence/absence of a compatible range does).
    static bool acceptsMediaType(const std::optional<std::string> &accept_header, const std::string &media_type);

private:
    static bool __sendError(Open5GSSBIStream &stream, int status, const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                            size_t number_of_components,
                            const Open5GSSBIMessage &message, const AppMetadata &app,
                            const std::optional<InterfaceMetadata> &interface = std::nullopt,
                            const std::optional<std::string> &title = std::nullopt,
                            const std::optional<std::string> &detail = std::nullopt,
                            const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json = std::nullopt,
                            const std::optional<std::map<std::string,std::string> > &invalid_params = std::nullopt,
                            const std::optional<std::string> &problem_type = std::nullopt,
                            const std::optional<std::string> &allow_methods = std::nullopt);
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

#endif /* _MBSF_NF_SERVER_HH_ */
