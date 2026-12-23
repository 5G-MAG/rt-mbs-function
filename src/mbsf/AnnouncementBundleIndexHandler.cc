/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: AnnouncementBundleIndexHandler class
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * Author(s): David Waring <david.waring2@bbc.co.uk>
 * License: 5G-MAG Public License v1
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

#include <dirent.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <list>
#include <optional>
#include <string>
#include <vector>

#include "ogs-core.h"
#include "ogs-sbi.h"

#include "common.hh"
#include "ServiceAnnouncementMediaTypes.hh"
#include <DocrootHTTPRequestHandler.hh>
#include <HTTPResponse.hh>
#include <HTTPServer.hh>
#include "AnnouncementBundleResponse.hh"
#include "App.hh"
#include "ConditionalRequest.hh"
#include "Context.hh"
#include "MultipartMime.hh"
#include "UserDataIngSession.hh"
#include "UserServiceDiscoveryHttp.hh"
#include "hash.hh"

#include "AnnouncementBundleIndexHandler.hh"

HTTPXPP_NAMESPACE_USING(DocrootHTTPRequestHandler);
HTTPXPP_NAMESPACE_USING(HTTPResponse);
HTTPXPP_NAMESPACE_USING(HTTPServer);

MBSF_NAMESPACE_START

HTTPResponse AnnouncementBundleIndexHandler::makeResponseForDir(const std::string &dir_path, const std::string &url_path, const HTTPServer &server)
{
    return makeResponseForDir(dir_path, url_path, server, std::nullopt, std::nullopt);
}

HTTPResponse AnnouncementBundleIndexHandler::makeResponseForDir(const std::string &dir_path, const std::string &url_path, const HTTPServer &server,
                                                                const std::optional<std::string> &if_none_match,
                                                                const std::optional<std::string> &if_modified_since,
                                                                const std::optional<std::string> &accept_encoding)
{
    if (url_path == "/" || url_path.starts_with("/.")) {
        return server.makeResponse().statusCode(403);
    }

    std::filesystem::path dp(dir_path);
    if (!dp.has_filename()) dp = dp.parent_path();
    auto user_data_ing_sess_id = dp.filename().string();

    /* TS 26.517 V19.2.0 clause 8.2.3.4: a response of the MBSF at MBS-1 or the MBS AF at MBS-11 that carries a resource message body includes
       a strong entity tag, a modification timestamp and a Cache-Control max-age, and an endpoint that exposes GET
       supports If-None-Match and If-Modified-Since. The lifetime is the operator's userServiceDescriptionMaxAge, the
       period the MBS-5 retrieval of the same bundle states. The answer is made in AnnouncementBundleResponse.hh. */
    const std::string cache_control = discovery::cacheControlMaxAge(App::self().context()->cacheControl.UserServiceDescriptionMaxAge);

    try {
        auto user_dat_ing_session = UserDataIngSession::find(user_data_ing_sess_id);
        const auto filenames = user_dat_ing_session->getUserServiceAnnBundleFilesList();
        if (filenames.empty()) {
            return server.makeResponse().statusCode(404);
        }
        return bundleresponse::make(server, dp, filenames, cache_control, if_none_match, if_modified_since, accept_encoding);
    } catch (std::out_of_range &ex) {
        return server.makeResponse().statusCode(404);
    }
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
