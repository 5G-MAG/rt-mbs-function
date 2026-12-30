/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: MBS Distribution Session Info class
 ******************************************************************************
 * Copyright: (C)2025-2026 British Broadcasting Corporation
 * Author(s): Dev Audsin <dev.audsin@bbc.co.uk>
 *            David Waring <david.waring2@bbc.co.uk>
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

// Open5GS includes
#include "ogs-app.h"
#include "ogs-sbi.h"

// standard template library includes
#include <list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <stdio.h>
#include <string>
#include <vector>
#include <stdlib.h>
#include <cstdint>
#include <iostream>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

// App header includes
#include "common.hh"
#include "App.hh"
#include "Context.hh"
#include "AvailabilityInfo.hh"
#include "ApplicationServiceDesc.hh"
#include "ConformanceProfileRules.hh"
#include "DistributionSessionInfoSubscription.hh"
#include "DistributionSessionNotificationEvent.hh"
#include "DistributionSessionDesc.hh"
#include "ObjRepairParameters.hh"
#include "LocalEvents.hh"
#include "LocatorName.hh"
#include "SevereErrorHold.hh"
#include "SubscribedEvents.hh"
#include "UserDataIngStatSubsc.hh"
#include "UniqueMBSSessionId.hh"
#include "UserDataIngSession.hh"
#include "utilities.hh"
#include "openapi/model/AssociatedSessionId.h"
#include "openapi/model/DistributionMethod.h"
#include "openapi/model/DistSessionState.h"
#include "openapi/model/DistSessionEventReport.h"
#include "openapi/model/DistSessionEventReportList.h"
#include "openapi/model/ExternalMbsServiceArea.h"
#include "openapi/model/Event.h"
#include "openapi/model/FECConfig.h"
#include "openapi/model/IpAddr.h"
#include "openapi/model/Ipv6Addr.h"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/MbsServiceInfo.h"
#include "openapi/model/MbsSessionId.h"
#include "openapi/model/NrRedCapUeInfo.h"
#include "openapi/model/ObjectDistrMethInfo.h"
#include "openapi/model/ObjDistributionOperatingMode.h"
#include "openapi/model/PacketDistrMethInfo.h"
#include "openapi/model/StatusSubscribeReqData.h"
#include "openapi/model/StatusNotifyReqData.h"
#include "openapi/model/Ssm.h"

#include "mb-smf-service-consumer.h"

// Header include for this class
#include "ApplicationServiceEntryPointRules.hh"
#include "DistributionSessionInfo.hh"

using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
using reftools::mbsf::DistributionMethod;
using reftools::mbsf::DistSessionState;
using reftools::mbsf::DistSessionEventReportList;
using reftools::mbsf::Event;
using reftools::mbsf::ExternalMbsServiceArea;
using reftools::mbsf::FECConfig;
using reftools::mbsf::IpAddr;
using reftools::mbsf::Ipv6Addr;
using reftools::mbsf::ObjectDistrMethInfo;
using reftools::mbsf::ObjDistributionOperatingMode;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::MbsServiceInfo;
using reftools::mbsf::MbsSessionId;
using reftools::mbsf::MBSUserDataIngSession;
using reftools::mbsf::StatusSubscribeReqData;
using reftools::mbsf::StatusNotifyReqData;
using reftools::mbsf::Ssm;

MBSF_NAMESPACE_START

DistributionSessionInfo::DistributionSessionInfo(CJson &json, bool as_request)
    :m_mbsDistributionSessionInfo(new MBSDistributionSessionInfo(json, as_request))
    ,m_eventSubscriptions()
    ,m_eventTimestamps()
    ,m_statusNotifyReqData(nullptr)
    ,m_availabilityInfo(nullptr)
    ,m_mutex()
    ,m_dataIngestSessionEstablished(false)
    ,m_dataIngestSessionTerminated(false)
    ,m_dataIngestSessionActivated(false)
    ,m_dataIngestSessionDeactivated(false)
{
    validate();
}

DistributionSessionInfo::DistributionSessionInfo(const std::shared_ptr<MBSDistributionSessionInfo> &mbs_distribution_session_info)
    :m_mbsDistributionSessionInfo(mbs_distribution_session_info)
    ,m_eventSubscriptions()
    ,m_eventTimestamps()
    ,m_statusNotifyReqData(nullptr)
    ,m_availabilityInfo(nullptr)
    ,m_mutex()
    ,m_dataIngestSessionEstablished(false)
    ,m_dataIngestSessionTerminated(false)
    ,m_dataIngestSessionActivated(false)
    ,m_dataIngestSessionDeactivated(false)
{
    validate();
}

DistributionSessionInfo::DistributionSessionInfo(
        std::shared_ptr<reftools::mbsf::ObjDistributionOperatingMode> operating_mode,
        std::shared_ptr< reftools::mbsf::ObjAcquisitionMethod > obj_acquisition_method,
        const reftools::mbsf::ObjectDistrMethInfo::ObjAcqIdsType &acq_ids,
        const std::shared_ptr< reftools::mbsf::DistributionMethod > distribution_method,
        const std::string &ssm_source_address, const std::string &ssm_destination_address,
        const std::string &mbr,
        std::optional<std::shared_ptr< reftools::mbsf::DistSessionState > > dist_session_state)
    :m_mbsDistributionSessionInfo(nullptr)
    ,m_eventSubscriptions()
    ,m_eventTimestamps()
    ,m_statusNotifyReqData(nullptr)
    ,m_availabilityInfo(nullptr)
    ,m_mutex()
    ,m_dataIngestSessionEstablished(false)
    ,m_dataIngestSessionTerminated(false)

{
    setMbsDistributionSessionInfo(operating_mode, obj_acquisition_method, acq_ids, distribution_method, ssm_source_address, ssm_destination_address, mbr, dist_session_state);
}

DistributionSessionInfo::~DistributionSessionInfo()
{
}

CJson DistributionSessionInfo::json(bool as_request = false) const
{
    return m_mbsDistributionSessionInfo->toJSON(as_request);
}

namespace {
// Compares two optional<shared_ptr<T>> fields, treating "absent" and "present but null" as the
// same "no value" state so a field that's merely re-sent unchanged doesn't spuriously trip up as
// "changed".
template <typename T>
bool optionalPtrFieldsEqual(const std::optional<std::shared_ptr<T>> &a, const std::optional<std::shared_ptr<T>> &b)
{
    bool a_has = a.has_value() && a.value();
    bool b_has = b.has_value() && b.value();
    if (a_has != b_has) return false;
    if (!a_has) return true;
    return *a.value() == *b.value();
}

// Same "absent and present-but-null are both no value" comparison as optionalPtrFieldsEqual, for a field
// typed as a bare shared_ptr<T> rather than optional<shared_ptr<T>> (DistrMethod is the one field among
// this INACTIVE-gated group modelled this way -- see MBSDistributionSessionInfo.h).
template <typename T>
bool ptrFieldsEqual(const std::shared_ptr<T> &a, const std::shared_ptr<T> &b)
{
    if (!a || !b) return !a && !b;
    return *a == *b;
}
}

std::shared_ptr<MBSDistributionSessionInfo> &DistributionSessionInfo::updateMBSDistributionSessionInfo(
    std::shared_ptr<MBSDistributionSessionInfo> new_mbs_dist_session_infos)
{

    // --------------------------------------------------------------------
    // 1. Unrestricted updates
    // --------------------------------------------------------------------
    m_mbsDistributionSessionInfo->setMbsServInfo(std::move(new_mbs_dist_session_infos->getMbsServInfo()));

    m_mbsDistributionSessionInfo->setMbsFSAId(std::move(new_mbs_dist_session_infos->getMbsFSAId()));

    m_mbsDistributionSessionInfo->setTgtServAreas(std::move(new_mbs_dist_session_infos->getTgtServAreas()));

    // TS 26.502 clause 4.5.6 lists these among the parameters the MBS Application
    // Provider may update at any time, alongside mbsServInfo/mbsFSAId/tgtServAreas
    // above -- not gated on INACTIVE like the block below.
    m_mbsDistributionSessionInfo->setExtTgtServAreas(std::move(new_mbs_dist_session_infos->getExtTgtServAreas()));
    m_mbsDistributionSessionInfo->setNrRedCapUeInfo(std::move(new_mbs_dist_session_infos->getNrRedCapUeInfo()));

    // --------------------------------------------------------------------
    // 2. Conditional updates – only when the session is INACTIVE
    // --------------------------------------------------------------------
    std::optional<std::shared_ptr< DistSessionState > > dist_session_state = m_mbsDistributionSessionInfo->getMbsDistSessState();
    bool is_inactive = dist_session_state.has_value() && dist_session_state.value()->getValue() == DistSessionState::VAL_INACTIVE;

    // The attributes handled here are mutable only while the Distribution Session is INACTIVE, so a
    // PATCH touching any of them in another state is rejected outright rather than accepted and
    // dropped: accepting it would return 200 while echoing back the unchanged value.
    //
    // TS 29.580 V18.8.0 clause 5.3.2.4.2 defines the class. Its list of what may be updated only if
    // the corresponding MBS Distribution Session is in the INACTIVE state (stated without quotation
    // marks: the specification writes the state name inside its own quotation marks, which cannot be
    // nested in a quoted sentence) covers every attribute of
    // the map entry except mbsSessionId, mbsDistSessionId and locationDependent (handled separately
    // above) and the always-updatable mbsServInfo, mbsFSAId, tgtServAreas, extTgtServAreas and
    // NrRedCapUeInfo (section 1 above). That leaves maxContBitRate, maxContDelay, distrMethod,
    // fecConfig, objDistrInfo, pckDistrInfo, trafficMarkingInfo, multiplexedServFlag, restrictedFlag
    // and associatedSessionId, all treated alike here.
    if (!is_inactive) {
        if (!optionalPtrFieldsEqual(m_mbsDistributionSessionInfo->getObjDistrInfo(), new_mbs_dist_session_infos->getObjDistrInfo()) ||
            !optionalPtrFieldsEqual(m_mbsDistributionSessionInfo->getPckDistrInfo(), new_mbs_dist_session_infos->getPckDistrInfo()) ||
            m_mbsDistributionSessionInfo->getMaxContBitRate() != new_mbs_dist_session_infos->getMaxContBitRate() ||
            m_mbsDistributionSessionInfo->getMaxContDelay() != new_mbs_dist_session_infos->getMaxContDelay() ||
            !ptrFieldsEqual(m_mbsDistributionSessionInfo->getDistrMethod(), new_mbs_dist_session_infos->getDistrMethod()) ||
            !optionalPtrFieldsEqual(m_mbsDistributionSessionInfo->getFecConfig(), new_mbs_dist_session_infos->getFecConfig()) ||
            m_mbsDistributionSessionInfo->getTrafficMarkingInfo() != new_mbs_dist_session_infos->getTrafficMarkingInfo() ||
            m_mbsDistributionSessionInfo->getMultiplexedServFlag() != new_mbs_dist_session_infos->getMultiplexedServFlag() ||
            m_mbsDistributionSessionInfo->getRestrictedFlag() != new_mbs_dist_session_infos->getRestrictedFlag() ||
            !optionalPtrFieldsEqual(m_mbsDistributionSessionInfo->getAssociatedSessionId(), new_mbs_dist_session_infos->getAssociatedSessionId())) {
            throw ModelException(
                "maxContBitRate/maxContDelay/distrMethod/fecConfig/objDistrInfo/pckDistrInfo/trafficMarkingInfo/"
                "multiplexedServFlag/restrictedFlag/associatedSessionId cannot be modified while the MBS "
                "Distribution Session is not INACTIVE",
                "MBSDistributionSessionInfo", "objDistrInfo",
                fiveg_mag_reftools::ProblemCause::MODIFICATION_NOT_ALLOWED);
        }
    }

    if (is_inactive) {
        // ----- Max Continuous Bit Rate -----
        m_mbsDistributionSessionInfo->setMaxContBitRate(std::move(new_mbs_dist_session_infos->getMaxContBitRate()));

        // ----- Max Continuous Delay -----
        m_mbsDistributionSessionInfo->setMaxContDelay(std::move(new_mbs_dist_session_infos->getMaxContDelay()));

        // ----- Distribution Method -----
        m_mbsDistributionSessionInfo->setDistrMethod(std::move(new_mbs_dist_session_infos->getDistrMethod()));

        // ----- FEC Config -----
        m_mbsDistributionSessionInfo->setFecConfig(std::move(new_mbs_dist_session_infos->getFecConfig()));

        // ----- Object Distribution Method Info -----
        m_mbsDistributionSessionInfo->setObjDistrInfo(std::move(new_mbs_dist_session_infos->getObjDistrInfo()));

        // ----- Packet Distribution Method Info -----
        m_mbsDistributionSessionInfo->setPckDistrInfo(std::move(new_mbs_dist_session_infos->getPckDistrInfo()));

        // ----- Traffic Marking Info -----
        m_mbsDistributionSessionInfo->setTrafficMarkingInfo(std::move(new_mbs_dist_session_infos->getTrafficMarkingInfo()));

        // ----- Multiplexed Service Flag -----
        m_mbsDistributionSessionInfo->setMultiplexedServFlag(std::move(new_mbs_dist_session_infos->getMultiplexedServFlag()));

        // ----- Restricted Flag -----
        m_mbsDistributionSessionInfo->setRestrictedFlag(std::move(new_mbs_dist_session_infos->getRestrictedFlag()));

        // ----- Associated Session Id -----
        m_mbsDistributionSessionInfo->setAssociatedSessionId(std::move(new_mbs_dist_session_infos->getAssociatedSessionId()));
    }

    m_mbsDistributionSessionInfo->setMbsDistSessState(std::move(new_mbs_dist_session_infos->getMbsDistSessState()));

    return m_mbsDistributionSessionInfo;
}

UniqueMbsSessionId DistributionSessionInfo::getUniqueMbsSessionId() const
{
    const auto &mbs_session_id = getMbsSessionId();
    if (!mbs_session_id) return UniqueMbsSessionId();
    const auto &mbs_service_area = getTgtServAreas();
    const auto &ext_mbs_service_area = getExtTgtServAreas();
    return UniqueMbsSessionId(!!mbs_session_id->getSsm(), mbs_session_id, mbs_service_area, ext_mbs_service_area);
}

std::shared_ptr<MbsSessionId> DistributionSessionInfo::getMbsSessionId() const
{
    if (!m_mbsDistributionSessionInfo) return nullptr;
    const auto &mbs_session_id = m_mbsDistributionSessionInfo->getMbsSessionId();
    if (!mbs_session_id) return nullptr;
    return mbs_session_id.value();
}

std::shared_ptr<reftools::mbsf::MbsServiceArea> DistributionSessionInfo::getTgtServAreas() const
{
    if (!m_mbsDistributionSessionInfo) return nullptr;
    const auto &mbs_service_area = m_mbsDistributionSessionInfo->getTgtServAreas();
    if (!mbs_service_area) return nullptr;
    return mbs_service_area.value();
}

std::shared_ptr<reftools::mbsf::ExternalMbsServiceArea> DistributionSessionInfo::getExtTgtServAreas() const
{
    if (!m_mbsDistributionSessionInfo) return nullptr;
    const auto &ext_mbs_service_area = m_mbsDistributionSessionInfo->getExtTgtServAreas();
    if (!ext_mbs_service_area) return nullptr;
    return ext_mbs_service_area.value();
}


void DistributionSessionInfo::addEventSubscription(const std::weak_ptr<UserDataIngStatSubsc> &stat_subscription, std::shared_ptr< reftools::mbsf::Event > event)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const std::shared_ptr<UserDataIngStatSubsc> owner(stat_subscription.lock());
    std::shared_ptr<DistributionSessionInfoSubscription> found;
    for (const auto &subscription : m_mbsDistributionSessionInfoSubscriptions) {
        if (subscription->userDataIngStatSubsc().lock() == owner) {
            found = subscription;
            break;
        }
    }
    if (!found) {
        found.reset(new DistributionSessionInfoSubscription(weak_from_this(), stat_subscription));
        m_mbsDistributionSessionInfoSubscriptions.push_back(found);
    }
    found->setEvents(event);
}

void DistributionSessionInfo::resetEventSubscription(const std::weak_ptr<UserDataIngStatSubsc> &stat_subscription)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const std::shared_ptr<UserDataIngStatSubsc> owner(stat_subscription.lock());
    for (const auto &subscription : m_mbsDistributionSessionInfoSubscriptions) {
        if (subscription->userDataIngStatSubsc().lock() == owner) subscription->resetEvents();
    }
}

void DistributionSessionInfo::removeEventSubscription(const std::weak_ptr<UserDataIngStatSubsc> &stat_subscription)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const std::shared_ptr<UserDataIngStatSubsc> owner(stat_subscription.lock());
    for (auto it = m_mbsDistributionSessionInfoSubscriptions.begin(); it != m_mbsDistributionSessionInfoSubscriptions.end();) {
        const std::shared_ptr<UserDataIngStatSubsc> subscribed((*it)->userDataIngStatSubsc().lock());
        if (subscribed == owner || !subscribed) {
            (*it)->resetEvents();
            it = m_mbsDistributionSessionInfoSubscriptions.erase(it);
        } else {
            ++it;
        }
    }
}

void DistributionSessionInfo::registerEvent(std::shared_ptr<DistSessionEventReport> dist_sess_event_report)
{
    m_eventTimestamps.registerEvent(dist_sess_event_report);
    //sendSubscriptionNotifications();

}

bool DistributionSessionInfo::resetDataIngestSessionEstablished() {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_dataIngestSessionEstablished = false;
    return m_dataIngestSessionEstablished;
};

bool DistributionSessionInfo::resetDataIngestSessionTerminated() {
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    m_dataIngestSessionTerminated = false;
    return m_dataIngestSessionTerminated;
};

void DistributionSessionInfo::registerEvent(SubscribedEvents::EventTypeBitMask event_type,
                                            const std::optional<std::string> &status_add_info)
{
    m_eventTimestamps.registerEvent(event_type, status_add_info);
    sendSubscriptionNotifications();
}

void DistributionSessionInfo::sendSubscriptionNotifications()
{
    /* Every subscription that names this Distribution Session is sent its notification, and not only the first that was made. */
    std::vector<std::shared_ptr<DistributionSessionInfoSubscription>> subscriptions;
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        subscriptions = m_mbsDistributionSessionInfoSubscriptions;
    }
    for (const auto &subscription : subscriptions) subscription->pushNotificationsEvent();
}

/* What the MBSTF reports of a Distribution Session is what the MBSF derives the start and the termination of the MBS User Data Ingest Session from. The
   subscribers to the events of the Ingest Session are told when the report has been processed, as it is the occurrence of the event, and not when something
   else happens to drive a pass over the subscriptions, which for a subscription that names events of the Ingest Session alone may be never.
   Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.9.2. */
static void notify_ingest_session_subscribers(const std::shared_ptr<UserDataIngSession> &ing_sess)
{
    if (!ing_sess) return;
    const std::string &ing_sess_id = ing_sess->userDataIngSessionId();
    for (const auto &entry : App::self().context()->userDataIngStatSubscs()) {
        const std::shared_ptr<UserDataIngStatSubsc> &stat_subsc = entry.second;
        if (!stat_subsc || stat_subsc->userDataIngSessionId() != ing_sess_id) continue;
        std::shared_ptr<Open5GSEvent> event(new DistributionSessionNotificationEvent(std::weak_ptr<UserDataIngStatSubsc>(stat_subsc)));
        App::self().ogsApp()->pushEvent(event);
    }
}

const DistSessionEventReportList::EventReportListType &DistributionSessionInfo::distributionSessionEventReports() const
{
    std::shared_ptr< DistSessionEventReportList > distribution_session_event_reports = m_statusNotifyReqData->getReportList();
    return distribution_session_event_reports->getEventReportList();
}

DistributionSessionInfo &DistributionSessionInfo::processStatusNotifyReqData(std::shared_ptr<UserDataIngSession> ing_sess, CJson &json, bool as_request)
{
    m_statusNotifyReqData.reset(new StatusNotifyReqData(json, as_request));
    //displayEventReports();
    distributionSessionEventReportsSort();
    //displayEventReports();
    processEvents(ing_sess);
    //std::list<std::optional<std::shared_ptr< DistSessionEventReport > >
    const DistSessionEventReportList::EventReportListType &dist_session_event_reports = distributionSessionEventReports();
    for (const auto &dist_session_event_report : dist_session_event_reports) {
        if (!dist_session_event_report.has_value()) continue;

        std::shared_ptr<DistSessionEventReport> dist_sess_event_report  = dist_session_event_report.value();
        if (!dist_sess_event_report) continue;
        registerEvent(dist_sess_event_report);
    }
    sendSubscriptionNotifications();
    notify_ingest_session_subscribers(ing_sess);

    return *this;
}

void DistributionSessionInfo::displayEventReports()
{
 const DistSessionEventReportList::EventReportListType &dist_session_event_reports = distributionSessionEventReports();
     for (const auto &dist_session_event_report : dist_session_event_reports) {
        if (!dist_session_event_report.has_value()) continue;

        std::shared_ptr<DistSessionEventReport> dist_sess_event_report  = dist_session_event_report.value();
        if (!dist_sess_event_report) continue;

        std::shared_ptr< DistSessionEventType > distribution_session_event_type = dist_sess_event_report->getEventType();
        DistSessionEventType dist_session_event_type = *distribution_session_event_type;

        std::optional<std::string> time_stamp = dist_sess_event_report->getTimeStamp();
        if (!time_stamp.has_value()) continue;
        ogs_info("Event:[%s] Timestamp: [%s]", distribution_session_event_type->getString().c_str(), time_stamp.value().c_str());

    }
}

DistributionSessionInfo &DistributionSessionInfo::distributionSessionEventReportsSort()
{

    std::multimap<std::chrono::system_clock::time_point, std::shared_ptr<DistSessionEventReport>> dist_session_event_reports_sorted;
    std::shared_ptr< DistSessionEventReportList > sorted_distribution_session_event_reports = nullptr;
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    //std::shared_ptr< DistSessionEventReportList > distribution_session_event_reports = m_statusNotifyReqData->getReportList();
    //DistSessionEventReportList::EventReportListType dist_session_event_reports = distribution_session_event_reports->getEventReportList();
    const DistSessionEventReportList::EventReportListType &dist_session_event_reports = distributionSessionEventReports();
    for (const auto &dist_session_event_report : dist_session_event_reports) {
        if (!dist_session_event_report.has_value()) continue;
        std::shared_ptr<DistSessionEventReport> dist_sess_event_report  = dist_session_event_report.value();
        if (!dist_sess_event_report) continue;
        std::optional<std::string> time_stamp = dist_sess_event_report->getTimeStamp();
        if (!time_stamp.has_value()) continue;
        std::chrono::system_clock::time_point tp = to_time_point_iso8601(time_stamp.value());
        if (tp == std::chrono::system_clock::time_point{}) {
            ogs_error("Epoch parse failed");
            continue;
        }
        dist_session_event_reports_sorted.emplace(tp, dist_sess_event_report);

    }
    for (const auto &dist_session_event_report_sorted : dist_session_event_reports_sorted) {
        if (!sorted_distribution_session_event_reports){
            sorted_distribution_session_event_reports.reset(new DistSessionEventReportList());
        }
        sorted_distribution_session_event_reports->addEventReportList(std::move(dist_session_event_report_sorted.second));
    }
    //dist_session_event_reports.clearEventReportList()
    m_statusNotifyReqData->setReportList(std::move(sorted_distribution_session_event_reports));

    return *this;
}

/* An error reported by the MBSTF for a Distribution Session the MBSF has as ACTIVE is of a severity that the Distribution Session cannot continue, so the
   MBSF takes it through DEACTIVATING (the Ingest Session does so: the announcement, the MB-SMF and the MBSTF). A failure in any other state is not handled here.
   Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
static void deactivate_on_severe_error(const DistributionSessionInfo &info, const std::shared_ptr<UserDataIngSession> &ing_sess,
                                       DistSessionEventType::Enum event_type)
{
    const auto &state = info.distSessionState();
    if (!state || !state.value() || !severeerror::isSevere(event_type, state.value()->getValue())) return;
    ing_sess->forEachDistributionSessionInfo([&info, &ing_sess](const auto &id, const auto &context) -> bool {
        if (context->distributionSessionInfo.get() == &info) {
            ing_sess->deactivateOnSevereError(context);
            return false;
        }
        return true;
    });
}

DistributionSessionInfo &DistributionSessionInfo::processEvents(std::shared_ptr<UserDataIngSession> ing_sess)
{
    std::lock_guard<std::recursive_mutex> lock(m_mutex);
    const DistSessionEventReportList::EventReportListType &dist_session_event_reports = distributionSessionEventReports();
    for (const auto &dist_session_event_report : dist_session_event_reports) {
        if (!dist_session_event_report.has_value()) continue;
        std::shared_ptr<DistSessionEventReport> dist_sess_event_report  = dist_session_event_report.value();
        if (!dist_sess_event_report) continue;
        std::shared_ptr< DistSessionEventType > distribution_session_event_type = dist_sess_event_report->getEventType();
        DistSessionEventType dist_session_event_type = *distribution_session_event_type;
        switch (dist_session_event_type) {
        case DistSessionEventType::VAL_SERVICE_MANAGEMENT_FAILURE:
            deactivate_on_severe_error(*this, ing_sess, dist_session_event_type.getValue());
            processServiceManagementFailure(dist_sess_event_report);
            break;
        case DistSessionEventType::VAL_DATA_INGEST_FAILURE:
            deactivate_on_severe_error(*this, ing_sess, dist_session_event_type.getValue());
            processDataIngestFailure(dist_sess_event_report);
            break;
        case DistSessionEventType::VAL_DATA_INGEST_SESSION_ESTABLISHED:
            m_dataIngestSessionEstablished = true;
            contextReportedState(ing_sess, DistSessionState::VAL_ESTABLISHED);
            break;
        case DistSessionEventType::VAL_DATA_INGEST_SESSION_TERMINATED:
            m_dataIngestSessionTerminated = true;
            contextReportedState(ing_sess, DistSessionState::VAL_DEACTIVATING);
            break;
        case DistSessionEventType::VAL_SESSION_DEACTIVATED:
            m_dataIngestSessionDeactivated = true;
            contextReportedState(ing_sess, DistSessionState::VAL_INACTIVE);
            break;
        case DistSessionEventType::VAL_SESSION_ACTIVATED:
            m_dataIngestSessionActivated = true;
            contextReportedState(ing_sess, DistSessionState::VAL_ACTIVE);
            break;
        default:
            continue;
       }
    }

    continueStateTransitions(ing_sess);

    return *this;

}

void DistributionSessionInfo::processDataIngestFailure(std::shared_ptr<DistSessionEventReport> dist_sess_event_report)
{
    std::shared_ptr< DistSessionState > dist_session_state(new DistSessionState());
    *dist_session_state = DistSessionState::VAL_INACTIVE;

    setState(dist_session_state);

    std::shared_ptr< DistSessionEventType > dist_session_event(new DistSessionEventType());
    *dist_session_event = DistSessionEventType::VAL_SESSION_DEACTIVATED;

    std::shared_ptr<DistSessionEventReport> dist_session_event_report(new DistSessionEventReport());
    dist_session_event_report->setEventType(dist_session_event);
    dist_session_event_report->setTimeStamp(dist_sess_event_report->getTimeStamp());
    registerEvent(dist_session_event_report);
}

void DistributionSessionInfo::processServiceManagementFailure(std::shared_ptr<DistSessionEventReport> dist_sess_event_report)
{
    std::shared_ptr< DistSessionState > dist_session_state(new DistSessionState());
    *dist_session_state = DistSessionState::VAL_INACTIVE;

    setState(dist_session_state);

    std::shared_ptr< DistSessionEventType > dist_session_event(new DistSessionEventType());
    *dist_session_event = DistSessionEventType::VAL_SESSION_DEACTIVATED;

    std::shared_ptr<DistSessionEventReport> dist_session_event_report(new DistSessionEventReport());
    dist_session_event_report->setEventType(dist_session_event);
    dist_session_event_report->setTimeStamp(dist_sess_event_report->getTimeStamp());
    registerEvent(dist_session_event_report);
}

void DistributionSessionInfo::setState(std::shared_ptr< DistSessionState > dist_session_state)
{
    m_mbsDistributionSessionInfo->setMbsDistSessState(std::move(dist_session_state));
}

std::shared_ptr<AvailabilityInfo> DistributionSessionInfo::populateAvailabilityInfo(bool broadcast_service)
{
    if (!m_mbsDistributionSessionInfo) return nullptr;

    const std::optional<std::shared_ptr< reftools::mbsf::MbsServiceArea > > &tgt_serv_areas = m_mbsDistributionSessionInfo->getTgtServAreas();
    const  std::optional<std::string > &mbs_fSa_id = m_mbsDistributionSessionInfo->getMbsFSAId();
    const auto &nr_red_cap_ue_info = m_mbsDistributionSessionInfo->getNrRedCapUeInfo();
    const bool target_ue_classes = broadcast_service && nr_red_cap_ue_info.has_value() && nr_red_cap_ue_info.value();
    /* The Intended Service Areas the operator configured for the MBS FSA of a Broadcast session are announced with its target service areas.
       Basis: 3GPP TS 38.300 V19.5.0, clause 16.14.12. */
    const auto intended_service_areas = broadcast_service ? App::self().context()->intendedServiceAreasFor(mbs_fSa_id)
                                                          : std::vector<intendedservicearea::Area>();
    /* The radio frequencies of a Broadcast session are announced as its nrParameters, which a Broadcast session has whatever else it gives, so they make the
       AvailabilityInformation by themselves. Their values come from mbsf.nrParameters (see Context.hh), the OAM interface not being defined for the MBSF, and the
       provisioning of a Broadcast session that has none is refused (IngSessionBodyRules.hh).
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.9. */
    const auto frequencies = broadcast_service ? App::self().context()->nrFrequenciesFor(mbs_fSa_id) : std::vector<Context::NrFrequency>();
    if (broadcast_service && frequencies.empty()) {
        ogs_warn("No NR frequency is configured (mbsf.nrParameters) for a Broadcast MBS Distribution Session with mbsFSAId \"%s\": "
                 "its AvailabilityInformation is announced without nrParameters",
                 mbs_fSa_id ? mbs_fSa_id->c_str() : "(none)");
    }
    if (!tgt_serv_areas.has_value() && !mbs_fSa_id.has_value() && !target_ue_classes && intended_service_areas.empty() && frequencies.empty()) return nullptr;
    std::shared_ptr<AvailabilityInfo> availability_info(new AvailabilityInfo(tgt_serv_areas, mbs_fSa_id));
    availability_info->addTargetServiceArea(intendedservicearea::targetServiceArea(intended_service_areas));
    if (broadcast_service) {
        /* The Target UE classes are what the Application Provider gave as nrRedCapUeInfo, for a broadcast session only.
           Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.9. */
        availability_info->setNrRedCapUeInfo(nr_red_cap_ue_info);
        for (const auto &freq : frequencies) {
            availability_info->addNrParameters(freq.freqBandIndicator, freq.aRFCNValue);
        }
    }
    return availability_info;
}

std::optional<std::list<std::shared_ptr<AvailabilityInfo>>> DistributionSessionInfo::availabilityInfos(bool broadcast_service)
{
    if (!m_mbsDistributionSessionInfo) return std::nullopt;
    std::optional<std::list<std::shared_ptr<AvailabilityInfo>>> availability_infos = std::nullopt;
    std::shared_ptr<AvailabilityInfo> availability_info = populateAvailabilityInfo(broadcast_service);
    if (availability_info) {
        availability_infos = std::list<std::shared_ptr<AvailabilityInfo>>{availability_info};
    }
    return availability_infos;
}

std::optional<std::list<std::shared_ptr<ApplicationServiceDesc>>> DistributionSessionInfo::applicationServiceDescriptions()
{
    std::optional< std::list< std::shared_ptr<ApplicationServiceDesc> > > application_service_descs = std::nullopt;

    if (m_mbsDistributionSessionInfo) {
        auto &obj_dist_method_info = m_mbsDistributionSessionInfo->getObjDistrInfo();
        if (obj_dist_method_info && obj_dist_method_info.value()) {
            auto &dist_method_info = obj_dist_method_info.value();
            /* Only an OBJECT_STREAMING session has Application Service Entry Point documents among its object acquisition identifiers: those of the
               other operating modes are the URL of an object manifest or of objects, and a Distribution Session Description has at most one of them in this release.
               See ApplicationServiceEntryPointRules.hh.
               Basis: 3GPP TS 26.517 V19.3.0, clauses 5.1.1 and 5.2.4. */
            {
                std::string entry_point_prefix;
                const auto &obj_distr_uri = dist_method_info->getObjDistrUri();
                if (!obj_distr_uri) {
                    const auto &obj_ing_uri = dist_method_info->getObjIngUri();
                    if (!obj_ing_uri) return std::nullopt;
                    entry_point_prefix = trim_slashes(obj_ing_uri.value()) + "/";
                } else {
                    entry_point_prefix = trim_slashes(obj_distr_uri.value()) + "/";
                }

                const auto &operating_mode = dist_method_info->getOperatingMode();
                const bool streaming = operating_mode && operating_mode->getValue() == ObjDistributionOperatingMode::VAL_STREAMING;

                application_service_descs = std::list< std::shared_ptr<ApplicationServiceDesc> >();
                std::vector<std::string> acquisition_ids;
                for (const auto &obj_acq_id : dist_method_info->getObjAcqIds()) {
                    if (obj_acq_id.has_value()) acquisition_ids.push_back(obj_acq_id.value());
                }
                for (const auto &member : entrypoint::announced(streaming, entry_point_prefix, acquisition_ids)) {
                    application_service_descs->emplace_back(new ApplicationServiceDesc(member.locator, member.contentType));
                }
                if (application_service_descs.value().empty()) application_service_descs.reset();
            }
        }
    }

    return application_service_descs;
}

std::optional<std::shared_ptr<ObjRepairParameters>> DistributionSessionInfo::populateObjRepairParameters(const std::string &user_data_ing_session_id, const std::string &distribution_session_info_key, const std::optional<std::string> &known_mbstf_distribution_session_id)
{
    if (!m_mbsDistributionSessionInfo) return std::nullopt;

    if (!App::self().context()->objectRepairParameters.objectRepairBaseLocator.has_value() ||
                    !App::self().context()->objectRepairParameters.backOffParametersOffsetTime ||
                    !App::self().context()->objectRepairParameters.backOffParametersRandomTimePeriod)
    {
        return std::nullopt;
    }

    std::optional<std::shared_ptr< ObjectDistrMethInfo > > obj_dist_method_info = m_mbsDistributionSessionInfo->getObjDistrInfo();
    if (!obj_dist_method_info.has_value()) return std::nullopt;
    if (obj_dist_method_info.has_value()) {
        std::shared_ptr< ObjectDistrMethInfo > dist_method_info = obj_dist_method_info.value();

        const std::optional<std::string > &obj_distr_uri = dist_method_info->getObjDistrUri();
        if (!obj_distr_uri.has_value()) return std::nullopt;

        /* Announcing repair parameters for a segment streaming session would invite a conformant MBS
           Client to run the post-session Object Repair procedure on it, which this Release forbids.

           TS 26.517 V18.6.0 clause 6.2.3.1: “The Object Repair mechanism for FLUTE shall not be used with the OBJECT_STREAMING mode (as specified in clause 6.2.3.5) in this Release.”

           Enforced here rather than in the client: the client cannot decline what it is never told
           about, and the operating mode is known at this point while the client only sees the
           announcement. The operator's objectRepairParameters configuration stays in effect for every
           other operating mode. */
        const auto &operating_mode = dist_method_info->getOperatingMode();
        if (operating_mode && operating_mode->getValue() == ObjDistributionOperatingMode::VAL_STREAMING) {
            ogs_debug("Object Repair parameters withheld for a segment streaming Distribution Session, "
                      "per TS 26.517 clause 6.2.3.1");
            return std::nullopt;
        }

        //auto obj_repair_parameters = std::make_shared<ObjRepairParameters>(std::optional<std::string>{obj_distr_uri});


        /* The identifier of the session in the MBSTF, which the MBS AS co-located with the MBSTF finds the session's objects by. */
        std::string mbstf_distribution_session_id;
        if (known_mbstf_distribution_session_id.has_value()) {
            mbstf_distribution_session_id = *known_mbstf_distribution_session_id;
        } else {
            try {
                const auto context_data = UserDataIngSession::find(user_data_ing_session_id)->getDistributionSessionInfoData(distribution_session_info_key);
                if (context_data) mbstf_distribution_session_id = context_data->mbstfDistSessionId;
            } catch (const std::out_of_range &) {
                // no such Ingest Session: no identifier, and a locator that needs one is then not announced
            }
        }

        std::shared_ptr<ObjRepairParameters> obj_repair_parameters(new ObjRepairParameters(user_data_ing_session_id, distribution_session_info_key, dist_method_info->getObjDistrUri(), mbstf_distribution_session_id));
        return obj_repair_parameters;
    }
    return std::nullopt;

}


std::optional<std::string> DistributionSessionInfo::objRepairUri(const std::string &user_data_ing_session_id, const std::string &distribution_session_info_key, const std::string &mbstf_distribution_session_id)
{
    /* The URL is the one that the announcement gives the MBS Client as the object repair base locator, and it is there under the same conditions, so what the
       Application Provider is answered with and what is announced do not differ.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.5. */
    const auto parameters = populateObjRepairParameters(user_data_ing_session_id, distribution_session_info_key, mbstf_distribution_session_id);
    if (!parameters.has_value() || !parameters.value()) return std::nullopt;
    return parameters.value()->objectRepairBaseLocator();
}

std::optional<std::shared_ptr<ObjRepairParameters>> DistributionSessionInfo::populateInSessionObjRepairParameters(const std::string &user_data_ing_session_id, const std::string &distribution_session_info_key)
{
    if (!m_mbsDistributionSessionInfo) return std::nullopt;

    const auto &repair_config = App::self().context()->objectRepairParameters;
    if (!repair_config.objectRepairBaseLocator.has_value()) return std::nullopt;

    const auto &obj_dist_method_info = m_mbsDistributionSessionInfo->getObjDistrInfo();
    if (!obj_dist_method_info.has_value() || !obj_dist_method_info.value()) return std::nullopt;
    const auto &dist_method_info = obj_dist_method_info.value();
    const auto &obj_distr_uri = dist_method_info->getObjDistrUri();
    if (!obj_distr_uri.has_value()) return std::nullopt;

    const auto &operating_mode = dist_method_info->getOperatingMode();
    const bool streaming = operating_mode && operating_mode->getValue() == ObjDistributionOperatingMode::VAL_STREAMING;

    /* The identifier of the session in the MBSTF, which the MBS AS co-located with the MBSTF finds the session's objects by. */
    std::string mbstf_distribution_session_id;
    try {
        const auto context_data = UserDataIngSession::find(user_data_ing_session_id)->getDistributionSessionInfoData(distribution_session_info_key);
        if (context_data) mbstf_distribution_session_id = context_data->mbstfDistSessionId;
    } catch (const std::out_of_range &) {
        // no such Ingest Session: no identifier, and a locator that needs one is then not announced
    }
    const auto repair_base_locator = announcedRepairBaseLocator(repair_config.objectRepairBaseLocator.value(), repair_config.hostedByMbstf, user_data_ing_session_id,
                                                                distribution_session_info_key, mbstf_distribution_session_id, obj_distr_uri);
    objectrepair::InSessionSettings settings;
    settings.offsetTime = repair_config.inSessionOffsetTime;
    settings.randomTimePeriod = repair_config.inSessionRandomTimePeriod;
    settings.repairLimitPercentage = repair_config.inSessionRepairLimitPercentage;
    const auto in_session = objectrepair::inSession(settings, streaming, repair_base_locator, obj_distr_uri);
    if (!in_session.has_value()) return std::nullopt;
    return std::shared_ptr<ObjRepairParameters>(new ObjRepairParameters(in_session.value()));
}

std::shared_ptr<DistributionSessionDesc> DistributionSessionInfo::populateDistributionSessionDesc(const std::string &user_data_ing_session_id, const std::string &distribution_session_info_key, bool broadcast_service)
{
    if (!m_mbsDistributionSessionInfo) return nullptr;

    /* The key of the Distribution Session is any unique string (TS 29.580 V19.6.0, Table 6.2.6.2.2-1, mbsDisSessInfos), and the locator is a URL: the key is one segment of it.
       The locator is the absolute URL of the document at the co-located server, which its body part in the bundle has as Content-Location.
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.4. */
    std::string session_description_locator = App::self().context()->sessionDescriptionLocator(user_data_ing_session_id, distribution_session_info_key);

    /* The conformance profiles are the ones the operator lists, because the Application Provider has no attribute to give them; none stands for the Baseline profile.
       Basis: 3GPP TS 26.517 V19.3.0, clause 12.2. */
    const std::vector<std::string> profiles = conformanceprofile::listed(App::self().context()->conformanceProfiles);
    std::optional<std::list<std::string>> conformance_profiles;
    if (!profiles.empty()) conformance_profiles = std::list<std::string>(profiles.begin(), profiles.end());

    std::shared_ptr<DistributionSessionDesc> distribution_session_desc(new DistributionSessionDesc(m_mbsDistributionSessionInfo->getDistrMethod(), session_description_locator, applicationServiceDescriptions(), populateObjRepairParameters(user_data_ing_session_id, distribution_session_info_key), availabilityInfos(broadcast_service), conformance_profiles));
    /* How the MBS Client keeps its clock for this Distribution Session is what the operator configured, and none is left to SIB9.
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.11. */
    distribution_session_desc->setTimeSynchronizationParameters(App::self().context()->timeSynchronizationParameters());
    /* The parameters of the repair during the session, which the operator gives apart from those of the repair after it.
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.1.1. */
    distribution_session_desc->setInSessionObjectRepairParameters(populateInSessionObjRepairParameters(user_data_ing_session_id, distribution_session_info_key));
    return distribution_session_desc;
}

void DistributionSessionInfo::validate() const
{
    /* TS 29.580 V18.8.0 clause 6.2.6.2.3, type MBSDistributionSessionInfo, attribute objDistrInfo: “This attribute shall be present only when the "distrMethod" attribute value is set to "OBJECT".”
     *
     * TS 29.580 V18.8.0 clause 6.2.6.2.3, type MBSDistributionSessionInfo, attribute pckDistrInfo: “This attribute shall be present only when the "distrMethod" attribute is set to "PACKET".”
     *
     * "Only when" binds in both directions, so the parameters for a method that was not chosen are
     * refused as well as the missing parameters for the one that was. Both refusals are raised as a
     * ModelException, which the request handlers turn into a 400 naming the attribute: a
     * std::runtime_error here reached no catch at all and ended the process, so a request naming
     * PACKET while carrying objDistrInfo terminated the MBSF.
     */
    if (!m_mbsDistributionSessionInfo) {
        throw ModelException("No MBSDistributionSessionInfo to validate", "MBSDistributionSessionInfo", std::string(),
                             fiveg_mag_reftools::ProblemCause::SYSTEM_FAILURE);
    }
    const auto &distr_method = m_mbsDistributionSessionInfo->getDistrMethod();
    if (!distr_method) {
        throw ModelException("distrMethod must be present", "MBSDistributionSessionInfo", "distrMethod",
                             fiveg_mag_reftools::ProblemCause::MANDATORY_IE_MISSING);
    }
    const auto &obj_dist_method_info = m_mbsDistributionSessionInfo->getObjDistrInfo();
    const auto &pkt_dist_method_info = m_mbsDistributionSessionInfo->getPckDistrInfo();

    switch (distr_method->getValue()) {
    case DistributionMethod::VAL_OBJECT:
        if (!obj_dist_method_info) {
            throw ModelException("objDistrInfo must be present when distrMethod is OBJECT",
                                 "MBSDistributionSessionInfo", "objDistrInfo",
                                 fiveg_mag_reftools::ProblemCause::MANDATORY_IE_MISSING);
        }
        if (pkt_dist_method_info) {
            throw ModelException("pckDistrInfo must not be present when distrMethod is OBJECT",
                                 "MBSDistributionSessionInfo", "pckDistrInfo",
                                 fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
        }
        /* TS 29.580 V18.8.0 clause 6.2.6.2.5, type ObjectDistrMethInfo, attribute objIngUri: “When the "objDistrUri" attribute is present, this attribute shall also be present.”
         *
         * The ingest URI carries the URL prefix the MBSTF replaces with the distribution base URL
         * to derive each object's distribution URI, so a distribution URI given without one leaves
         * the MBSTF nothing to rewrite.
         *
         * Except where the MBSF is the one that supplies it. TS 29.580 V18.8.0 table 6.2.6.2.5-1, NOTE 2: “When the "objAcqMethod" attribute is set to "PUSH", this attribute may be provided by the MBSF in the response to the creation and/or update/modification request of the corresponding MBS User Data Ingest Session.”
         *
         * In PUSH mode the ingest base URL belongs to the MBSTF, which returns it as
         * objIngestBaseUrl, and processDistSession() copies it into objIngUri before the MBSF
         * answers. The consumer cannot know it beforehand, so requiring it on the request would make
         * PUSH with URL replacement impossible to ask for. The row's rule is read as holding for the
         * resource the MBSF returns, which NOTE 2 makes the MBSF responsible for completing.
         */
        {
            const auto &acq_method = obj_dist_method_info.value()->getObjAcqMethod();
            const bool mbsf_supplies_ing_uri =
                acq_method && acq_method->getValue() == reftools::mbsf::ObjAcquisitionMethod::VAL_PUSH;
            if (obj_dist_method_info.value()->getObjDistrUri() && !obj_dist_method_info.value()->getObjIngUri() &&
                !mbsf_supplies_ing_uri) {
                throw ModelException("objIngUri must be present when objDistrUri is present",
                                     "ObjectDistrMethInfo", "objDistrInfo.objIngUri",
                                     fiveg_mag_reftools::ProblemCause::MANDATORY_IE_MISSING);
            }
        }
        break;
    case DistributionMethod::VAL_PACKET:
        if (!pkt_dist_method_info) {
            throw ModelException("pckDistrInfo must be present when distrMethod is PACKET",
                                 "MBSDistributionSessionInfo", "pckDistrInfo",
                                 fiveg_mag_reftools::ProblemCause::MANDATORY_IE_MISSING);
        }
        if (obj_dist_method_info) {
            throw ModelException("objDistrInfo must not be present when distrMethod is PACKET",
                                 "MBSDistributionSessionInfo", "objDistrInfo",
                                 fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
        }
        break;
    default:
        break;
    }
}

void DistributionSessionInfo::contextReportedState(const std::shared_ptr<UserDataIngSession> &ing_sess,
                                                   DistSessionState::Enum state)
{
    ing_sess->forEachDistributionSessionInfo([this,state,ing_sess](const auto &id, const auto &context) -> bool {
        if (context->distributionSessionInfo.get() == this) {
            context->last_reported_state = state;
            /* A replica that reports ACTIVE is sending: the parameters of the object repair may have changed since the clients were given them. */
            if (state == DistSessionState::VAL_ACTIVE) {
                ing_sess->refreshAssociatedProcedureDescription(context);
                ing_sess->refreshMikeyInBand(context);
            }
            return false;
        }
        return true;
    });
}

void DistributionSessionInfo::continueStateTransitions(const std::shared_ptr<UserDataIngSession> &ing_sess)
{
    ing_sess->forEachDistributionSessionInfo([this,ing_sess](const auto &id, const auto &context) -> bool {
        if (context->distributionSessionInfo.get() == this) {
            const auto &want_state = context->info->getMbsDistSessState();
            if (want_state && context->last_reported_state.getValue() == DistSessionState::VAL_INACTIVE &&
                want_state.value()->getValue() == DistSessionState::VAL_ESTABLISHED) {
                // transitioning through INACTIVE to ESTABLISHED
                setState(want_state.value());
                context->stateUpdate = true;
                ing_sess->sendLocalEventPatch(context->distSessionInfoKey);
            }
            return false;
        }
        return true;
    });
}

void DistributionSessionInfo::setMbsDistributionSessionInfo(
                std::shared_ptr<reftools::mbsf::ObjDistributionOperatingMode> operating_mode,
                std::shared_ptr< reftools::mbsf::ObjAcquisitionMethod > obj_acquisition_method,
                const reftools::mbsf::ObjectDistrMethInfo::ObjAcqIdsType &acq_ids,
                const std::shared_ptr< DistributionMethod > distribution_method,
                const std::string &ssm_source_address, const std::string &ssm_destination_address,
                const std::string &mbr,
                std::optional<std::shared_ptr< DistSessionState > > dist_session_state)
{
    const std::shared_ptr<reftools::mbsf::ObjectDistrMethInfo > obj_distr_method_info = populateObjectDistrMethInfo(operating_mode, obj_acquisition_method, acq_ids);
    const std::shared_ptr<reftools::mbsf::MbsSessionId > mbs_session_id = populateMbsSessionId(ssm_source_address, ssm_destination_address);

    m_mbsDistributionSessionInfo.reset(new MBSDistributionSessionInfo());
    m_mbsDistributionSessionInfo->setObjDistrInfo(obj_distr_method_info);
    m_mbsDistributionSessionInfo->setMbsSessionId(mbs_session_id);
    m_mbsDistributionSessionInfo->setDistrMethod(distribution_method);
    m_mbsDistributionSessionInfo->setMaxContBitRate(mbr);
    m_mbsDistributionSessionInfo->setMbsDistSessState(dist_session_state);

}

const std::shared_ptr<reftools::mbsf::ObjectDistrMethInfo > DistributionSessionInfo::populateObjectDistrMethInfo(std::shared_ptr<reftools::mbsf::ObjDistributionOperatingMode> operating_mode, std::shared_ptr< reftools::mbsf::ObjAcquisitionMethod > obj_acquisition_method, const reftools::mbsf::ObjectDistrMethInfo::ObjAcqIdsType &acq_ids)
{
    std::shared_ptr<reftools::mbsf::ObjectDistrMethInfo > obj_distr_info = nullptr;

    obj_distr_info.reset(new ObjectDistrMethInfo());
    obj_distr_info->setOperatingMode(operating_mode);
    obj_distr_info->setObjAcqMethod(obj_acquisition_method);
    obj_distr_info->setObjAcqIds(acq_ids);

    return obj_distr_info;
}

const std::shared_ptr<reftools::mbsf::MbsSessionId > DistributionSessionInfo::populateMbsSessionId(const std::string &ssm_source_address, const std::string &ssm_destination_address)
{

    std::shared_ptr<reftools::mbsf::MbsSessionId > mbs_session_id = nullptr;
    const std::shared_ptr<reftools::mbsf::Ssm> ssm = populateSsm(ssm_source_address, ssm_destination_address);
    mbs_session_id.reset(new MbsSessionId());
    mbs_session_id->setSsm(std::move(ssm));
    return mbs_session_id;

}

const std::shared_ptr<reftools::mbsf::Ssm> DistributionSessionInfo::populateSsm(const std::string &ssm_source_address, const std::string &ssm_destination_address)
{
    if(ssm_source_address.empty() || ssm_destination_address.empty()) return nullptr;

    addrinfo hints{};
    hints.ai_flags = AI_NUMERICHOST;   // Only accept numeric IPs
    hints.ai_family = AF_UNSPEC;       // Accept both IPv4 and IPv6

    addrinfo *src_info = nullptr;
    addrinfo *dst_info = nullptr;

    std::shared_ptr<reftools::mbsf::IpAddr> src_ip_addr = nullptr;
    std::shared_ptr<reftools::mbsf::IpAddr> dst_ip_addr = nullptr;

    std::shared_ptr<reftools::mbsf::Ssm> ssm = nullptr;

    // Parse source
    if (getaddrinfo(ssm_source_address.c_str(), nullptr, &hints, &src_info) != 0) {
        return nullptr;
    }

    // Parse destination
    if (getaddrinfo(ssm_destination_address.c_str(), nullptr, &hints, &dst_info) != 0) {
        freeaddrinfo(src_info);
        return nullptr;
    }

    // Check if both families match
    if (src_info->ai_family == dst_info->ai_family) {
        src_ip_addr.reset(new IpAddr());
        dst_ip_addr.reset(new IpAddr());
        if (src_info->ai_family == AF_INET) {
            src_ip_addr->setIpv4Addr(ssm_source_address);
            dst_ip_addr->setIpv4Addr(ssm_destination_address);
        } else if (src_info->ai_family == AF_INET6) {
            src_ip_addr->setIpv6Addr(std::make_shared<Ipv6Addr>(ssm_source_address));
            dst_ip_addr->setIpv6Addr(std::make_shared<Ipv6Addr>(ssm_destination_address));
        }
    }

    if(src_ip_addr && dst_ip_addr) {
        ssm.reset(new Ssm());
        ssm->setSourceIpAddr(src_ip_addr);
        ssm->setDestIpAddr(dst_ip_addr);
    }

    freeaddrinfo(src_info);
    freeaddrinfo(dst_info);
    return ssm;

}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

