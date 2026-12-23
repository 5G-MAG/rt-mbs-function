#ifndef _MBSF_ANNOUNCEMENT_BUNDLE_RESPONSE_HH_
#define _MBSF_ANNOUNCEMENT_BUNDLE_RESPONSE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the answer for an announcement bundle
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <chrono>
#include <format>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <list>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <HTTPResponse.hh>
#include <HTTPServer.hh>

#include "common.hh"
#include "ConditionalRequest.hh"
#include "ContentCodingRules.hh"
#include "MultipartMime.hh"
#include "ServiceAnnouncementMediaTypes.hh"
#include "hash.hh"

MBSF_NAMESPACE_START

/** The answer for the bundle of an Ingest Session at MBS-1 and MBS-11, and the lifetime of the other answers of the same paths.
 *
 * What AnnouncementBundleIndexHandler and AnnouncementBundleRequestHandler do once they have the parts of the bundle and the lifetime to state, with
 * neither the application context nor a provisioned Ingest Session, so the answer can be exercised on its own.
 */
namespace bundleresponse {

/** The representation of a bundle that a request is answered with: its entity tag and, when the response is in the gzip coding, the coded body. */
struct Representation {
    std::string etag;                          //!< The strong entity tag of the representation.
    std::optional<std::vector<char>> coded;    //!< The body in the gzip coding, when the response is in it; otherwise the body of the bundle is sent as it is.
};

/** The representation of @p bundle for a request whose Accept-Encoding field value is @p accept_encoding.
 *
 * The gzip representation of the bundle has other octets than the identity one, so it has an entity tag of its own.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clauses 8.2.1.4 and 8.2.2.
 */
inline Representation represent(const MultipartMime &bundle, const std::vector<char> &tag_input, const std::optional<std::string> &accept_encoding)
{
    const std::string identity_etag(std::format("\"{}\"", calculate_hash(tag_input)));
    Representation representation;
    if (contentcoding::gzipPreferred(accept_encoding)) representation.coded = contentcoding::gzip(bundle.body());
    representation.etag = representation.coded ? contentcoding::gzipEntityTag(identity_etag) : identity_etag;
    return representation;
}

/** The answer for @p bundle, with its validators, or 304 when the request's conditions match them, in the gzip coding when the client accepts it.
 *
 * The entity tag is computed over the content of the parts (@p tag_input), not over the assembled body: MultipartMime picks a fresh random boundary for
 * every response, so a hash of the body would differ on every request for an unchanged bundle and no conditional request could match it.
 *
 * @param tag_input        What the entity tag is computed over, the parts in the order they were added.
 * @param newest           When the newest of the parts was last modified, which is when the resource was.
 * @param cache_control    The Cache-Control field value of the answer, with the lifetime of the resource.
 * @param accept_encoding  The Accept-Encoding field value of the request, when it has one.
 */
inline HTTPXPP_NAMESPACE_NAME(HTTPResponse) respond(const HTTPXPP_NAMESPACE_NAME(HTTPServer) &server, const MultipartMime &bundle,
                                                    const std::vector<char> &tag_input,
                                                    const std::optional<std::chrono::system_clock::time_point> &newest,
                                                    const std::string &cache_control,
                                                    const std::optional<std::string> &if_none_match,
                                                    const std::optional<std::string> &if_modified_since,
                                                    const std::optional<std::string> &accept_encoding)
{
    using HTTPXPP_NAMESPACE_NAME(HTTPResponse);

    /* A response of the MBS AF at MBS-11 or of the MBSF at MBS-1 that carries a resource message body includes a strong entity tag, a modification
       timestamp and a Cache-Control max-age, and the endpoint supports If-None-Match and If-Modified-Since. The entity tag has no weakness indicator.
       Basis: 3GPP TS 26.517 V19.3.0, clauses 8.2.1.4 and 8.2.3.4. */
    std::optional<std::string> last_modified;
    if (newest) last_modified = httpDate(*newest);

    /* The answer varies by Accept-Encoding whichever representation it is. Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.2. */
    const Representation representation = represent(bundle, tag_input, accept_encoding);
    const std::string &etag = representation.etag;
    const std::optional<std::vector<char>> &coded = representation.coded;

    if (getNotModified(if_none_match, if_modified_since, etag, last_modified)) {
        HTTPResponse not_modified = server.makeResponse();
        not_modified.addHeader("ETag", etag);
        not_modified.addHeader("Cache-Control", cache_control);
        not_modified.addHeader("Vary", "Accept-Encoding");
        if (last_modified) not_modified.addHeader("Last-Modified", *last_modified);
        not_modified.statusCode(304);
        return not_modified;
    }

    HTTPResponse resp = server.makeResponse(coded ? *coded : bundle.body());
    for (const auto &hdr : bundle.headers()) {
        resp.addHeader(hdr.first, hdr.second);
    }
    if (coded) resp.addHeader("Content-Encoding", "gzip");
    resp.addHeader("ETag", etag);
    resp.addHeader("Cache-Control", cache_control);
    resp.addHeader("Vary", "Accept-Encoding");
    if (last_modified) resp.addHeader("Last-Modified", *last_modified);
    resp.statusCode(200);

    return resp;
}

/** The bundle made of @p filenames in @p dir, with its validators, or 304 when the request's conditions match them (see respond()). */
inline HTTPXPP_NAMESPACE_NAME(HTTPResponse) make(const HTTPXPP_NAMESPACE_NAME(HTTPServer) &server, const std::filesystem::path &dir,
                                                 const std::list<std::string> &filenames, const std::string &cache_control,
                                                 const std::optional<std::string> &if_none_match,
                                                 const std::optional<std::string> &if_modified_since,
                                                 const std::optional<std::string> &accept_encoding = std::nullopt)
{
    MultipartMime bundle(MultipartMime::RELATED, USER_SERVICE_DESCRIPTIONS_MEDIA_TYPE);
    std::vector<char> tag_input;
    std::optional<std::chrono::system_clock::time_point> newest;

    for (const auto &filename : filenames) {
        bundle.addFile(dir, filename);
        std::ifstream part(dir / filename, std::ios::binary);
        if (part) {
            tag_input.insert(tag_input.end(), filename.begin(), filename.end());
            std::vector<char> bytes((std::istreambuf_iterator<char>(part)), std::istreambuf_iterator<char>());
            tag_input.insert(tag_input.end(), bytes.begin(), bytes.end());
        }
        std::error_code ec;
        auto when = std::filesystem::last_write_time(dir / filename, ec);
        if (ec) continue;
        auto sys = std::chrono::clock_cast<std::chrono::system_clock>(when);
        if (!newest || sys > *newest) newest = sys;
    }

    return respond(server, bundle, tag_input, newest, cache_control, if_none_match, if_modified_since, accept_encoding);
}

/** Gives a 200 or a 304 that has no Cache-Control the one of @p cache_control, which is how the files of the docroot get their lifetime. */
inline void addCacheControlIfMissing(HTTPXPP_NAMESPACE_NAME(HTTPResponse) &response, const std::string &cache_control)
{
    /* A response that carries a resource message body states the lifetime of the resource.
       Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.3.4. */
    if ((response.statusCode() == 200 || response.statusCode() == 304) && !response.getHeader("Cache-Control")) {
        response.addHeader("Cache-Control", cache_control);
    }
}

} // namespace bundleresponse

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_ANNOUNCEMENT_BUNDLE_RESPONSE_HH_ */
