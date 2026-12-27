/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: request handler of the announcement bundle paths
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://drive.google.com/file/d/1cinCiA778IErENZ3JN52VFW-1ffHpx7Z/view
 */

#include <filesystem>
#include <list>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>

#include "common.hh"
#include "AnnouncementBundleResponse.hh"
#include "App.hh"
#include "Context.hh"
#include "ContentCodingRules.hh"
#include "UserDataIngSession.hh"
#include "AnnouncementBundleCoding.hh"
#include "UserServiceDiscoveryHttp.hh"

#include "AnnouncementBundleRequestHandler.hh"

HTTPXPP_NAMESPACE_USING(HTTPRequest);
HTTPXPP_NAMESPACE_USING(HTTPResponse);
HTTPXPP_NAMESPACE_USING(HTTPServer);

MBSF_NAMESPACE_START

/** The bundle of the Ingest Session whose directory is @p dir, in the gzip coding. AnnouncementBundleIndexHandler::makeResponseForDir() answers the
 * request without a coding, with the same lookup of the parts of the bundle and the same lifetime.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.2. */
static HTTPResponse makeCodedBundleResponse(const std::filesystem::path &dir, const HTTPServer &server,
                                            const std::optional<std::string> &if_none_match,
                                            const std::optional<std::string> &if_modified_since,
                                            const std::optional<std::string> &accept_encoding)
{
    const std::string cache_control = discovery::cacheControlMaxAge(App::self().context()->cacheControl.UserServiceDescriptionMaxAge);
    try {
        auto user_dat_ing_session = UserDataIngSession::find(dir.filename().string());
        const auto filenames = user_dat_ing_session->getUserServiceAnnBundleFilesList();
        if (filenames.empty()) {
            return server.makeResponse().statusCode(404);
        }
        return bundleresponse::make(server, dir, filenames, cache_control, if_none_match, if_modified_since, accept_encoding);
    } catch (std::out_of_range &ex) {
        return server.makeResponse().statusCode(404);
    }
}

HTTPResponse AnnouncementBundleRequestHandler::doRequest(const HTTPRequest &request, const HTTPServer &server)
{
    HTTPResponse response = [&]() -> HTTPResponse {
        if (const auto id = bundleSessionId(request.url())) {
            /* The name has no slash and no leading dot and a symbolic link is not followed, so the directory is one of
               the docroot's own. Anything else, a missing directory included, is the docroot handler's to answer. */
            const std::filesystem::path dir = std::filesystem::path(m_docroot->docroot()) / *id;
            std::error_code ec;
            if (std::filesystem::symlink_status(dir, ec).type() == std::filesystem::file_type::directory) {
                const std::optional<std::string> accept_encoding(request.getHeaderFirst("Accept-Encoding"));
                if (contentcoding::gzipPreferred(accept_encoding)) {
                    return makeCodedBundleResponse(dir, server, request.getHeaderFirst("If-None-Match"),
                                                   request.getHeaderFirst("If-Modified-Since"), accept_encoding);
                }
                HTTPResponse uncoded = m_index->makeResponseForDir(dir.string() + "/", request.url(), server,
                                                                   request.getHeaderFirst("If-None-Match"),
                                                                   request.getHeaderFirst("If-Modified-Since"));
                /* The answer varies by Accept-Encoding whichever representation it is. Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.2. */
                if (uncoded.statusCode() == 200 || uncoded.statusCode() == 304) uncoded.setHeader("Vary", "Accept-Encoding");
                return uncoded;
            }
        }
        return m_docroot->doRequest(request, server);
    }();

    /* TS 26.517 V19.2.0 clause 8.2.3.4: a response that carries a resource message body includes "a predicted
       time-to-live period for the resource, conveyed in a Cache-Control: max-age response header". */
    bundleresponse::addCacheControlIfMissing(response,
                           discovery::cacheControlMaxAge(App::self().context()->cacheControl.UserServiceDescriptionMaxAge));

    return response;
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
