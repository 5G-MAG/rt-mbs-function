#ifndef _MBS_F_ANNOUNCEMENT_BUNDLE_URL_HH_
#define _MBS_F_ANNOUNCEMENT_BUNDLE_URL_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: URLs of the announcement bundle of an Ingest Session
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://drive.google.com/file/d/1cinCiA778IErENZ3JN52VFW-1ffHpx7Z/view
 */

#include <cctype>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common.hh"
#include "LocatorName.hh"

MBSF_NAMESPACE_START

/** The two URLs under which the co-located server exposes the bundle of one Ingest Session.
 *
 * The same files are served on two paths because two reference points use them and the two name their server differently
 * (TS 26.517 V19.2.0 clause 8.2.3.3.2: "The product identifier token shall be set to the value MBSF." at MBS-1, and clause
 * 8.2.3.3.4: "The product identifier token shall be set to the value MBSAF." at MBS-11):
 * - the object locator that the MBSTF pulls for the announcement carousel, served by the MBS AF;
 * - the URL passed back to the MBS Application Provider, served by the MBSF. Clause 8A.2: "The format of URLs used to
 *   expose MBS User Service Announcement bundle at this reference point is left to implementation."
 */
namespace bundleurl {

/** Path prefix of the object locator (MBS-11). Not changed: it is the path the MBSF has always announced to the MBSTF. */
inline const std::string &objectLocatorPath()
{
    static const std::string path("/x-5gmag-service-announcements/v1/user-data-ingest-session/");
    return path;
}

/** Path prefix of the bundle at MBS-1. */
inline const std::string &mbs1Path()
{
    static const std::string path("/x-5gmag-service-announcements/v1/mbs-1/user-data-ingest-session/");
    return path;
}

/** The scheme of the co-located server's URLs: "https" when the server was configured with a certificate (TS 26.517 V19.3.0 clause
 * 8.2.1.1: "TLS [24] shall be supported on these interfaces"), "http" otherwise. */
inline const char *scheme(bool tls)
{
    return tls ? "https" : "http";
}

/** The object locator of an Ingest Session's bundle, as the MBSTF is given it. \p tls: the co-located server serves HTTPS. */
inline std::string objectLocator(const std::string &authority, const std::string &ingest_session_id, bool tls = false)
{
    return std::format("{}://{}{}{}", scheme(tls), authority, objectLocatorPath(), ingest_session_id);
}

/** The MBS-1 URL of an Ingest Session's bundle, from the authority of the co-located server, as a directory URL. Same string as
 * mbs1UrlFromObjectLocator() gives for objectLocator() of the same arguments. */
inline std::string mbs1Url(const std::string &authority, const std::string &ingest_session_id, bool tls = false)
{
    return std::format("{}://{}{}{}/", scheme(tls), authority, mbs1Path(), ingest_session_id);
}

/** The locator that the announcement gives the Session Description of a Distribution Session: the absolute URL under which the co-located server serves the document, the bundle
 * URL of the Ingest Session at MBS-1 and the name of the document below it (the key of the Distribution Session as one segment of a URL, and .sdp). Without the authority of a
 * co-located server there is no URL to be absolute against, and the locator is the name of the document, as the files of the document root are named. \p tls: the server
 * serves HTTPS.
 *  Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.4. */
inline std::string sessionDescriptionLocator(const std::string &authority, const std::string &ingest_session_id, const std::string &dist_session_key, bool tls = false)
{
    const std::string name = locatorname::segment(dist_session_key) + ".sdp";
    if (authority.empty()) return name;
    return mbs1Url(authority, ingest_session_id, tls) + name;
}

/** The MBS-5 URL of the announcement of a service, from the authority of the co-located server and the external service identifier. TS 26.517 V19.3.0 clause 9.2.2
 * gives it as {apiRoot}/3gpp-mbs-user-service-discovery/{apiVersion}/user-service-descriptions/{externalServiceId} for a single service; the identifier is a URL
 * and is escaped.
 *  Basis: 3GPP TS 26.517 V19.3.0, clause 9.2.2. */
inline std::string mbs5Url(const std::string &authority, const std::string &external_service_id, bool tls = false)
{
    std::string escaped;
    for (unsigned char c : external_service_id) {
        if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') escaped += static_cast<char>(c);
        else escaped += std::format("%{:02X}", static_cast<unsigned>(c));
    }
    return std::format("{}://{}/3gpp-mbs-user-service-discovery/v1/user-service-descriptions/{}", scheme(tls), authority, escaped);
}

/** The URLs that the notification of the User Service Announcement (statusEvent USER_SER_AD) gives, one for each notification, in the order MBS-1 (option 4a) and
 * MBS-5 (option 4b): those of the provisioned announcement modes whose URL is there to give.
 *  Basis: 3GPP TS 26.502 V19.6.0, clause 5.2. */
inline std::vector<std::string> notificationUrls(const std::optional<std::string> &mbs1_url, const std::optional<std::string> &mbs5_url)
{
    std::vector<std::string> urls;
    if (mbs1_url && !mbs1_url->empty()) urls.push_back(*mbs1_url);
    if (mbs5_url && !mbs5_url->empty() && (urls.empty() || urls.front() != *mbs5_url)) urls.push_back(*mbs5_url);
    return urls;
}

/** The MBS-1 URL of the bundle that an object locator names, or nothing when the locator is not one of ours. */
inline std::optional<std::string> mbs1UrlFromObjectLocator(std::string_view locator)
{
    const std::string_view marker(objectLocatorPath());
    const auto pos = locator.find(marker);
    if (pos == std::string_view::npos || !(locator.starts_with("http://") || locator.starts_with("https://"))) return std::nullopt;
    const std::string_view id = locator.substr(pos + marker.size());
    if (id.empty() || id.find('/') != std::string_view::npos) return std::nullopt;
    return std::format("{}{}{}/", locator.substr(0, pos), mbs1Path(), id);
}

} // namespace bundleurl

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_ANNOUNCEMENT_BUNDLE_URL_HH_ */
