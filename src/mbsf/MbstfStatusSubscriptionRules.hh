#ifndef _MBS_F_MBSTF_STATUS_SUBSCRIPTION_RULES_HH_
#define _MBS_F_MBSTF_STATUS_SUBSCRIPTION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the MBSF as consumer of the Nmbstf StatusSubscribe, StatusUnsubscribe and Retrieve operations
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

#include <algorithm>
#include <chrono>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "StatusNotifyContent.hh"
#include "utilities.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/DistSessionSubscription.h"
#include "openapi/model/StatusSubscribeReqData.h"

MBSF_NAMESPACE_START

/** What the MBSF sends to the MBSTF and reads from it when it uses the operations on the subscriptions of a Distribution Session, and the Retrieve of the
 * Distribution Session itself.
 *
 * Pure functions on the values they are given, so that the requests and the reading of the answers can be exercised without a live Open5GS.
 */
namespace mbstfstatussubscription {

/** Where the MBSF asks the MBSTF to notify the events of a Distribution Session: in the creation of the Distribution Session, or by a StatusSubscribe of its own. */
enum class Mode {
    WITH_CREATE,
    SEPARATE
};

/** The mode named by the configuration value "create" or "separate", nothing for any other value. */
inline std::optional<Mode> parseMode(const std::string &value)
{
    if (value == "create") return Mode::WITH_CREATE;
    if (value == "separate") return Mode::SEPARATE;
    return std::nullopt;
}

/** The path components of the Distribution Session resource at the MBSTF, the one that the Retrieve reads.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.5.1. */
inline std::vector<std::string> distSessionResource(const std::string &dist_session_id)
{
    return {"dist-sessions", dist_session_id};
}

/** The path components of the collection of the subscriptions of a Distribution Session, the resource that the StatusSubscribe posts to.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.3.4.2. */
inline std::vector<std::string> collectionResource(const std::string &dist_session_id)
{
    return {"dist-sessions", dist_session_id, "subscriptions"};
}

/** The path components of an individual subscription, the resource that the StatusUnsubscribe deletes.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 6.1.3.5.2. */
inline std::vector<std::string> subscriptionResource(const std::string &dist_session_id, const std::string &subscription_id)
{
    return {"dist-sessions", dist_session_id, "subscriptions", subscription_id};
}

/** The content of the StatusSubscribe request: the StatusSubscribeReqData that holds the subscription (the events, the notification URI and the optional
 * correlation id).
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
inline std::string requestContent(const std::shared_ptr<reftools::mbsf::DistSessionSubscription> &subscription)
{
    reftools::mbsf::StatusSubscribeReqData request;
    request.setSubscription(subscription);
    return request.toJSON(true).serialise();
}

/** The identifier of the subscription that the Location header of a 201 gives, empty when the Location is not a subscription of the Distribution Session.
 *
 * The Location holds the URI of the created resource, {apiRoot}/nmbstf-distSession/<apiVersion>/dist-sessions/{distSessionRef}/subscriptions/{subscriptionId};
 * a relative reference is read as well, and a query or a fragment is dropped.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
inline std::string subscriptionIdFromLocation(const std::string &location, const std::string &dist_session_id)
{
    std::string path(location);
    const size_t authority = path.find("://");
    if (authority != std::string::npos) {
        const size_t first_slash = path.find('/', authority + 3);
        path = (first_slash == std::string::npos) ? std::string() : path.substr(first_slash);
    }
    const size_t cut = path.find_first_of("?#");
    if (cut != std::string::npos) path.resize(cut);
    while (path.size() > 1 && path.back() == '/') path.pop_back();

    const std::string marker("/dist-sessions/" + dist_session_id + "/subscriptions/");
    const size_t at = path.rfind(marker);
    if (at == std::string::npos) return std::string();
    const std::string id(path.substr(at + marker.size()));
    if (id.empty() || id.find('/') != std::string::npos) return std::string();
    return id;
}

/** What the MBSTF answered to the StatusSubscribe. */
struct SubscribeAnswer {
    /** The MBSTF created the subscription and the answer says which. */
    bool created = false;
    /** The identifier of the subscription, for the StatusUnsubscribe. */
    std::string subscriptionId;
    /** The time after which the subscription becomes invalid, when the MBSTF gave one. */
    std::optional<std::string> expiryTime;
    /** The events that the MBSTF reports in the answer, as the content of a StatusNotify request, when it gave any: they are processed as a notification. */
    std::optional<fiveg_mag_reftools::CJson> reports;
    /** Why the answer is not a created subscription. */
    std::string problem;
};

/** Reads the answer to the StatusSubscribe: a 201 with the Location of the created resource and a StatusSubscribeRspData that gives the expiry time and
 * may give the events already reported.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
inline SubscribeAnswer readSubscribeAnswer(int status, const char *location, const std::string &content, const std::string &dist_session_id)
{
    SubscribeAnswer answer;
    if (status != 201) {
        answer.problem = "the MBSTF answered the subscription with status " + std::to_string(status);
        return answer;
    }
    answer.subscriptionId = subscriptionIdFromLocation(location ? location : "", dist_session_id);
    if (answer.subscriptionId.empty()) {
        answer.problem = location && *location ? "the Location header of the 201 is not a subscription of the Distribution Session"
                                               : "the 201 carries no Location header";
        return answer;
    }
    answer.created = true;
    if (content.empty()) return answer;
    try {
        const fiveg_mag_reftools::CJson body(fiveg_mag_reftools::CJson::parse(content));
        if (!body.isObject()) return answer;
        const fiveg_mag_reftools::CJson subscription(body.getObjectItemCaseSensitive("subscription"));
        if (subscription.isObject()) {
            const fiveg_mag_reftools::CJson expiry(subscription.getObjectItemCaseSensitive("expiryTime"));
            if (expiry.isString()) answer.expiryTime = std::string(expiry);
        }
        if (body.getObjectItemCaseSensitive("reportList").isObject()) {
            fiveg_mag_reftools::CJson reports(fiveg_mag_reftools::CJson::Null);
            if (!statusnotify::read(content, reports)) answer.reports = std::move(reports);
        }
    } catch (const std::exception &) {
        /* The subscription exists whether or not the rest of the content can be read. */
    }
    return answer;
}

/** The content of the StatusSubscribe request that updates a subscription: an array of PatchItem, one replace for each attribute of the DistSessionSubscription
 * that is changed, in the order in which the clause lists them (the notification URI, then the new expiration time). Empty when nothing is changed, as the array has
 * at least one item.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.3. */
inline std::string updateContent(const std::optional<std::string> &notify_uri, const std::optional<std::string> &expiry_time)
{
    fiveg_mag_reftools::CJson items(fiveg_mag_reftools::CJson::newArray());
    const auto replace = [&items](const char *path, const std::string &value) {
        fiveg_mag_reftools::CJson item(fiveg_mag_reftools::CJson::newObject());
        item.set("op", fiveg_mag_reftools::CJson::newString("replace"));
        item.set("path", fiveg_mag_reftools::CJson::newString(path));
        item.set("value", fiveg_mag_reftools::CJson::newString(value));
        items.append(std::move(item));
    };
    if (notify_uri) replace("/notifyUri", *notify_uri);
    if (expiry_time) replace("/expiryTime", *expiry_time);
    if (items.arraySize() == 0) return std::string();
    return items.serialise();
}

/** What the MBSTF answered to the update of a subscription. */
struct UpdateAnswer {
    /** The MBSTF updated the subscription. */
    bool updated = false;
    /** The MBSTF no longer holds the subscription, so the MBSF makes it again. */
    bool gone = false;
    /** The expiry time of the updated subscription, when the answer gives one. */
    std::optional<std::string> expiryTime;
    /** Why the answer is not an update. */
    std::string problem;
};

/** Reads the answer to the update of a subscription: a 200 with the updated DistSessionSubscription.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.3. */
inline UpdateAnswer readUpdateAnswer(int status, const std::string &content)
{
    UpdateAnswer answer;
    if (status == 404) {
        answer.gone = true;
        answer.problem = "the MBSTF does not hold the subscription";
        return answer;
    }
    if (status != 200) {
        answer.problem = "the MBSTF answered the update of the subscription with status " + std::to_string(status);
        return answer;
    }
    answer.updated = true;
    if (content.empty()) return answer;
    try {
        const fiveg_mag_reftools::CJson subscription(fiveg_mag_reftools::CJson::parse(content));
        if (!subscription.isObject()) return answer;
        const fiveg_mag_reftools::CJson expiry(subscription.getObjectItemCaseSensitive("expiryTime"));
        if (expiry.isString()) answer.expiryTime = std::string(expiry);
    } catch (const std::exception &) {
        /* The subscription is updated whether or not the content can be read. */
    }
    return answer;
}

/** The expiry time that the MBSF suggests for a subscription: the end of the schedule of its Ingest Session, the time up to which the notifications of the Distribution
 * Session are wanted. Nothing when the schedule has no end or the end has passed, and then the MBSTF is not told a time.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
inline std::optional<std::string> suggestedExpiryTime(const std::optional<std::chrono::system_clock::time_point> &end_of_schedule, const std::chrono::system_clock::time_point &now)
{
    if (!end_of_schedule || *end_of_schedule <= now) return std::nullopt;
    return time_point_to_iso8601_utc_str(*end_of_schedule);
}

/** The lifetime that the MBSTF granted to a subscription: the time from @p now to the expiry time it gave. Nothing when the expiry time cannot be read or is not
 * ahead.
 *  Basis: 3GPP TS 29.581 V19.3.0, Table 6.1.6.2.10-1. */
inline std::optional<std::chrono::seconds> grantedLifetime(const std::string &expiry_time, const std::chrono::system_clock::time_point &now)
{
    /* to_time_point_iso8601() applies the offset of the DateTime and gives the epoch for one that it cannot read. */
    const std::chrono::system_clock::time_point expiry(to_time_point_iso8601(expiry_time));
    if (expiry == std::chrono::system_clock::time_point{} || expiry <= now) return std::nullopt;
    return std::chrono::duration_cast<std::chrono::seconds>(expiry - now);
}

/** When a subscription with the given expiry is renewed: when a fifth of its lifetime is left, and at least a second before it expires. */
inline std::chrono::system_clock::time_point renewalTime(const std::chrono::system_clock::time_point &expiry, const std::chrono::seconds &lifetime)
{
    const std::chrono::seconds lead(std::max<std::chrono::seconds::rep>(1, lifetime.count() / 5));
    return expiry - lead;
}

/** The new expiration time that a renewal asks for: the lifetime that was granted, counted from @p now. */
inline std::string renewedExpiryTime(const std::chrono::system_clock::time_point &now, const std::chrono::seconds &lifetime)
{
    return time_point_to_iso8601_utc_str(now + lifetime);
}

/** Whether the answer to the StatusUnsubscribe means that the subscription is gone: the 204, or a 404 because the MBSTF no longer holds it, as it does not once
 * the Distribution Session has been released.
 *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.7.1. */
inline bool unsubscribed(int status)
{
    return status == 204 || status == 404;
}

} /* namespace mbstfstatussubscription */

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBSTF_STATUS_SUBSCRIPTION_RULES_HH_ */
