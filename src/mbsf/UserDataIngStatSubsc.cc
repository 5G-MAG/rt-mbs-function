/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: User Data Ingest Session Subscription class
 ******************************************************************************
 * Copyright: (C)2025-2026 British Broadcasting Corporation
 * Author(s): Dev Audsin <dev.audsin@bbc.co.uk>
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

#include <chrono>
#include <list>
#include <memory>
#include <string>
#include <utility> // for std::swap

#include <uuid/uuid.h>

#include "ogs-sbi.h" // include before "common.hh" to ensure correct logging domain

#include "common.hh"
#include "App.hh"
#include "ConditionalRequest.hh"
#include "NotificationOutcome.hh"
#include "EventNotificationRules.hh"
#include "hash.hh"
#include "ObjManifest.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBIStream.hh"
#include "DistributionSessionNotificationEvent.hh"
#include "UserDataIngSession.hh"
#include "LocalEvents.hh"
#include "UserDataIngSessionNotificationEvent.hh"
#include "openapi/model/MBSUserDataIngStatSubsc.h"
#include "openapi/model/MBSUserDataIngStatSubscPatch.h"
#include "openapi/model/MBSUserDataIngStatNotif.h"
#include "openapi/model/EventNotification.h"
#include "openapi/model/SubscribedEvent.h"
#include "openapi/model/Event.h"
#include "openapi/api/IndividualMBSUserDataIngestSessionDocumentApi-info.h"


#include "utilities.hh"

#include "UserDataIngStatSubsc.hh"
#include "NotificationOutcome.hh"
#include "RedirectRules.hh"
#include "StatusNotifyCallbackRules.hh"
#include "RequestLimitRules.hh"
#include "StatSubscCollectionRules.hh"
#include "StatSubscEventRules.hh"

using reftools::mbsf::Event;
using reftools::mbsf::EventNotification;
using fiveg_mag_reftools::ProblemCause;
using reftools::mbsf::SubscribedEvent;
using reftools::mbsf::MBSUserDataIngStatSubsc;
using reftools::mbsf::MBSUserDataIngStatSubscPatch;
using reftools::mbsf::MBSUserDataIngStatNotif;
using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;

MBSF_NAMESPACE_START

static const NfServer::InterfaceMetadata g_nmbsf_userdataingstatsubsc_api_metadata(
    NMBSF_MBS_UD_INGEST_API_NAME,
    NMBSF_MBS_UD_INGEST_API_VERSION
);

std::recursive_mutex UserDataIngStatSubsc::m_mutex;

static bool check_for_user_data_ing_session_and_distributions_sessions( CJson &subsc);
/* TS 29.500 V19.7.1 cl.5.2.7.2/table 5.2.7.1-1: 413 (Content Too Large), mandatory for PATCH and
 * POST; see UserService.cc's own copy of this helper for the full citation and the residual
 * shared-framework gap it does not close. */
static bool request_too_large(Open5GSSBIRequest &request, Open5GSSBIStream &stream, int path_segments,
                              Open5GSSBIMessage &message, const NfServer::AppMetadata &app_meta,
                              const std::optional<NfServer::InterfaceMetadata> &api);
static int notify_client_callback(int status, ogs_sbi_response_t *response, void *data);
static void send_model_error(const ModelException &err, Open5GSSBIStream &stream, int path_segments, Open5GSSBIMessage &message,
                             const NfServer::AppMetadata &app_meta, const std::optional<NfServer::InterfaceMetadata> &api,
                             const std::string &no_cause_reason, const std::string &log_prefix);


namespace {
    struct RequestData {
        ~RequestData() {};
        const UserDataIngStatSubsc *subscription;
        std::shared_ptr<Open5GSSBIRequest> request;
        /* The notification has been sent again to the URI of a redirection. */
        bool redirected = false;
    };
}

/* Constructors and Destructor */
 UserDataIngStatSubsc::UserDataIngStatSubsc(fiveg_mag_reftools::CJson &json, bool as_request)
    :m_userDataIngSession()
    ,m_generated()
    ,m_lastUsed()
    ,m_hash()
    ,m_subscriptionId()
    ,m_mbsUserDataIngStatSubsc(json, as_request)
    ,m_cache(new UserDataIngStatSubsc::CacheType{})

{
    ogs_uuid_t uuid;

    char id[OGS_UUID_FORMATTED_LENGTH + 1];

    ogs_uuid_get(&uuid);
    ogs_uuid_format(id, &uuid);

    m_generated = std::chrono::system_clock::now();
    m_lastUsed = m_generated;

    std::string json_str(json.serialise());
    m_hash = calculate_hash(std::vector<std::string::value_type>(json_str.begin(), json_str.end()));

    m_subscriptionId = std::string(id);

    setUserDataIngSession();
}

UserDataIngStatSubsc::UserDataIngStatSubsc(const std::weak_ptr<UserDataIngSession> &user_data_ing_session,
                                                                 CJson &json, bool as_request)
    :m_userDataIngSession(user_data_ing_session)
    ,m_subscriptionId()
    ,m_mbsUserDataIngStatSubsc(json, as_request)
    ,m_cache(new UserDataIngStatSubsc::CacheType{})
{
}

UserDataIngStatSubsc::UserDataIngStatSubsc(const std::weak_ptr<UserDataIngSession> &user_data_ing_session,
                                                                 const std::shared_ptr<MBSUserDataIngStatSubsc> &mbs_user_data_ing_stat_subsc)
    :m_userDataIngSession(user_data_ing_session)
    ,m_subscriptionId()
    ,m_mbsUserDataIngStatSubsc(*mbs_user_data_ing_stat_subsc)
    ,m_cache(new UserDataIngStatSubsc::CacheType{})
{
}

UserDataIngStatSubsc::UserDataIngStatSubsc(UserDataIngStatSubsc &&other)
    :m_userDataIngSession(std::move(other.m_userDataIngSession))
    ,m_subscriptionId(std::move(other.m_subscriptionId))
    ,m_mbsUserDataIngStatSubsc(std::move(other.m_mbsUserDataIngStatSubsc))
    ,m_cache(other.m_cache)
{
    other.m_cache = nullptr;
}

UserDataIngStatSubsc::UserDataIngStatSubsc(const UserDataIngStatSubsc &other)
    :m_userDataIngSession(other.m_userDataIngSession)
    ,m_subscriptionId(other.m_subscriptionId)
    ,m_mbsUserDataIngStatSubsc(other.m_mbsUserDataIngStatSubsc)
    ,m_cache(new UserDataIngStatSubsc::CacheType(*other.m_cache))
{
}

UserDataIngStatSubsc::~UserDataIngStatSubsc()
{
    if (m_cache) {
        delete m_cache;
        m_cache = nullptr;
    }
}

/* operators */
UserDataIngStatSubsc &UserDataIngStatSubsc::operator=(UserDataIngStatSubsc &&other)
{
    m_userDataIngSession = std::move(other.m_userDataIngSession);
    m_subscriptionId = std::move(other.m_subscriptionId);
    m_mbsUserDataIngStatSubsc = std::move(other.m_mbsUserDataIngStatSubsc);
    if (m_cache) delete m_cache;
    m_cache = other.m_cache;
    other.m_cache = nullptr;
    return *this;
}

UserDataIngStatSubsc &UserDataIngStatSubsc::operator=(const UserDataIngStatSubsc &other)
{
    m_userDataIngSession = other.m_userDataIngSession;
    m_subscriptionId = other.m_subscriptionId;
    m_mbsUserDataIngStatSubsc = other.m_mbsUserDataIngStatSubsc;
    *m_cache = *other.m_cache;
    return *this;
}

bool UserDataIngStatSubsc::operator==(const UserDataIngStatSubsc &other) const
{
    //if (m_distributionSession != other.m_distributionSession) return false;
    if (m_subscriptionId != other.m_subscriptionId) return false;
    if (m_mbsUserDataIngStatSubsc != other.m_mbsUserDataIngStatSubsc) return false;
    return true;
}

CJson UserDataIngStatSubsc::json(bool as_request = false) const
{
    return m_mbsUserDataIngStatSubsc.toJSON(as_request);
}


const std::string UserDataIngStatSubsc::notifyUri() const
{
    std::string notify_uri = m_mbsUserDataIngStatSubsc.getNotifUri();
    if (notify_uri.empty()) {
        static const std::string empty{};
        return empty;
    }
    return notify_uri;
}

UserDataIngStatSubsc &UserDataIngStatSubsc::modify(CJson &json, bool as_request)
{
    //std::shared_ptr<MBSUserDataIngStatSubscPatch> mbs_user_data_ing_stat_subsc_patch = nullptr;
    //mbs_user_data_ing_stat_subsc_patch.reset(new MBSUserDataIngStatSubscPatch(json, as_request));
    MBSUserDataIngStatSubscPatch mbs_user_data_ing_stat_subsc_patch(json, as_request);
    /* The events of a modification are held to the rule of a creation, before anything is changed.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.8. */
    if (mbs_user_data_ing_stat_subsc_patch.getEventSubscs().has_value()) {
        statsubscevents::requireDistSessionIds(mbs_user_data_ing_stat_subsc_patch.getEventSubscs().value());
    }
    if (mbs_user_data_ing_stat_subsc_patch.getEventSubscs().has_value()) {
        m_mbsUserDataIngStatSubsc.setEventSubscs(mbs_user_data_ing_stat_subsc_patch.getEventSubscs().value());
    }
    if (mbs_user_data_ing_stat_subsc_patch.getNotifUri().has_value()) {
        m_mbsUserDataIngStatSubsc.setNotifUri(mbs_user_data_ing_stat_subsc_patch.getNotifUri().value());
    }

    resetEventSubscriptions();
    processEventSubscs();
    resetClient();
    return *this;
}

UserDataIngStatSubsc &UserDataIngStatSubsc::update(CJson &json, bool as_request)
{
    MBSUserDataIngStatSubsc tmp(json, as_request);

    if (tmp.getMbsIngSessionId() != m_mbsUserDataIngStatSubsc.getMbsIngSessionId()) {
        throw ModelException("Cannot update MBSUserDataIngStatSubsc.mbsIngSessionId", "UserDataIngStatSubsc", "mbsIngSessionId", ProblemCause::MODIFICATION_NOT_ALLOWED);
    }

    /* The events of a replacement are held to the rule of a creation, before anything is changed.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.8. */
    statsubscevents::requireDistSessionIds(tmp.getEventSubscs());

    std::swap(m_mbsUserDataIngStatSubsc, tmp);
    resetEventSubscriptions();
    processEventSubscs();
    resetClient();
    return *this;
}


void UserDataIngStatSubsc::setUserDataIngSession()
{
    const std::string &mbs_data_ing_session_id = m_mbsUserDataIngStatSubsc.getMbsIngSessionId();
    m_userDataIngSession = UserDataIngSession::find(mbs_data_ing_session_id);
}

std::shared_ptr< EventNotification > UserDataIngStatSubsc::makeEventNotification(std::shared_ptr< Event > event, std::string time_stamp,
                std::optional<std::string > mbs_dist_session_id, std::optional<std::string > status_add_info,
                std::shared_ptr< reftools::mbsf::MbsSessionId > mbs_session_id) const
{
    return eventnotification::make(event, time_stamp, mbs_dist_session_id, status_add_info, mbs_session_id);
}

std::shared_ptr<MBSUserDataIngStatNotif > UserDataIngStatSubsc::makeMbsUserDataIngStatNotif(std::list<std::shared_ptr< EventNotification > > event_notifications) const
{
    using NotifType = reftools::mbsf::MBSUserDataIngStatNotif::EventNotifsType;

    NotifType event_notifs;
    event_notifs.clear();

    std::shared_ptr<MBSUserDataIngStatNotif > mbs_user_data_ing_stat_notif = nullptr;
    mbs_user_data_ing_stat_notif.reset(new MBSUserDataIngStatNotif());
    mbs_user_data_ing_stat_notif->setMbsIngSessionId(m_mbsUserDataIngStatSubsc.getMbsIngSessionId());

    for (const auto &event_notification : event_notifications) {
        event_notifs.emplace_back(std::optional<std::shared_ptr<EventNotification>>(event_notification));
    }


    mbs_user_data_ing_stat_notif->setEventNotifs(std::move(event_notifs));

    return mbs_user_data_ing_stat_notif;
}

void UserDataIngStatSubsc::sendNotifications() const
{
    if (!m_cache) return; /* being destroyed */

    ogs_debug("UserDataIngStatSubsc[%p]: Sending notifications", this);
    const auto &notify_uri = m_mbsUserDataIngStatSubsc.getNotifUri();
    if (!notify_uri.empty()) {
        ogs_debug("UserDataIngStatSubsc[%p]: notify URL = %s", this, notify_uri.c_str());
        std::list<std::shared_ptr< EventNotification > > event_notifications = makeEventNotifications();
        if (!event_notifications.empty()) {
            {
                ogs_debug("UserDataIngStatSubsc[%p]: building notify request", this);
                std::shared_ptr<MBSUserDataIngStatNotif > stat_notif = makeMbsUserDataIngStatNotif(event_notifications);
                CJson json = stat_notif->toJSON(true);
                std::string body(json.serialise());
                ogs_debug("UserDataIngStatSubsc[%p]: SENDING: %s", this, body.c_str());

            }
            ogs_debug("UserDataIngStatSubsc[%p]: have events to send", this);
            if (!m_cache->client) {
                ogs_debug("UserDataIngStatSubsc[%p]: create new client", this);
                m_cache->notifyUri = notify_uri;
                m_cache->client.reset(new Open5GSSBIClient(notify_uri));
            }
            ogs_debug("UserDataIngStatSubsc[%p]: building notify request", this);
            std::shared_ptr<MBSUserDataIngStatNotif > stat_notif = makeMbsUserDataIngStatNotif(event_notifications);
            CJson json = stat_notif->toJSON(true);
            std::string body(json.serialise());
            ogs_debug("UserDataIngStatSubsc[%p]: sending: %s", this, body.c_str());
            static const std::string api_version(std::format("{}/{}", MBSUserDataIngStatNotif::apiName, MBSUserDataIngStatNotif::apiVersion));
            /* The request carries the 3gpp-Sbi-Callback header field, see StatusNotifyCallbackRules.hh. */
            std::shared_ptr<Open5GSSBIRequest> request = statusnotify::newRequest(notify_uri, api_version, body);
            RequestData *data = new RequestData{this, request};
            request->setOwner(false);
            m_cache->client->sendRequest(notify_client_callback, request, data);
        }
    }
}

void UserDataIngStatSubsc::resetClient()
{
    if (!m_cache) return;
    const auto &notify_uri = m_mbsUserDataIngStatSubsc.getNotifUri();
    if (!notify_uri.empty() && !m_cache->notifyUri.empty() && m_cache->client) {
        m_cache->notifyUri = notify_uri;
        m_cache->client.reset(new Open5GSSBIClient(notify_uri));
    }
}

bool UserDataIngStatSubsc::followNotificationRedirect(int status, const char *location, const char *target_nf_id, const std::string &content,
                                                      const std::string &sent_uri, const std::string &body, bool redirected)
{
    if (!m_cache) return false;
    const std::optional<redirect::Follow> follow(redirect::follow(status, location, target_nf_id, content, sent_uri, redirected));
    if (!follow) return false;

    ogs_info("UserDataIngStatSubsc[%p]: the notification receiver redirected the notification of %s with %d to %s%s%s", this, sent_uri.c_str(), status,
             follow->uri.c_str(), follow->target ? ", to NF instance " : "", follow->target ? follow->target->nfInstanceId.c_str() : "");

    Open5GSSBIClient *client = nullptr;
    try {
        if (follow->permanent) {
            /* The notification receiver has a new URI, which is where the subscription notifies from now on. */
            m_mbsUserDataIngStatSubsc.setNotifUri(follow->uri);
            m_cache->notifyUri = follow->uri;
            m_cache->client.reset(new Open5GSSBIClient(follow->uri));
            client = m_cache->client.get();
        } else {
            std::unique_ptr<Open5GSSBIClient> &slot = m_cache->redirectClients[redirect::authorityOf(follow->uri)];
            if (!slot) slot.reset(new Open5GSSBIClient(follow->uri));
            client = slot.get();
        }
    } catch (const std::exception &ex) {
        ogs_error("UserDataIngStatSubsc[%p]: no client for %s: %s", this, follow->uri.c_str(), ex.what());
        return false;
    }

    static const std::string api_version(std::format("{}/{}", MBSUserDataIngStatNotif::apiName, MBSUserDataIngStatNotif::apiVersion));
    std::shared_ptr<Open5GSSBIRequest> request = statusnotify::newRequest(follow->uri, api_version, body);
    RequestData *data = new RequestData{this, request, true};
    request->setOwner(false);
    client->sendRequest(notify_client_callback, request, data);
    return true;
}

void UserDataIngStatSubsc::checkAndSetUserDataIngSessStartedTerminatedEvent(std::shared_ptr<UserDataIngSession> user_data_ing_session) const
{
    if (!user_data_ing_session) return;
    const std::string &user_data_ing_session_id = user_data_ing_session->userDataIngSessionId();
    const std::map<std::string, std::shared_ptr<UserDataIngStatSubsc> > &user_data_ing_stat_subscs = App::self().context()->userDataIngStatSubscs();
    for(const auto &user_data_ing_stat_subsc : user_data_ing_stat_subscs) {
        const std::shared_ptr<UserDataIngStatSubsc> &stat_subsc = user_data_ing_stat_subsc.second;
        const std::string &id = stat_subsc->userDataIngSessionId();
        if (user_data_ing_session_id == id && user_data_ing_session->checkIfAllMBSDistributionSessionsEstablished()) {

            std::shared_ptr< Event > event = nullptr;
            event.reset(new Event());
            *event = Event::VAL_USER_DATA_ING_SESS_STARTED;

            /* Stamped when the session was seen to be established, which is the moment this
               branch is reached: checkIfAllMBSDistributionSessionsEstablished() above is what
               makes it true.

               It used to be stamped with the time of the latest DIST_SESS_STARTING among the
               Distribution Sessions, which is when they began starting and so is earlier than the
               Ingest Session's own STARTING event. A subscriber to both therefore read STARTED
               about 15 ms before STARTING, which reverses what the two mean. TS 29.580 V18.8.0
               table 6.2.6.3.4-1 gives USER_DATA_ING_SESS_STARTING as “Indicates that the MBS User
               Data Ingest Session is starting.” and USER_DATA_ING_SESS_STARTED as “Indicates that
               the MBS User Data Ingest Session established.”, so one cannot precede the other.

               DIST_SESS_STARTED would be the event to take a time from, being the established one
               rather than the starting one, but nothing records it: switching to it removed the
               STARTED notification altogether, the timepoint being absent and the guard around it
               suppressing the event. */
            stat_subsc->setSubscribedEventTime(event, DateTime::clock::now());
            user_data_ing_session->resetMBSDistributionSessionsEstablishedFlag();
        }
        if (user_data_ing_session_id == id && user_data_ing_session->checkIfAllMBSDistributionSessionsTerminated()) {

            std::shared_ptr< Event > ev = nullptr;
            ev.reset(new Event());


            std::shared_ptr< Event > e = nullptr;
            e.reset(new Event());

            *e = Event::VAL_SESSION_TERMINATED;

            *ev = Event::VAL_USER_DATA_ING_SESS_TERMINATED;

            std::optional<SubscribedEvents::DateTime> tp = user_data_ing_session->timeOfLatestDistributionSessionEvent(SubscribedEvents::DIST_SESS_TERMINATED);
            if (tp.has_value()) {
                stat_subsc->setSubscribedEventTime(ev, tp.value());
                stat_subsc->setSubscribedEventTime(e, tp.value());
                user_data_ing_session->resetMBSDistributionSessionsTerminatedFlag();
            }
        }

    }
}

/* The events TS 29.580 V18.8.0 table 6.2.6.3.4-1 marks with the applicability MBSEventsExt.
   TS 29.500 V18.10.0 clause 6.6.2: "Such attributes or enumerated values shall only be sent and such
   procedures shall only be applied if the corresponding feature is supported." The MBS User Data
   Ingest Status Subscription carries no suppFeat of its own (table 6.2.6.2.7-1), so the feature that
   governs is the one negotiated for the Ingest Session the subscription names. */
static bool event_needs_mbs_events_ext(const std::shared_ptr< Event > &status_event)
{
    if (!status_event) return false;
    switch (status_event->getValue()) {
    case Event::VAL_SESSION_STARTED:
    case Event::VAL_SESSION_RELEASED:
    case Event::VAL_DIST_SESS_ACTIVATED:
    case Event::VAL_DIST_SESS_EST_FAILURE:
    case Event::VAL_USER_SER_AD:
        return true;
    default:
        return false;
    }
}

std::list<std::shared_ptr< EventNotification > > UserDataIngStatSubsc::makeEventNotifications() const
{
    std::list<std::shared_ptr< EventNotification > > result;
    std::shared_ptr<UserDataIngSession> user_data_ing_session(m_userDataIngSession.lock());

    if (m_cache && user_data_ing_session) {
        //std::list<std::optional<std::shared_ptr< SubscribedEvent > >
        const reftools::mbsf::MBSUserDataIngStatSubsc::EventSubscsType &subscribed_events = m_mbsUserDataIngStatSubsc.getEventSubscs();
        for (const auto &subscribed_event : subscribed_events) {
            if (!subscribed_event) continue;
            std::shared_ptr<SubscribedEvent> subsc_event = *subscribed_event;
            if (!subsc_event) continue;
            if (event_needs_mbs_events_ext(subsc_event->getStatusEvent()) &&
                !user_data_ing_session->mbsEventsExtNegotiated()) continue;
            /*
            if (SubscribedEvents::isSubscribedEventNotificationStimulatedByMbsf(subsc_event->getStatusEvent()))
            {
                const std::optional<SubscribedEvents::DateTime> &timepoint = m_cache->lastReportedEventTimes.timepointForSubscribedEvent(subsc_event->getStatusEvent());
                if (!timepoint.has_value()) continue;
                const std::string &timestamp = time_point_to_iso8601_utc_str(timepoint.value());
                std::shared_ptr< EventNotification > notification = makeEventNotification(subsc_event->getStatusEvent(), timestamp, std::nullopt, std::nullopt);
                result.push_back(std::move(notification));
            }
            */
            checkAndSetUserDataIngSessStartedTerminatedEvent(user_data_ing_session);

            if (SubscribedEvents::isSubscribedEventNotificationStimulatedByMbsf(subsc_event->getStatusEvent()) &&
                            m_subscribedEventTimestamps.isUpdated(subsc_event->getStatusEvent(), m_cache->lastReportedEventTimes))

            {

                const std::pair<std::optional<SubscribedEvents::DateTime>, std::optional<std::string>> &subs_event = m_subscribedEventTimestamps.timepointForSubscribedEvent(subsc_event->getStatusEvent());
                if (!subs_event.first.has_value()) continue;
                auto evt = m_cache->lastReportedEventTimes.subscribedEventType(subsc_event->getStatusEvent());
                if (evt) {
                    *evt = subs_event;
                }
                const std::string &timestamp = time_point_to_iso8601_utc_str(subs_event.first.value());
                std::shared_ptr< EventNotification > notification = makeEventNotification(subsc_event->getStatusEvent(), timestamp, std::nullopt, subs_event.second);
                result.push_back(std::move(notification));
            }

            const std::optional<std::string > &mbs_dist_session_id = subsc_event->getMbsDistSessionId();
            if (!mbs_dist_session_id.has_value()) continue;
            const std::string &dist_session_id = mbs_dist_session_id.value();
            const std::shared_ptr< Event > status_event= subsc_event->getStatusEvent();
            if (!status_event) continue;

            std::shared_ptr< UserDataIngSession::ContextData > context_data = user_data_ing_session->getDistributionSessionInfoData(dist_session_id);
            /* get list of registered events from the DistributionSession in the User Data Ing Session */
            const auto &dist_sess_event_timestamps = context_data->distributionSessionInfo->eventTimestamps();
            if (dist_sess_event_timestamps.isUpdated(status_event, m_cache->lastReportedEventTimes)) {
                const std::pair<std::optional<SubscribedEvents::DateTime>, std::optional<std::string>> &time_point = dist_sess_event_timestamps.timepointForSubscribedEvent(subsc_event->getStatusEvent());
                if (!time_point.first.has_value()) continue;
                // get pointer to the appropriate variable std::optional<SubscribedEvents::DateTime> *;
                auto p = m_cache->lastReportedEventTimes.subscribedEventType(subsc_event->getStatusEvent());
                if (p) {
                    *p = time_point;
                }
                const std::string &time_stamp = time_point_to_iso8601_utc_str(time_point.first.value());
                /* TS 29.580 V18.8.0 table 6.2.6.2.10-1, row statusAddInfo: "Represents additional
                   information on the reported MBS User Data Ingest Session Status event within the
                   "statusEvent" attribute." It is recorded beside the timepoint, so it is reported
                   with it; discarding it here loses whatever the event carried. */
                std::shared_ptr< EventNotification > event_notification = makeEventNotification(status_event, time_stamp, dist_session_id, time_point.second, context_data->distributionSessionInfo->getMbsSessionId());
                result.push_back(std::move(event_notification));
            }
        }

    }
    return result;

}

static bool request_too_large(Open5GSSBIRequest &request, Open5GSSBIStream &stream, int path_segments,
                              Open5GSSBIMessage &message, const NfServer::AppMetadata &app_meta,
                              const std::optional<NfServer::InterfaceMetadata> &api)
{
    const std::size_t max_size = requestlimit::maximum(App::self().context()->maxRequestBodySize);
    if (request.contentLength() <= max_size) return false;

    std::ostringstream err;
    err << "Request body of " << request.contentLength() << " bytes exceeds the maximum of " << max_size << " bytes";
    ogs_error("%s", err.str().c_str());
    ogs_assert(true == NfServer::sendError(stream, requestlimit::maxJsonSizeExceeded(), path_segments, message,
                                            app_meta, api, std::nullopt, err.str()));
    return true;
}

static bool check_for_user_data_ing_session_and_distributions_sessions(CJson &subsc)
{
    std::shared_ptr<MBSUserDataIngStatSubsc> mbs_user_data_ing_stat_subsc = nullptr;
    std::shared_ptr<UserDataIngSession> ing_session = nullptr;
    mbs_user_data_ing_stat_subsc.reset(new MBSUserDataIngStatSubsc(subsc, true));
    /* An event of a Distribution Session is subscribed to with the Distribution Session named, else it could never be reported.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.8. */
    statsubscevents::requireDistSessionIds(mbs_user_data_ing_stat_subsc->getEventSubscs());
    const std::string &mbs_user_data_ing_session_id = mbs_user_data_ing_stat_subsc->getMbsIngSessionId();
    try {
        ing_session = UserDataIngSession::find(mbs_user_data_ing_session_id);
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << mbs_user_data_ing_session_id << "] does not exist.";
        ogs_error("%s", err.str().c_str());
        return false;
    }

    const reftools::mbsf::MBSUserDataIngStatSubsc::EventSubscsType &subscribed_events = mbs_user_data_ing_stat_subsc->getEventSubscs();
    for (const auto &subscribed_event : subscribed_events) {
        if (!subscribed_event) continue;
        std::shared_ptr<SubscribedEvent> subsc_event = *subscribed_event;
        if (!subsc_event) continue;
        const std::optional<std::string > mbs_dist_session_id = subsc_event->getMbsDistSessionId();
        if (!mbs_dist_session_id.has_value()) continue;
        std::shared_ptr< UserDataIngSession::ContextData > context_data = ing_session->getDistributionSessionInfoData(mbs_dist_session_id.value());
        if (!context_data) return false;
    }
    return true;
}

static int notify_client_callback(int status, ogs_sbi_response_t *response, void *data)
{
    //ogs_event_t *e = ogs_event_new(OGS_EVENT_SBI_CLIENT);
    ogs_event_t *e = nullptr;
    int rv;
    RequestData *req_data = reinterpret_cast<RequestData*>(data);

    e = ogs_event_new(OGS_EVENT_SBI_CLIENT);
    ogs_assert(e);
    e->sbi.request = req_data->request->ogsSBIRequest();
    e->sbi.response = response;
    e->sbi.data = data;
    e->sbi.state = status;

    if (status != OGS_OK) {
        ogs_log_message(status == OGS_DONE ? OGS_LOG_DEBUG : OGS_LOG_WARN, 0,
                        "MBSUserDataIngStatNotif failed [%d]", status);
        if(req_data) {
            if(req_data->request) {
                req_data->request->setOwner(true);
                req_data->request.reset();
            }
            delete req_data;
        }
        if(response) ogs_sbi_response_free(response);
        if(e) ogs_event_free(e);
        return OGS_ERROR;
    } else {
        ogs_assert(response);
    }

    rv = ogs_queue_push(ogs_app()->queue, e);
    if (rv != OGS_OK) {
        ogs_error("ogs_queue_push() failed:%d", (int)rv);
        ogs_sbi_response_free(response);
        ogs_event_free(e);
        return OGS_ERROR;
    }

    return OGS_OK;
}

bool UserDataIngStatSubsc::processEvent(Open5GSEvent &event)
{

    const NfServer::InterfaceMetadata &nmbsf_mbs_userdataingstatsubsc_api = g_nmbsf_userdataingstatsubsc_api_metadata;
    const NfServer::AppMetadata &app_meta = App::self().mbsfAppMetadata();

    switch (event.id()) {
    case OGS_EVENT_SBI_SERVER:
        {

            Open5GSSBIRequest request(event.sbiRequest());

            Open5GSSBIMessage message;
            ogs_pool_id_t stream_id = OGS_POINTER_TO_UINT(reinterpret_cast<ogs_sbi_stream_t*>(event.sbiData()));
            Open5GSSBIStream stream(stream_id);

            Open5GSSBIServer server(stream.server());
            std::optional<NfServer::InterfaceMetadata> api(std::nullopt);

            try {
                message.parseHeader(request);
            } catch (std::exception &ex) {
                ogs_error("Failed to parse request headers");
                return false;
            }

            std::shared_ptr<Open5GSSBIRequest> request_ctx(new Open5GSSBIRequest(message));

            std::string service_name(message.serviceName());
            std::string resource0(message.resourceComponent(0));
            ogs_debug("OGS_EVENT_SBI_SERVER: service=%s, component[0]=%s", service_name.c_str(), resource0.c_str());
            if (service_name == "nmbsf-mbs-ud-ingest") {
                api.emplace(nmbsf_mbs_userdataingstatsubsc_api);
            } else {
                message.resetHeader();
                return false;
            }

            if (api.value() == nmbsf_mbs_userdataingstatsubsc_api) {
                /******** nmbsf-mbs-ud-ingest ********/
                std::string api_version(message.apiVersion());
                if (api_version != OGS_SBI_API_V1) {
                    ogs_error("Unsupported API version [%s]", api_version.c_str());
                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 0, message, app_meta,
                                                           api, "Unsupported API version"));
                    return true;
                }

                if (resource0 == "status-subscriptions") {
                    std::string method(message.method());
                    const char *ptr_resource1 = message.resourceComponent(1);
                    if (ptr_resource1) {
                        /* .../status-subscriptions/{subscriptionId}... */
                        std::string subscription_id(ptr_resource1);
                        std::shared_ptr<UserDataIngStatSubsc> user_data_ing_stat_subsc = nullptr;

                        try {
                            //user_data_ing_stat_subsc = UserDataIngStatSubsc::find(subscription_id);
                            user_data_ing_stat_subsc = UserDataIngStatSubsc::locate(subscription_id);
                        } catch (std::out_of_range &ex) {
                            std::ostringstream err;
                            err << "User Data Ing Status Subscription [" << subscription_id << "] not found: "
                                << ex.what();
                            ogs_error("%s", err.str().c_str());
                            std::map<std::string, std::string> invalid_params(NfServer::makeInvalidParams("{subscriptionId}", ex.what()));
                            ogs_assert(true == NfServer::sendError(stream, ProblemCause::SUBSCRIPTION_NOT_FOUND, 4, message, app_meta, api,
                                "User Data Ing Status Subscription not found", err.str(), std::nullopt, invalid_params));
                            return true;
                        }
                        if (method == OGS_SBI_HTTP_METHOD_GET) {
                            /* TS 29.500 V18.10.0 table 5.2.7.1-1 marks 406 mandatory for GET. This response is always
                               application/json, so a client whose Accept header cannot take that is answered 406 rather
                               than sent a body it did not ask for. */
                            std::optional<std::string> accept_hdr;
                            if (message.accept()) accept_hdr = message.accept();
                            if (!NfServer::acceptsMediaType(accept_hdr, "application/json")) {
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_ACCEPTABLE, 4, message,
                                                                        app_meta, api, "Not Acceptable",
                                                                        "This resource is only available as application/json"));
                                return true;
                            }
                            /* This resource emits an entity-tag, so it honours the conditional request
                               headers that tag invites. RFC 9110 section 13.1.2 requires a matching
                               If-None-Match on a safe method to be answered 304. */
                            switch (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                          request.headerValue("If-None-Match", std::string()),
                                                          user_data_ing_stat_subsc->hash(), true)) {
                            case Precondition::NotModified: {
                                std::shared_ptr<Open5GSSBIResponse> nm(NfServer::newResponse(std::nullopt,
                                                        std::nullopt, user_data_ing_stat_subsc->generated(),
                                                        user_data_ing_stat_subsc->hash().c_str(),
                                                        App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                        std::nullopt, api, app_meta));
                                ogs_assert(nm);
                                NfServer::populateResponse(nm, "", 304); // open5gs defines no constant for 304
                                ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *nm));
                                return true;
                            }
                            case Precondition::PreconditionFailed:
                                ogs_assert(true == NfServer::sendError(stream,
                                                        OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED, 4, message,
                                                        app_meta, api, "Precondition Failed",
                                                        "The If-Match entity-tag does not match this resource"));
                                return true;
                            case Precondition::Proceed:
                                break;
                            }

                             user_data_ing_stat_subsc->sendResponse(stream, api, app_meta);
                            return true;
                        } else if (method == OGS_SBI_HTTP_METHOD_PUT) {
                            /* A failing If-Match must stop the update before it happens, so the
                               precondition is evaluated here rather than inside subscriptionUpdate().
                               RFC 9110 section 13.1.1. */
                            if (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                      request.headerValue("If-None-Match", std::string()),
                                                      user_data_ing_stat_subsc->hash(), false)
                                    != Precondition::Proceed) {
                                ogs_assert(true == NfServer::sendError(stream,
                                                        OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED, 4, message,
                                                        app_meta, api, "Precondition Failed",
                                                        "The entity-tag condition on this request does not hold"));
                                return true;
                            }
                                   user_data_ing_stat_subsc->subscriptionUpdate(stream, message, request, api, app_meta);
                            return true;

                        } else if (method == OGS_SBI_HTTP_METHOD_PATCH) {
                            user_data_ing_stat_subsc->subscriptionPatch(stream, message, request, api, app_meta);
                            return true;
                        } else if (method == OGS_SBI_HTTP_METHOD_DELETE) {
                             user_data_ing_stat_subsc->subscriptionDelete(stream, message, request, api, app_meta);
                            return true;
                        } else if (method == OGS_SBI_HTTP_METHOD_OPTIONS) {
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, OGS_SBI_HTTP_METHOD_GET ", " OGS_SBI_HTTP_METHOD_PUT ", " OGS_SBI_HTTP_METHOD_PATCH ", " OGS_SBI_HTTP_METHOD_DELETE ", " OGS_SBI_HTTP_METHOD_OPTIONS, api, app_meta));
                            NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                            return true;

                        }
                        else {
                            std::ostringstream err;

                            err << "Invalid method [" << message.method() << "] for " << message.serviceName() << "/"
                                << message.apiVersion() << "/" << message.resourceComponent(0);
                            ogs_error("%s", err.str().c_str());
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                app_meta, api, "Bad request", err.str()));
                            return true;
                        }

                    } else {
                        /* is .../status-subscriptions */
                        /* POST method allowed by TS 29.580 */
                        /* Also include OPTIONS method for RESTful introspection */

                        if (method == OGS_SBI_HTTP_METHOD_POST) {
                            ogs_debug("POST response: status = %i", message.resStatus());
                            std::shared_ptr<UserDataIngStatSubsc> user_data_ing_stat_subsc = nullptr;
                            ogs_debug("Request body: %s", request.content());
                            /* A body in a coding this NF cannot decode is refused before it is read, so the
                               encoded octets never reach the JSON parser and get blamed on the document. */
                            if (NfServer::refuseUnsupportedContentCoding(request, stream, 3, message, app_meta, api, requestlimit::maximum(App::self().context()->maxRequestBodySize))) return true;
                            if (request.headerValue(OGS_SBI_CONTENT_TYPE, std::string()) != "application/json") {
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE,
                                                                   3, message, app_meta, api, "Unsupported Media Type",
                                                                   "Expected content type: application/json"));
                                return true;
                            }
                            if (request_too_large(request, stream, 3, message, app_meta, api)) return true;
                            CJson subsc(CJson::Null);
                            try {
                                subsc = CJson::parse(request.content());
                            } catch (std::exception &ex) {
                                static const char *err = "Unable to parse MBSF User Data Ing Session Stat Subsc as JSON.";
                                ogs_error("%s", err);
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                    app_meta, api, "Bad MBSF User Data Ingest Stat Subsc", err));
                                return true;
                            }

                            {
                                std::string txt(subsc.serialise());
                                ogs_debug("Request Parsed JSON: %s", txt.c_str());
                            }

                            /* This check parses the request body into the model before the guarded
                               construction below does, so a malformed body threw ModelException from
                               here, out of the SBI request handler, and terminated the process. The
                               catch below could never see it: the throw happens first. Report it the
                               same way the construction does, so one bad request is answered rather
                               than fatal. */
                            try {
                                if (!check_for_user_data_ing_session_and_distributions_sessions(subsc)) {
                                    std::ostringstream err;
                                    err << "Invalid User Data Ing Session or Distribution session present in User Data Ingest Stat Subsc";
                                    ogs_error("%s", err.str().c_str());
                                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 3, message, app_meta,
                                                                api, "Bad request", err.str()));
                                    return true;
                                }
                            } catch (ModelException &ex) {
                                if (ex.cause) {
                                    ogs_assert(true == NfServer::sendError(stream, ex.cause.value(), 3, message, app_meta,
                                                    api, "Mandatory information element missing", ex.what(), std::nullopt, std::nullopt));
                                } else {
                                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 3, message,
                                                    app_meta, api, "Mandatory information element missing", ex.what(), std::nullopt, std::nullopt));
                                }
                                return true;
                            }

                            try {

                                user_data_ing_stat_subsc.reset(new UserDataIngStatSubsc(subsc, true));
                            } catch (ModelException &ex) {
                                if (ex.cause) {
                                    ogs_assert(true == NfServer::sendError(stream, ex.cause.value(), 3, message, app_meta,
                                                    api, /*ex.cause.value().reason() */ "Mandatory information element missing", ex.what(), std::nullopt, std::nullopt));
                                 } else {
                                     ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 3, message,
                                                   app_meta, api, "Mandatory information element missing", ex.what(), std::nullopt, std::nullopt));
                                 }
                                 return true;
                            }

                            App::self().context()->addUserDataIngStatSubsc(user_data_ing_stat_subsc);
                            user_data_ing_stat_subsc->processEventSubscs();
                            {
                                auto user_data_ing_sess = user_data_ing_stat_subsc->m_userDataIngSession.lock();
                                if (user_data_ing_sess) user_data_ing_sess->pushNotificationsEvent();
                            }

                            CJson user_data_ing_stat_subsc_json(user_data_ing_stat_subsc->json(false));
                            std::string body(user_data_ing_stat_subsc_json.serialise());
                            ogs_debug("Response Parsed JSON: %s", body.c_str());
                            /* The absolute URI of the created resource, not a path: a consumer
                               behind an SCP takes the apiRoot from this header. Same helper as the
                               other two creates. */
                            std::string location(NfServer::resourceUri(stream, message,
                                                    {std::string(message.resourceComponent(0)),
                                                     user_data_ing_stat_subsc->subscriptionId()}));
                            if (location.empty()) {
                                std::ostringstream fallback;
                                fallback << request.uri() << "/" << user_data_ing_stat_subsc->subscriptionId();
                                location = fallback.str();
                                ogs_warn("Could not determine this server's own URI; the Location "
                                         "header carries a path with no apiRoot");
                            }
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(location,
                                body.empty()?nullptr:"application/json",
                                user_data_ing_stat_subsc->generated(),
                                user_data_ing_stat_subsc->hash().c_str(),
                                App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                std::nullopt/*nullptr*/, api,  App::self().mbsfAppMetadata()));
                                ogs_assert(response);
                                NfServer::populateResponse(response, body, OGS_SBI_HTTP_STATUS_CREATED);
                                ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));

                            return true;
                        } else if (method == OGS_SBI_HTTP_METHOD_GET) {
                            /* TS 29.500 V18.10.0 table 5.2.7.1-1 marks 406 mandatory for GET. This response is always
                               application/json, so a client whose Accept header cannot take that is answered 406 rather
                               than sent a body it did not ask for, as the individual resource's GET above already does. */
                            std::optional<std::string> accept_hdr;
                            if (message.accept()) accept_hdr = message.accept();
                            if (!NfServer::acceptsMediaType(accept_hdr, "application/json")) {
                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_ACCEPTABLE, 1, message,
                                                                        app_meta, api, "Not Acceptable",
                                                                        "This resource is only available as application/json"));
                                return true;
                            }
                            /* TS 29.580 V18.8.0 clause 6.2.3.4.3.1: “The GET method allows an NF service consumer (e.g. AF, NEF) to retrieve all the active MBS User Data Ingest Session Status Subscriptions managed by the MBSF.”

                               Table 6.2.3.4.3.1-3 gives the 200 response body as
                               array(MBSUserDataIngStatSubsc) with cardinality 0..N, so an empty array
                               answers an empty collection. No headers table is defined for the 200,
                               so no entity-tag is sent. */
                            /* A subscription whose Ingest Session is gone is no longer active: it is taken out here, as a request for it alone does, and not listed.
                               Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.3.4.3.1. */
                            for (const std::string &gone_id : statsubsccollection::inactive(App::self().context()->userDataIngStatSubscs(),
                                         [](UserDataIngStatSubsc &subscription) { return subscription.hasUserDataIngSession(); })) {
                                auto gone = App::self().context()->userDataIngStatSubscs().find(gone_id);
                                if (gone == App::self().context()->userDataIngStatSubscs().end()) continue;
                                const std::shared_ptr<UserDataIngStatSubsc> gone_subscription(gone->second);
                                gone_subscription->removeEventSubscriptions();
                                App::self().context()->deleteUserDataIngStatSubsc(gone_id);
                            }
                            CJson stat_subscs(CJson::newArray());
                            for (const auto &entry : App::self().context()->userDataIngStatSubscs()) {
                                if (!entry.second) continue;
                                stat_subscs.append(entry.second->json(false));
                            }
                            std::string body(stat_subscs.serialise());
                            ogs_debug("MBS User Data Ingest Session Status Subscriptions collection: %s", body.c_str());
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt,
                                                    "application/json", std::nullopt, std::nullopt,
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateResponse(response, body, OGS_SBI_HTTP_STATUS_OK);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                            return true;
                        } else if (method == OGS_SBI_HTTP_METHOD_OPTIONS) {
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, OGS_SBI_HTTP_METHOD_GET ", " OGS_SBI_HTTP_METHOD_POST ", " OGS_SBI_HTTP_METHOD_OPTIONS, api, app_meta));
                            NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                            return true;

                        } else {
                            std::ostringstream err;

                            err << "Invalid method [" << message.method() << "] for " << message.serviceName() << "/"
                                << message.apiVersion() << "/" << message.resourceComponent(0);
                            ogs_error("%s", err.str().c_str());
                            /* The collection exists and only the method is wrong, so this is 405 with
                               what it does serve, not 400.

                               TS 29.500 V18.10.0 clause 5.2.7.2: “If the NF supports the HTTP method
                               for several resources in the API, but not for the target resource of a
                               given HTTP request, the NF shall reject the request with the HTTP status
                               code "405 Method Not Allowed" and shall include in the response an Allow
                               header field containing the supported method(s) for that resource.” */
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1,
                                                                message, app_meta, api, "Method Not Allowed", err.str(),
                                                                std::nullopt, std::nullopt, std::nullopt,
                                                                std::string(OGS_SBI_HTTP_METHOD_GET ", " OGS_SBI_HTTP_METHOD_POST ", " OGS_SBI_HTTP_METHOD_OPTIONS)));
                            return true;
                        }
                    }

                }  else {
                    return false;
                    /*
                    std::ostringstream err;
                    err << "Unknown object type \"" << message.resourceComponent(0) << "\" in MBSF User Data Ingest Stat Subsc";
                    ogs_error("%s", err.str().c_str());
                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message, app_meta,
                                                            api, "Bad request", err.str()));
                    return true;
                    */
                }

            } else {
                static const char *err = "Missing service name from URL path";
                ogs_error("%s", err);
                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 0, message, app_meta, std::nullopt,
                                                "Missing service name", err));
            }
            return true;

        }

    case OGS_EVENT_SBI_CLIENT:
        {
            for(auto &[user_data_ing_stat_subsc_id, user_data_ing_stat_subsc] : App::self().context()->userDataIngStatSubscs()) {
                if (user_data_ing_stat_subsc->processClientResponse(event)) return true;
            }
            return false;
            //break;
        }


     case LocalEvents::SEND_NOTIFICATION:
        {
            DistributionSessionNotificationEvent dist_event(event);
            const std::weak_ptr<UserDataIngStatSubsc> stat_subsc = dist_event.userDataIngStatSubsc();
            ogs_debug("Sending notifications for the status subscription of a Distribution Session event");
            if (auto sp = stat_subsc.lock()) {
                // sp is std::shared_ptr<UserDataIngStatSubsc>
                sp->sendNotifications(); // call the method on the shared_ptr
            } else {
                ogs_debug("subscription object expired; handle accordingly");
            }
            dist_event.releaseEventData();
            return true;
        }
        case LocalEvents::SEND_USER_DATA_ING_SESS_NOTIFICATION:
        {
            UserDataIngSessionNotificationEvent user_data_ing_session_event(event);
            const auto &user_data_ing_session = user_data_ing_session_event.userDataIngSession();
            ogs_debug("Sending notifications for ing session %p", &user_data_ing_session);
            const std::string &user_data_ing_session_id = user_data_ing_session.userDataIngSessionId();
            const std::map<std::string, std::shared_ptr<UserDataIngStatSubsc> > &user_data_ing_stat_subscs = App::self().context()->userDataIngStatSubscs();

            for(const auto &user_data_ing_stat_subsc : user_data_ing_stat_subscs) {
                const std::shared_ptr<UserDataIngStatSubsc> &stat_subsc = user_data_ing_stat_subsc.second;
                const std::string &id = stat_subsc->userDataIngSessionId();
                if (user_data_ing_session_id == id && stat_subsc->checkForUserDataIngSessStarting()) {
                    std::shared_ptr< Event > event = nullptr;
                    event.reset(new Event());
                    *event = Event::VAL_USER_DATA_ING_SESS_STARTING;
                    stat_subsc->setSubscribedEventTime(event, DateTime::clock::now());
                    stat_subsc->sendNotifications();

                }

                /* Every subscription on this Ingest Session gets the pass, not only one naming the
                   two events handled specially here. Those two need a timestamp set first, which is
                   what their blocks do; the rest are already recorded and only need reporting.
                   Without this a subscription naming MBS Distribution Session level events alone is
                   never reported against by this handler, including the pass driven when the
                   subscription itself is created, and stays silent until some unrelated event
                   happens to drive one. sendNotifications() sends nothing when nothing changed, so
                   the call above and this one do not duplicate. */
                if (user_data_ing_session_id == id) stat_subsc->sendNotifications();

                /* Per subscription, not per Ingest Session, and continue rather than break: the
                   announcement is owed to every consumer that subscribed to it, and one
                   subscription having had it is no reason to stop walking the others. */
                if (user_data_ing_session_id == id && stat_subsc->checkForUserServiceAnn()
                        && !stat_subsc->userSerAdReported()) {
                    /* TS 26.517 V19.2.0 clause 8A.2: the URL through which the bundle is exposed at MBS-1 is indicated in the
                       statusAddInfo attribute of the EventNotification "when its statusEvent attribute indicates USER_SER_AD".
                       That is the MBS-1 path, not the object locator the MBSTF pulls. The URL at MBS-5 of a VIA_MBS_5 service is given in the same way, in a
                       notification of its own, as TS 26.502 V19.6.0 clause 5.2 step 3a has the notification include the URLs of the provisioned modes. */
                    user_data_ing_session.forEachAnnouncementUrl([&stat_subsc](const std::string &bundle_url){
                        std::shared_ptr<Event> event(new Event());
                        *event = Event::VAL_USER_SER_AD;
                        stat_subsc->setSubscribedEventTime(event, DateTime::clock::now(), bundle_url);
                        stat_subsc->sendNotifications();
                    });
                    stat_subsc->userSerAdReported(true);
                }
            }

            user_data_ing_session_event.releaseEventData();
            return true;
        }

        default:
            return false;

    }
    return false;
}

void UserDataIngStatSubsc::setSubscribedEventTime(std::shared_ptr< Event > event, std::optional<DateTime> time_point, std::optional<std::string> status_add_info)
{
     m_subscribedEventTimestamps.setSubscribedEventTime(event, time_point, status_add_info);
}

bool UserDataIngStatSubsc::processClientResponse(const Open5GSEvent &event)
{
    switch (event.id()) {
    case OGS_EVENT_SBI_CLIENT:
    {
        const void *raw = event.sbiData();
        if (!raw) {
            break;
        }

        // Best-effort: check whether raw looks like a valid pointer to a RequestData
        uintptr_t p = reinterpret_cast<uintptr_t>(raw);
        bool looks_like_pointer = (p > 0x1000) && (p % alignof(RequestData) == 0);

        // If it looks like a valid pointer, use it directly (preserve original behavior).
        if (looks_like_pointer) {
            RequestData *req_data = reinterpret_cast<RequestData*>(const_cast<void*>(raw));
            if (req_data && req_data->subscription == this) {
                // The peer's HTTP status decides whether the notification was accepted: a 4xx or 5xx from the
                // notification receiver is a failure, not a success. One bounded retry follows, guarded by
                // m_cache->notifyRetried so a persistently failing peer gets exactly one extra attempt rather
                // than an unbounded loop. A full retry queue would be more than this needs.
                bool notify_failed = (event.sbiState() != OGS_OK);
                bool subscription_gone = false;
                bool released = false; /* req_data has been given up */
                if (!notify_failed) {
                    auto resp = event.sbiResponse(true);
                    ogs_debug("Got %i response from notification(s) to %s", resp.status(), req_data->request->uri());
                    if (redirect::validStatus(resp.status())) {
                        /* A 307 or 308 is not the answer to the notification: it goes on to the URI of the Location header, and its answer is the one that counts. */
                        const ogs_sbi_request_t *sent = req_data->request->ogsSBIRequest();
                        const std::string body((sent && sent->http.content && sent->http.content_length) ? std::string(sent->http.content, sent->http.content_length)
                                                                                                       : std::string());
                        const std::string content((resp.content() && resp.contentLength()) ? std::string(resp.content(), resp.contentLength()) : std::string());
                        const std::string location(resp.headerValue(OGS_SBI_LOCATION, std::string()));
                        const std::string target_nf_id(resp.headerValue(OGS_SBI_CUSTOM_TARGET_NF_ID, std::string()));
                        const std::string sent_uri(req_data->request->uri() ? req_data->request->uri() : "");
                        const bool redirected = req_data->redirected;
                        req_data->request->setOwner(true);
                        req_data->request.reset();
                        delete req_data;
                        req_data = nullptr;
                        released = true;
                        if (followNotificationRedirect(resp.status(), location.c_str(), target_nf_id.c_str(), content, sent_uri, body, redirected)) return true;
                        ogs_warn("Notification to %s answered with HTTP status %i, which is not followed", sent_uri.c_str(), resp.status());
                        notify_failed = true;
                    } else {
                        /* A receiver that says it has no such subscription ends it: see notifyoutcome::classify(). */
                        switch (notifyoutcome::classify(resp.status(), resp.content(), resp.contentLength())) {
                        case notifyoutcome::Outcome::DELIVERED:
                            break;
                        case notifyoutcome::Outcome::SUBSCRIPTION_GONE:
                            ogs_warn("Notification to %s rejected with HTTP status %i, the receiver has no such subscription",
                                     req_data->request->uri(), resp.status());
                            subscription_gone = true;
                            notify_failed = true;
                            break;
                        case notifyoutcome::Outcome::FAILED:
                            ogs_warn("Notification to %s rejected with HTTP status %i", req_data->request->uri(), resp.status());
                            notify_failed = true;
                            break;
                        }
                    }
                } else {
                    ogs_debug("Problem sending notification(s) to %s", req_data->request->uri());
                }

                if (!released) {
                    req_data->request->setOwner(true);
                    req_data->request.reset();
                    delete req_data;
                }

                if (subscription_gone) {
                    /* The Context's reference to this subscription goes with the entry, so this one keeps it alive until the function returns, and the caller
                       that is walking the subscriptions returns at once on the true below. No retry: the receiver has said that there is nothing to notify.
                       Basis: 3GPP TS 29.500 V19.7.1, clause 6.2.3. */
                    const std::shared_ptr<UserDataIngStatSubsc> keep(shared_from_this());
                    ogs_warn("UserDataIngStatSubsc[%p]: terminating subscription %s, as its notification receiver has none", this, m_subscriptionId.c_str());
                    if (m_userDataIngSession.lock()) removeEventSubscriptions();
                    try {
                        App::self().context()->deleteUserDataIngStatSubsc(m_subscriptionId);
                    } catch (const std::out_of_range &) {
                        /* already gone */
                    }
                    return true;
                }

                if (m_cache) {
                    if (!notify_failed) {
                        // Successful notification -- a future failure gets its own fresh retry.
                        m_cache->notifyRetried = false;
                    } else if (!m_cache->notifyRetried) {
                        m_cache->notifyRetried = true;
                        ogs_warn("UserDataIngStatSubsc[%p]: retrying failed notification once", this);
                        sendNotifications();
                    }
                }

                return true;
            }
            // If pointer doesn't match this subscription, fall through and return false.
            break;
        }


        break;
    }
    default:
        break;
    }
    return false;
}



bool UserDataIngStatSubsc::checkForUserDataIngSessStarting() {
    //std::list<std::optional<std::shared_ptr< SubscribedEvent > >
    const reftools::mbsf::MBSUserDataIngStatSubsc::EventSubscsType &subscribed_events = m_mbsUserDataIngStatSubsc.getEventSubscs();
    for (const auto &subscribed_event : subscribed_events) {
        if (!subscribed_event) continue;
        std::shared_ptr<SubscribedEvent> subsc_event = *subscribed_event;
        if (!subsc_event) continue;
        std::shared_ptr< Event > event = subsc_event->getStatusEvent();
        if (event->getValue() == Event::VAL_USER_DATA_ING_SESS_STARTING) return true;
    }
    return false;
}

bool UserDataIngStatSubsc::checkForUserServiceAnn() {
    //std::list<std::optional<std::shared_ptr< SubscribedEvent > >
    const reftools::mbsf::MBSUserDataIngStatSubsc::EventSubscsType &subscribed_events = m_mbsUserDataIngStatSubsc.getEventSubscs();
    for (const auto &subscribed_event : subscribed_events) {
        if (!subscribed_event) continue;
        std::shared_ptr<SubscribedEvent> subsc_event = *subscribed_event;
        if (!subsc_event) continue;
        std::shared_ptr< Event > event = subsc_event->getStatusEvent();
        if (event->getValue() == Event::VAL_USER_SER_AD) {
            return true;
        }
    }

    return false;
}


const std::string &UserDataIngStatSubsc::userDataIngSessionId() const {
    return m_mbsUserDataIngStatSubsc.getMbsIngSessionId();
}


void UserDataIngStatSubsc::processEventSubscs() {
    std::shared_ptr<UserDataIngSession> user_data_ing_session(m_userDataIngSession.lock());
    //std::list<std::optional<std::shared_ptr< SubscribedEvent > >
    const reftools::mbsf::MBSUserDataIngStatSubsc::EventSubscsType &subscribed_events = m_mbsUserDataIngStatSubsc.getEventSubscs();
    for (const auto &subscribed_event : subscribed_events) {
        if (!subscribed_event) continue;
        std::shared_ptr<SubscribedEvent> subsc_event = *subscribed_event;
        if (!subsc_event) continue;
        const std::optional<std::string > mbs_dist_session_id = subsc_event->getMbsDistSessionId();
        if (!mbs_dist_session_id.has_value()) continue;
        std::string dist_session_id = mbs_dist_session_id.value();
        std::shared_ptr< Event > event = subsc_event->getStatusEvent();
        std::shared_ptr< UserDataIngSession::ContextData > context_data = user_data_ing_session->getDistributionSessionInfoData(dist_session_id);
        if (!context_data) continue;
        std::shared_ptr<DistributionSessionInfo> distribution_session_info = context_data->distributionSessionInfo;
        distribution_session_info->addEventSubscription(weak_from_this(), event);
    }
}

void UserDataIngStatSubsc::resetEventSubscriptions() {
    std::shared_ptr<UserDataIngSession> user_data_ing_session(m_userDataIngSession.lock());
    //std::list<std::optional<std::shared_ptr< SubscribedEvent > >
    const reftools::mbsf::MBSUserDataIngStatSubsc::EventSubscsType &subscribed_events = m_mbsUserDataIngStatSubsc.getEventSubscs();
    for (const auto &subscribed_event : subscribed_events) {
        if (!subscribed_event) continue;
        std::shared_ptr<SubscribedEvent> subsc_event = *subscribed_event;
        if (!subsc_event) continue;
        const std::optional<std::string > mbs_dist_session_id = subsc_event->getMbsDistSessionId();
        if (!mbs_dist_session_id.has_value()) continue;
        std::string dist_session_id = mbs_dist_session_id.value();
        std::shared_ptr< UserDataIngSession::ContextData > context_data = user_data_ing_session->getDistributionSessionInfoData(dist_session_id);
        if (!context_data) continue;
        std::shared_ptr<DistributionSessionInfo> distribution_session_info = context_data->distributionSessionInfo;
        distribution_session_info->resetEventSubscription(weak_from_this());
    }

}

void UserDataIngStatSubsc::removeEventSubscriptions() {
    std::shared_ptr<UserDataIngSession> user_data_ing_session(m_userDataIngSession.lock());
    //std::list<std::optional<std::shared_ptr< SubscribedEvent > >
    const reftools::mbsf::MBSUserDataIngStatSubsc::EventSubscsType &subscribed_events = m_mbsUserDataIngStatSubsc.getEventSubscs();
    for (const auto &subscribed_event : subscribed_events) {
        if (!subscribed_event) continue;
        std::shared_ptr<SubscribedEvent> subsc_event = *subscribed_event;
        if (!subsc_event) continue;
        const std::optional<std::string > mbs_dist_session_id = subsc_event->getMbsDistSessionId();
        if (!mbs_dist_session_id.has_value()) continue;
        std::string dist_session_id = mbs_dist_session_id.value();
        std::shared_ptr< UserDataIngSession::ContextData > context_data = user_data_ing_session->getDistributionSessionInfoData(dist_session_id);
        if (!context_data) continue;
        std::shared_ptr<DistributionSessionInfo> distribution_session_info = context_data->distributionSessionInfo;
        distribution_session_info->removeEventSubscription(weak_from_this());
    }

}



const std::shared_ptr<UserDataIngStatSubsc> &UserDataIngStatSubsc::find(const std::string &id)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const std::map<std::string, std::shared_ptr<UserDataIngStatSubsc> > &UserDataIngStatSubscs = App::self().context()->userDataIngStatSubscs();
    auto it = UserDataIngStatSubscs.find(id);
    if (it == UserDataIngStatSubscs.end()) {
        throw std::out_of_range("MBS User Stat Subsc not found");
    }
    return it->second;
}

const std::shared_ptr<UserDataIngStatSubsc> &UserDataIngStatSubsc::locate(const std::string &id)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const std::map<std::string, std::shared_ptr<UserDataIngStatSubsc> > &UserDataIngStatSubscs = App::self().context()->userDataIngStatSubscs();
    auto it = UserDataIngStatSubscs.find(id);
    if (it == UserDataIngStatSubscs.end()) {
        throw std::out_of_range("MBS User Stat Subsc not found");
    }

    if (!it->second->hasUserDataIngSession()) {
        it->second->removeEventSubscriptions();
        App::self().context()->deleteUserDataIngStatSubsc(id);
        throw std::out_of_range("MBS Subscription not found");
    }
    return it->second;
}

bool UserDataIngStatSubsc::hasUserDataIngSession() {
    std::shared_ptr<UserDataIngSession> ing_session = nullptr;
    const std::string &mbs_user_data_ing_session_id = m_mbsUserDataIngStatSubsc.getMbsIngSessionId();
    try {
        ing_session = UserDataIngSession::find(mbs_user_data_ing_session_id);
        if (ing_session) return true;
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << mbs_user_data_ing_session_id << "] does not exist.";
        ogs_error("%s", err.str().c_str());
        return false;
    }

    return true;
}

void UserDataIngStatSubsc::subscriptionPatch(Open5GSSBIStream &stream, Open5GSSBIMessage &message, Open5GSSBIRequest &request,
                               const std::optional<NfServer::InterfaceMetadata> &api,
                               const NfServer::AppMetadata &app_meta)
{

    /* Same obligation the PUT branch already checks, before the body is read for the same reason:
       RFC 9110 section 13.1.1 applies to PATCH as much as to PUT. */
    if (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                              request.headerValue("If-None-Match", std::string()),
                              hash(), false)
            != Precondition::Proceed) {
        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED,
                                               1, message, app_meta, api, "Precondition Failed",
                                               "The entity-tag condition on this request does not hold"));
        return;
    }

    /* A body in a coding this NF cannot decode is refused before it is read, so the
       encoded octets never reach the JSON parser and get blamed on the document. */
    if (NfServer::refuseUnsupportedContentCoding(request, stream, 3, message, app_meta, api, requestlimit::maximum(App::self().context()->maxRequestBodySize))) return;
    /* Answers 415 naming the patch document this NF applies, which TS 29.500 V18.10.0
       clause 5.2.7.2 requires on this refusal. */
    if (NfServer::refuseUnsupportedPatchDocument(request, stream, 4, message, app_meta, api)) return;
    if (request_too_large(request, stream, 1, message, app_meta, api)) return;

    CJson req_json(CJson::Null);
    try {
        req_json = CJson::parse(request.content());
        /* The body of the PATCH is an MBSUserDataIngStatSubscPatch, a JSON object: a document of another type does not comply with the schema of the patch, and the PATCH is
           rejected with 400 (INVALID_MSG_FORMAT) instead of being applied as one that changes nothing. See TS 29.500 V19.7.1, clause 5.2.7.2. */
        if (!req_json.isObject()) {
            ogs_assert(true == NfServer::sendError(stream, ProblemCause::INVALID_MSG_FORMAT, 1, message, app_meta, api, "Bad Request",
                                                   "The body of the PATCH is not an MBSUserDataIngStatSubscPatch: it is not a JSON object"));
            return;
        }
        //updateSubscription(req_json, true);
        modify(req_json, true);
        sendUpdateResponse(stream, request, api, app_meta);
    } catch (ModelException &ex) {
        send_model_error(ex, stream, 1, message, app_meta, api, "Bad Request",
                            "Unable to parse MBS User Data Ing Status Subscription Patch as JSON");
        return;
    }
}

void UserDataIngStatSubsc::subscriptionUpdate(Open5GSSBIStream &stream, Open5GSSBIMessage &message, Open5GSSBIRequest &request,
                               const std::optional<NfServer::InterfaceMetadata> &api,
                               const NfServer::AppMetadata &app_meta)
{

    /* The body of the PUT is held to what the POST makes of its own: the content coding, the media type and the size.
       Basis: 3GPP TS 29.500 V19.7.1, clause 5.2.7.2. */
    if (NfServer::refuseUnsupportedContentCoding(request, stream, 3, message, app_meta, api, requestlimit::maximum(App::self().context()->maxRequestBodySize))) return;
    if (request.headerValue(OGS_SBI_CONTENT_TYPE, std::string()) != "application/json") {
        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE, 3, message, app_meta, api,
                                               "Unsupported Media Type", "Expected content type: application/json"));
        return;
    }
    if (request_too_large(request, stream, 3, message, app_meta, api)) return;

    CJson req_json(CJson::Null);
    try {
        req_json = CJson::parse(request.content());
        update(req_json, true);
        sendUpdateResponse(stream, request, api, app_meta);
    } catch (ModelException &ex) {
        send_model_error(ex, stream, 1, message, app_meta, api, "Bad Request",
                            "Unable to parse MBS User Data Ing Status Subscription Patch as JSON");
        return;
    }
}

void UserDataIngStatSubsc::subscriptionDelete(Open5GSSBIStream &stream, Open5GSSBIMessage &message, Open5GSSBIRequest &request,
                                const std::optional<NfServer::InterfaceMetadata> &api, const NfServer::AppMetadata &app_meta)
{
    removeEventSubscriptions();
    App::self().context()->deleteUserDataIngStatSubsc(m_subscriptionId);
    std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0,
                                                                        std::nullopt, api, app_meta));
    ogs_assert(response);
    NfServer::populateResponse(response, std::string(), OGS_SBI_HTTP_STATUS_NO_CONTENT);
    ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
}



void UserDataIngStatSubsc::sendResponse(Open5GSSBIStream &stream, const std::optional<NfServer::InterfaceMetadata> &api,
                               const NfServer::AppMetadata &app_meta)
{
    std::string body(m_mbsUserDataIngStatSubsc.toJSON(false).serialise());
    std::optional<std::string> content_type;
    if (!body.empty()) content_type = "application/json";
    std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, content_type,
                            std::nullopt /* last-modified */, std::nullopt /* etag */,
                            App::self().context()->cacheControl.defaultMaxAge,
                            std::nullopt, api, app_meta));
    ogs_assert(response);
    NfServer::populateResponse(response, body, OGS_SBI_HTTP_STATUS_OK);
    ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
}

void UserDataIngStatSubsc::sendUpdateResponse(Open5GSSBIStream &stream, const Open5GSSBIRequest &request,
                               const std::optional<NfServer::InterfaceMetadata> &api, const NfServer::AppMetadata &app_meta)
{
    /* A PUT or PATCH that succeeded is answered with the subscription or with no content, as configured or asked for.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.3.5.3.2. */
    const updateresponse::Answer answer(updateresponse::subscriptionAnswer(App::self().context()->updateResponseStyle,
                                                                           request.headerValue("Prefer", std::string())));
    std::string body(m_mbsUserDataIngStatSubsc.toJSON(false).serialise());
    std::optional<std::string> content_type;
    if (!body.empty() && answer.withContent) content_type = "application/json";
    std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, content_type,
                            std::nullopt /* last-modified */, std::nullopt /* etag */,
                            App::self().context()->cacheControl.defaultMaxAge,
                            std::nullopt, api, app_meta));
    ogs_assert(response);
    NfServer::populateUpdateResponse(response, body, answer);
    ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
}

static void send_model_error(const ModelException &err, Open5GSSBIStream &stream, int path_segments, Open5GSSBIMessage &message,
                             const NfServer::AppMetadata &app_meta, const std::optional<NfServer::InterfaceMetadata> &api,
                             const std::string &no_cause_reason, const std::string &log_prefix)
{
    std::ostringstream error_oss;
    std::ostringstream oss;
    std::optional<std::map<std::string,std::string> > invalid_params = std::nullopt;

    if (!err.parameter.empty()) {
        invalid_params = std::map<std::string,std::string>{ {err.parameter, err.what()} };
        error_oss << err.parameter << ": ";
    }
    error_oss << err.what();
    const std::string &error = error_oss.str();

    if (err.cause) {
        auto cause = err.cause.value();
        oss << cause.reason() << ": " << error;
        ogs_assert(true == NfServer::sendError(stream, cause, path_segments, message, app_meta, api, cause.reason(), error,
                                                std::nullopt, invalid_params));
    } else {
        oss << no_cause_reason << ": " << error;
        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, path_segments, message, app_meta, api,
                                                no_cause_reason, error));
    }
    ogs_error("%s: %s", log_prefix.c_str(), oss.str().c_str());
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
