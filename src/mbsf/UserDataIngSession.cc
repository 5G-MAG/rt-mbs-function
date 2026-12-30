/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: MBS User Data Ingest Session class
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

// C library includes
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <set.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

// standard template library includes
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>
#include <random>
#include <stdexcept>
#include <set>
#include <cctype>
#include <string>
#include <cstdint>
#include <iostream>
#include <list>
#include <vector>

// App header includes
#include "common.hh"
#include "ActivePeriods.hh"
#include "IngestAddrUpdateRules.hh"
#include "ExpiryRules.hh"
#include "ActivePeriodsBase.hh"
#include "UserDataIngFeatures.hh"
#include "ActivePeriodsRepRule.hh"
#include "App.hh"
#include "Context.hh"
#include "CarouselObject.hh"
#include "DistributionSessionInfo.hh"
#include "hash.hh"
#include "MBSFNetworkFunction.hh"
#include "MBSMFMBSSession.hh"
#include "MultiplexSignature.hh"
#include "MbsSessionIdRules.hh"
#include "ObjRepairUriRules.hh"
#include "AnyUeIndRules.hh"
#include "PatchEnhRules.hh"
#include "UpdateResponseRules.hh"
#include "AreaGroupsRules.hh"
#include "MBSProblemCause.hh"
#include "ConditionalRequest.hh"
#include "NfServer.hh"
#include "MbstfStatusSubscriptionRules.hh"
#include "Nmb2Build.hh"
#include "ObjManifest.hh"
#include "Open5GSEvent.hh"
#include "Open5GSSBIMessage.hh"
#include "Open5GSSBINFInstance.hh"
#include "Open5GSSBIObject.hh"
#include "Open5GSSBIRequest.hh"
#include "Open5GSSBIResponse.hh"
#include "Open5GSSBIServer.hh"
#include "Open5GSSBIClient.hh"
#include "Open5GSSBIStream.hh"
#include "Open5GSTimer.hh"
#include "Open5GSYamlDocument.hh"
#include "Open5GSNetworkFunction.hh"
#include "ServiceScheduleDesc.hh"
#include <SockAddr.hh>
#include "TimerFunc.hh"
#include "utilities.hh"
#include "UserDataIngStatSubsc.hh"
#include "UserService.hh"
#include "ServTypeAttributeRules.hh"
#include "ExtTgtServAreasRule.hh"
#include "IngSessionBodyRules.hh"
#include "MbsmfActivityStatus.hh"
#include "ReplicaState.hh"
#include "SevereErrorHold.hh"
#include "SessionAnnouncementRules.hh"
#include "ServiceLanguage.hh"
#include "UserServiceAnnBundle.hh"
#include "UserServiceAnnChannel.hh"
#include "UniqueMBSSessionId.hh"
#include "UserDataIngSessionNotificationEvent.hh"
#include "openapi/model/AssociatedSessionId.h"
#include "openapi/model/DistributionMethod.h"
#include "openapi/model/DistSession.h"
#include "openapi/model/DistSessionState.h"
#include "openapi/model/ExternalMbsServiceArea.h"
#include "openapi/model/FECConfig.h"
#include "openapi/model/IpAddr.h"
#include "openapi/model/Ipv6Addr.h"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/MbsServiceInfo.h"
#include "openapi/model/MbsServiceType.h"
#include "openapi/model/MbsSessionId.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/MBSUserDataIngSessionPatch.h"
#include "openapi/model/MBSUserDataIngSessionPatchEnh.h"
#include "openapi/model/NrRedCapUeInfo.h"
#include "openapi/model/ObjDistributionData.h"
#include "openapi/model/ObjectDistrMethInfo.h"
#include "openapi/model/PacketDistrMethInfo.h"
#include "openapi/model/PlmnId.h"
#include "openapi/model/ProblemCause.hh"
#include "openapi/model/ServiceScheduleDescription.h"
#include "openapi/model/Ssm.h"
#include "openapi/model/TimeWindow.h"
#include "openapi/model/Tmgi.h"
#include "openapi/model/TunnelAddress.h"

#include "openapi/api/IndividualMBSUserDataIngestSessionDocumentApi-info.h"
#include "mb-smf-service-consumer.h"

// Header include for this class
#include "AnnouncementBundleUrl.hh"
#include "UserDataIngSession.hh"
#include "RequestLimitRules.hh"
#include "MbsSessionStatusRules.hh"
#include "TmgiAllocationRules.hh"
#include "RequestedStateRules.hh"
#include "MbssfService.hh"
#include "EntityState.hh"
#include "AssociatedProcedureRules.hh"
#include "InBandMetadataRules.hh"
#include "ObjRepairParameters.hh"
#include "ExpiryRules.hh"

using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ModelException;
using fiveg_mag_reftools::ProblemCause;
using reftools::mbsf::AssociatedSessionId;
using reftools::mbsf::DistributionMethod;
using reftools::mbsf::DistSession;
using reftools::mbsf::DistSessionState;
using reftools::mbsf::ExternalMbsServiceArea;
using reftools::mbsf::MBSUserDataIngSessionPatch;
using reftools::mbsf::MBSUserDataIngSessionPatchEnh;
using reftools::mbsf::IpAddr;
using reftools::mbsf::Ipv6Addr;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::MbsServiceInfo;
using reftools::mbsf::MbsServiceType;
using reftools::mbsf::MbsSessionId;
using reftools::mbsf::MbStfIngestAddr;
using reftools::mbsf::MBSUserDataIngSession;
using reftools::mbsf::ObjAcquisitionMethod;
using reftools::mbsf::ObjDistributionData;
using reftools::mbsf::ObjDistributionOperatingMode;
using reftools::mbsf::ObjectDistrMethInfo;
using reftools::mbsf::PacketDistrMethInfo;
using reftools::mbsf::PktDistributionOperatingMode;
using reftools::mbsf::PktIngestMethod;
using reftools::mbsf::PlmnId;
using reftools::mbsf::RepetitionRule;
using reftools::mbsf::Ssm;
using reftools::mbsf::TimeWindow;
using reftools::mbsf::Tmgi;
using reftools::mbsf::TunnelAddress;
using reftools::mbsf::ServiceScheduleDescription;

HTTPXPP_NAMESPACE_USING(SockAddr);

MBSF_NAMESPACE_START

static const NfServer::InterfaceMetadata g_nmbsf_userdataingsession_api_metadata(
    NMBSF_MBS_UD_INGEST_API_NAME,
    NMBSF_MBS_UD_INGEST_API_VERSION
);

using ActPeriodsType = MBSUserDataIngSession::ActPeriodsType;
using ActPeriodsRepRuleType = MBSUserDataIngSession::ActPeriodsRepRuleType;

static bool resolve_src_dest_addr(const std::string &src_ipv4_addr, const std::string &dest_ipv4_addr, struct addrinfo **ai_src, struct addrinfo **ai_dest);
static bool get_src_dest_of_same_addr_family(int family, struct addrinfo *src_addrinfo, struct addrinfo *dest_addrinfo,
                                             void **src_addr, void **dest_addr);
static void process_mbs_distribution_session_info(const std::shared_ptr<UserDataIngSession::ContextData> &context_data,
                                                  const std::shared_ptr<DistSession> &dist_session);
static std::string print_mbs_session_error(const std::shared_ptr<UserDataIngSession::ContextData> &context_data);
static void handle_failed_mbstf_nf_instance_discover(ogs_sbi_xact_t *xact);
static bool is_mbstf_create_request(const ogs_sbi_request_t *request);
static void answer_mbstf_request_failed(ogs_pool_id_t stream_id, const std::string &detail);
/* TS 29.500 V19.7.1 cl.5.2.7.2/table 5.2.7.1-1: 413 (Content Too Large), mandatory for PATCH and
 * POST; see UserService.cc's own copy of this helper for the full citation and the residual
 * shared-framework gap it does not close. */
static bool request_too_large(Open5GSSBIRequest &request, Open5GSSBIStream &stream, int path_segments,
                              Open5GSSBIMessage &message, const NfServer::AppMetadata &app_meta,
                              const std::optional<NfServer::InterfaceMetadata> &api);
/* TS 29.500 V18.10.0 cl.6.6.2 (feature negotiation); see this file's own copy of this helper,
 * further down, for the full citation and this API's own feature table. */
static std::optional<std::string> negotiate_supp_feat(const std::optional<std::string> &requested);
static bool validate_state_setting_options(const std::shared_ptr<UserDataIngSession> &user_data_ing_session,
                                           Open5GSSBIStream &stream, Open5GSSBIMessage &message,
                                           const NfServer::AppMetadata &app_meta,
                                           const std::optional<NfServer::InterfaceMetadata> &api);
static bool refuse_invalid_ing_session_body(const std::shared_ptr<UserDataIngSession> &user_data_ing_session,
                                            const MBSUserDataIngSession &body, Open5GSSBIStream &stream,
                                            Open5GSSBIMessage &message, const NfServer::AppMetadata &app_meta,
                                            const std::optional<NfServer::InterfaceMetadata> &api);
static void send_invalid_user_data_ing_session_err(const std::out_of_range &e, Open5GSSBIStream &stream,
                                                   size_t number_of_components, const Open5GSSBIMessage &message,
                                                   const NfServer::AppMetadata &app_meta,
                                                   const std::optional<NfServer::InterfaceMetadata> &api,
                                                   const std::string &user_data_ing_session_id);
static std::shared_ptr<MBSMFMBSSession> populate_mb_smf_mbs_session(
                                                        const std::shared_ptr<UserDataIngSession::ContextData> &context_data,
                                                        const std::shared_ptr<MBSMFMBSSession> &mb_smf_mbs_session);

static int64_t duration_timer(const std::chrono::system_clock::time_point &tp);
/* How long after the end of its schedule an Ingest Session is released, and how long it waits before it tries again when its Distribution Sessions are not settled. */
static constexpr int EXPIRY_RETRY_MS = 1000;
/* When the update of a subscription at the MBSTF fails, the MBSF tries again after this time, until the subscription lapses. */
static constexpr int RENEWAL_RETRY_MS = 5000;
static uint64_t get_next_tsi();
static void send_model_error(const ModelException &err, Open5GSSBIStream &stream, int path_segments, Open5GSSBIMessage &message,
                             const NfServer::AppMetadata &app_meta, const std::optional<NfServer::InterfaceMetadata> &api,
                             const std::string &no_cause_reason, const std::string &log_prefix);
static void log_missing_ing_session(const std::string &id);
static void validate_traffic_marking(const MBSUserDataIngSession &ing_session);
static std::list<std::string> take_nulled_dist_sess_infos(CJson &update);
static std::map<std::string, std::string> take_associated_session_id_strings(CJson &body);
static void strip_response_only_attributes(CJson &body);
static void drop_requested_state(CJson &body);
static void apply_merge_patch(CJson &target, const CJson &patch);
static std::string ing_session_allow_methods(const Open5GSSBIMessage &message);

static std::atomic<std::uint64_t> g_next_tsi = 2;

std::recursive_mutex UserDataIngSession::s_registry_mutex;
std::map<ogs_sbi_xact_t *, std::shared_ptr<UserDataIngSession::UserDataIngDistSessId>> UserDataIngSession::s_xactRegistry;
std::map<ogs_sbi_xact_t *, UserDataIngSession::AsideRequest> UserDataIngSession::s_asideXacts;
std::map<std::string, std::shared_ptr<UserDataIngSession::UserDataIngDistSessId>> UserDataIngSession::s_distSessionIdRegistry;

UserDataIngSession::UserDataIngSession(CJson &json, bool as_request)
    :std::enable_shared_from_this<UserDataIngSession>()
    ,m_MBSUserDataIngSession(new MBSUserDataIngSession(json, as_request))
    ,m_distSessInfosMutex(new decltype(m_distSessInfosMutex)::element_type)
    ,m_deleteRequestsMutex(new decltype(m_deleteRequestsMutex)::element_type)
    ,m_serviceScheduleDescMutex(new decltype(m_serviceScheduleDescMutex)::element_type)
    ,m_sbiObject(new Open5GSSBIObject)
    ,m_generated()
    ,m_lastUsed()
    ,m_hash()
    ,m_UserDataIngSessionId()
    ,m_activePeriods(nullptr)
    ,m_activePeriodsTimer(nullptr)
    ,m_startTimer(false)
    ,m_serviceScheduleDescriptionVersion(1)
    ,m_userServiceAnnBundle(nullptr)
    ,m_carouselObjectMutex(new decltype(m_carouselObjectMutex)::element_type)
    ,m_carouselObject()
    ,m_userServiceAnnBundleAvailable(false)
    ,m_includedInCarouselObjectManifest(false)
    ,m_distributionSessionInfos()
    ,m_deleteRequests()
{
    ogs_uuid_t uuid;

    char id[OGS_UUID_FORMATTED_LENGTH + 1];

    ogs_uuid_get(&uuid);
    ogs_uuid_format(id, &uuid);

    m_generated = std::chrono::system_clock::now();
    m_lastUsed = m_generated;

    validate_traffic_marking(*m_MBSUserDataIngSession);

    std::string json_str(json.serialise());
    m_hash = calculate_hash(std::vector<std::string::value_type>(json_str.begin(), json_str.end()));

    m_UserDataIngSessionId = std::string(id);
}



UserDataIngSession::UserDataIngSession(const std::string &user_data_ing_session_id, const std::string &mbs_user_service_id,
                            const std::map<std::string, std::shared_ptr<DistributionSessionInfo>> &distribution_session_infos)
    :std::enable_shared_from_this<UserDataIngSession>()
    ,m_MBSUserDataIngSession(new MBSUserDataIngSession())
    ,m_distSessInfosMutex(new decltype(m_distSessInfosMutex)::element_type)
    ,m_deleteRequestsMutex(new decltype(m_deleteRequestsMutex)::element_type)
    ,m_serviceScheduleDescMutex(new decltype(m_serviceScheduleDescMutex)::element_type)
    ,m_sbiObject(new Open5GSSBIObject)
    ,m_generated()
    ,m_lastUsed()
    ,m_hash()
    ,m_UserDataIngSessionId()
    ,m_activePeriods(nullptr)
    ,m_activePeriodsTimer(nullptr)
    ,m_startTimer(true)
    ,m_serviceScheduleDescriptionVersion(1)
    ,m_userServiceAnnBundle(nullptr)
    ,m_carouselObjectMutex(new decltype(m_carouselObjectMutex)::element_type)
    ,m_carouselObject()
    ,m_userServiceAnnBundleAvailable(false)
    ,m_includedInCarouselObjectManifest(false)
    ,m_distributionSessionInfos()
    ,m_deleteRequests()
{
    m_MBSUserDataIngSession->setMbsUserServId(user_data_ing_session_id);

    for(const auto &[key, distribution_session_info]: distribution_session_infos) {
        const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &mbs_distribution_session_info = distribution_session_info->getMBSDistributionSessionInfo();
        m_MBSUserDataIngSession->addMbsDisSessInfos(std::string(key), std::move(mbs_distribution_session_info));
    }

    m_UserDataIngSessionId = std::string(user_data_ing_session_id);
}


UserDataIngSession::~UserDataIngSession()
{
    MbssfService::self().release(m_UserDataIngSessionId);
    clearDistributionSessionInfos();
    {
        /* Transactions still in flight for this session will never be answered to it: drop their registry entries so
           a session created later with the same id is not held back by hasMbstfRequestInFlight(). */
        std::lock_guard<decltype(s_registry_mutex)> registry_lock(s_registry_mutex);
        for (auto it = s_xactRegistry.begin(); it != s_xactRegistry.end();) {
            if (it->second && it->second->first == m_UserDataIngSessionId) {
                s_asideXacts.erase(it->first);
                it = s_xactRegistry.erase(it);
            } else ++it;
        }
    }
    std::lock_guard<decltype(m_deleteRequestsMutex)::element_type> lock(*m_deleteRequestsMutex);
    if (ogs_unlikely(!m_deleteRequests.empty())) {
        ogs_error("User Data Ingest Session deleted before %zu pending responses sent", m_deleteRequests.size());
    }
}

CJson UserDataIngSession::json(bool as_request = false) const
{
    CJson body(m_MBSUserDataIngSession->toJSON(as_request));
    std::lock_guard<std::recursive_mutex> lock(*m_distSessInfosMutex);
    /* The object repair base URL is answered, not held: the stored session has none, and a request that carries one has it taken out.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.5. */
    if (!as_request && body.isObject()) {
        objrepairuri::announce(body, [this](const std::string &key) -> std::optional<std::string> {
            const std::shared_ptr<ContextData> context_data(getDistributionSessionInfoData(key));
            if (!context_data || !context_data->distributionSessionInfo) return std::nullopt;
            return context_data->distributionSessionInfo->objRepairUri(userDataIngSessionId(), key, context_data->mbstfDistSessionId);
        });
    }
    if (!m_assocIdStrings.empty() && body.isObject()) {
        CJson infos(body.getObjectItemCaseSensitive("mbsDisSessInfos"));
        if (infos.isObject()) {
            for (const auto &[key, value] : m_assocIdStrings) {
                CJson entry(infos.getObjectItemCaseSensitive(key));
                if (entry.isObject()) entry.set("associatedSessionId", CJson::newString(value));
            }
        }
    }
    return body;
}


const std::shared_ptr<UserDataIngSession> &UserDataIngSession::find(const std::string &id)
{
    const auto &result = App::self().context()->findUserDataIngSession(id);
    if (!result) {
        throw std::out_of_range("MBS User Data Ingest session not found");
    }
    return result;
}

const std::shared_ptr<UserDataIngSession> &UserDataIngSession::locate(const std::string &id)
{
    const std::shared_ptr<UserServiceAnnChannel> ann_channel = App::self().context()->userServiceAnnouncementChannel();
    if (ann_channel) {
        const std::shared_ptr<UserDataIngSession> &ann_channel_ing_session = ann_channel->annChannelUserDataIngSession();
        if (ann_channel_ing_session->userDataIngSessionId() == id) {
            return ann_channel_ing_session;
        }
    }
    return find(id);
}

const std::shared_ptr<ServiceScheduleDesc> &UserDataIngSession::findServiceScheduleDesc(const std::string &id) const
{
    std::lock_guard<decltype(m_serviceScheduleDescMutex)::element_type> lock(*m_serviceScheduleDescMutex);
    auto it =  m_serviceScheduleDescs.find(id);
    if (it !=  m_serviceScheduleDescs.end()) {
        return it->second;
    }
    static const std::shared_ptr<ServiceScheduleDesc> null_ssd;
    return null_ssd;
}


int UserDataIngSession::numberOfDistributionSessions()
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    int count = 0;
    std::map<std::string, std::shared_ptr<UserDataIngDistSessId>>::size_type size = s_distSessionIdRegistry.size();
    if (size <= static_cast<std::map<std::string, std::shared_ptr<UserDataIngDistSessId>>::size_type>(std::numeric_limits<int>::max())) {
        count = static_cast<int>(size);
    }
    return count;
}


/* Refuse a traffic marking this MBSF cannot pass on unchanged.
 *
 * TS 29.580 V18.8.0 clause 6.2.6.2.3: “This attribute shall be encoded as a two octets string in hexadecimal representation.”
 *
 * TS 29.580 V18.8.0 clause 6.2.6.2.3: “The first octet shall contain the DSCP value in the IPv4 Type-of-Service or the IPv6 Traffic-Class field, and the second octet shall contain the ToS/Traffic Class mask field, which shall be set to "0xFC".”
 *
 * Both sentences describe the trafficMarkingInfo attribute of MBSDistributionSessionInfo. The
 * generated model carries it as a free string, so a wrong length, a value that is not hexadecimal
 * or a mask other than the one the clause fixes would be passed to the MBSTF, where a wrong mask
 * changes which bits of the Traffic Class field are overwritten.
 */
static void validate_traffic_marking(const MBSUserDataIngSession &ing_session)
{
    const auto &infos = ing_session.getMbsDisSessInfos();
    for (const auto &entry : infos) {
        if (!entry.second) continue;
        const auto &marking = entry.second.value()->getTrafficMarkingInfo();
        if (!marking) continue;
        const std::string &value = marking.value();
        bool well_formed = (value.size() == 4);
        if (well_formed) {
            for (char ch : value) if (!std::isxdigit(static_cast<unsigned char>(ch))) well_formed = false;
        }
        const std::string param(std::string("mbsDisSessInfos.") + entry.first + ".trafficMarkingInfo");
        if (!well_formed) {
            throw ModelException("trafficMarkingInfo must be two octets in hexadecimal representation, i.e. four hexadecimal digits",
                                 "MBSUserDataIngSession", param,
                                 fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
        }
        const std::string mask(value.substr(2));
        if (!(mask == "FC" || mask == "fc" || mask == "Fc" || mask == "fC")) {
            throw ModelException("trafficMarkingInfo mask octet must be FC", "MBSUserDataIngSession", param,
                                 fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
        }
    }
}

bool UserDataIngSession::processEvent(Open5GSEvent &event)
{

    const NfServer::InterfaceMetadata &nmbsf_mbs_userdataingsession_api = g_nmbsf_userdataingsession_api_metadata;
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

            //std::shared_ptr<Open5GSSBIRequest> request_ctx(new Open5GSSBIRequest(message));
            std::shared_ptr<Open5GSSBIRequest> request_ctx = nullptr;
            request_ctx.reset(new Open5GSSBIRequest(event.sbiRequest()));

            std::string service_name(message.serviceName());
            std::string resource0(message.resourceComponent(0));
            ogs_debug("OGS_EVENT_SBI_SERVER: service=%s, component[0]=%s", service_name.c_str(), resource0.c_str());
            if (service_name == "nmbsf-mbs-ud-ingest") {
                api.emplace(nmbsf_mbs_userdataingsession_api);
            } else {
                return false;
            }

            if (api.value() == nmbsf_mbs_userdataingsession_api) {
                /******** nmbsf-mbs-ud-ingest ********/
                std::string api_version(message.apiVersion());
                if (api_version != OGS_SBI_API_V1) {
                    ogs_error("Unsupported API version [%s]", api_version.c_str());
                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 0, message, app_meta,
                                                           api, "Unsupported API version"));
                    return true;
                }

                if (resource0 == "sessions") {
                    std::string method(message.method());
                    const char *ptr_resource1 = message.resourceComponent(1);

                    /* A method no resource of this API serves is not a wrong method for this resource,
                       it is one the NF does not recognise at all, and has its own answer.

                       TS 29.500 V18.10.0 clause 5.2.7.2: “A request using an HTTP method which is not supported by any resource of a given 5GC SBI API shall be rejected with the HTTP status code "501 Not Implemented".”

                       The same clause's NOTE 1 says no cause attribute is needed, the status carrying
                       enough on its own. Checked before the dispatch below so a HEAD or a TRACE does
                       not fall through it to a 400, which would claim the request was malformed. */
                    if (method != OGS_SBI_HTTP_METHOD_POST && method != OGS_SBI_HTTP_METHOD_GET &&
                        method != OGS_SBI_HTTP_METHOD_PUT && method != OGS_SBI_HTTP_METHOD_PATCH &&
                        method != OGS_SBI_HTTP_METHOD_DELETE && method != OGS_SBI_HTTP_METHOD_OPTIONS) {
                        ogs_error("Method [%s] is not supported by any resource of this API", method.c_str());
                        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_IMPLEMENTED, 0, message,
                                                               app_meta, api, "Not Implemented",
                                                               "Method not supported by any resource of this API"));
                        return true;
                    }

                    if (method == OGS_SBI_HTTP_METHOD_POST) {
                        if (message.resourceComponent(1)) {
                            /* POST creates within the collection; naming an Individual MBS User Data
                               Ingest Session asks for it on a resource that does not serve it.
                               Without this the identifier is ignored and the request is answered as
                               a failed create, telling the consumer its body was wrong rather than
                               its method. TS 29.500 V18.10.0 clause 5.2.7.2 is quoted in full on
                               the DELETE branch below. */
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 2,
                                                                    message, app_meta, api, "Method Not Allowed",
                                                                    "POST is not served on an Individual MBS User Data Ingest Session",
                                                                    std::nullopt, std::nullopt, std::nullopt,
                                                                    ing_session_allow_methods(message)));
                            return true;
                        }
                        ogs_debug("POST response: status = %i", message.resStatus());
                        std::shared_ptr<UserDataIngSession> user_data_ing_session = nullptr;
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
                        CJson user_data_ing_sess(CJson::Null);
                        try {
                            user_data_ing_sess = CJson::parse(request.content());
                        } catch (std::exception &ex) {
                            static const char *err = "Unable to parse MBSF User Data Ingest Session as JSON.";
                            ogs_error("%s", err);
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                    app_meta, api, "Bad MBSF User Data Ingest Session", err));
                            return true;
                        }

                        {
                            std::string txt(user_data_ing_sess.serialise());
                            ogs_debug("Request Parsed JSON: %s", txt.c_str());
                        }

                        try {
                            strip_response_only_attributes(user_data_ing_sess);
                            drop_requested_state(user_data_ing_sess);
                            std::map<std::string, std::string> assoc_id_strings(take_associated_session_id_strings(user_data_ing_sess));
                            user_data_ing_session.reset(new UserDataIngSession(user_data_ing_sess, true));
                            user_data_ing_session->associatedSessionIdStrings(std::move(assoc_id_strings));
                        } catch (ModelException &ex) {
                            send_model_error(ex, stream, 3, message, app_meta, api, "Problem with UserDataIngSession", "Creating UserDataIngSession");
                            return true;
                        }

                        // The client's requested suppFeat is stored here so that it reaches whichever path later
                        // serialises the response: this resource completes its Create asynchronously (see
                        // processDistributionSessionInfo() below), so the negotiated value cannot be echoed from here.
                        // Feature negotiation is required by TS 29.500 cl.6.6.2.
                        {
                            const auto &mbs_user_data_ing_session = user_data_ing_session->getMBSUserIngSession();
                            mbs_user_data_ing_session->setSuppFeat(
                                    negotiate_supp_feat(mbs_user_data_ing_session->getSuppFeat()));
                        }

                        if (!validate_state_setting_options(user_data_ing_session, stream, message, app_meta, api)) return true;

                        try {
                            App::self().context()->addUserDataIngSession(user_data_ing_session);
                            //UserDataIngSession::requiresUserServiceAnnouncement(user_data_ing_session);
                            user_data_ing_session->processDistributionSessionInfo(stream_id, request_ctx);
                        } catch (std::out_of_range &ex) {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 3, message,
                                                    app_meta, api, "MBS User Service does not exist", ex.what(), std::nullopt,
                                                    std::nullopt));
                        } catch (ModelException &ex) {
                            /* Each MBS Distribution Session is built here rather than in the
                               UserDataIngSession constructor above, so the attribute rules its own
                               constructor enforces are raised at this point and not at the one the
                               catch above covers. Without this the exception reached no handler and
                               ended the process. */
                            App::self().context()->deleteUserDataIngSession(user_data_ing_session->userDataIngSessionId());
                            send_model_error(ex, stream, 3, message, app_meta, api,
                                             "Problem with MBS Distribution Session",
                                             "Creating MBS Distribution Session");
                        }

                        return true;
                    } else if (method == OGS_SBI_HTTP_METHOD_GET) {
                        /* TS 29.500 V18.10.0 table 5.2.7.1-1 marks 406 mandatory for GET. This response is always
                           application/json, so a client whose Accept header cannot take that is answered 406 rather than
                           sent a body it did not ask for. */
                        std::optional<std::string> accept_hdr;
                        if (message.accept()) accept_hdr = message.accept();
                        if (!NfServer::acceptsMediaType(accept_hdr, "application/json")) {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_ACCEPTABLE, 1, message,
                                                                    app_meta, api, "Not Acceptable",
                                                                    "This resource is only available as application/json"));
                            return true;
                        }
                        if (!ptr_resource1) {
                            /* TS 29.580 V18.8.0 clause 6.2.3.2.3.1: “The GET method allows an NF service consumer (e.g. AF, NEF) to retrieve all the active MBS User Data Ingest Sessions managed by the MBSF.”

                               Table 6.2.3.2.3.1-3 gives the 200 response body as
                               array(MBSUserDataIngSession) with cardinality 0..N, so an empty array
                               answers an empty collection rather than a 404. The clause defines no
                               headers table for the 200, so no entity-tag is sent: the collection has
                               no single version for one to describe. */
                            CJson ing_sessions(CJson::newArray());
                            for (const auto &ing_sess : App::self().context()->allUserDataIngSessions()) {
                                ing_sessions.append(ing_sess->json(false));
                            }
                            /* The answer to a retrieval carries no mbsDistSessState, which is for the response to a creation or an update.
                               Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
                            std::string body(requestedstate::forRetrieval(ing_sessions).serialise());
                            ogs_debug("MBS User Data Ingest Sessions collection: %s", body.c_str());
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt,
                                                    "application/json", std::nullopt, std::nullopt,
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateResponse(response, body, OGS_SBI_HTTP_STATUS_OK);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                            return true;
                        }
                        std::string user_data_ing_session_id(ptr_resource1);
                        try {
                            int response_code = 200;

                            std::shared_ptr<UserDataIngSession> user_data_ing_sess = find(user_data_ing_session_id);

                            /* This resource emits an entity-tag, so it has to honour the conditional
                               request headers that tag invites. RFC 9110 section 13.1.2 requires a
                               matching If-None-Match on a safe method to be answered 304, and section
                               13.1.1 requires a failing If-Match not to perform the method. */
                            switch (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                          request.headerValue("If-None-Match", std::string()),
                                                          user_data_ing_sess->hash(), true)) {
                            case Precondition::NotModified: {
                                std::shared_ptr<Open5GSSBIResponse> nm(NfServer::newResponse(std::nullopt,
                                                        std::nullopt, user_data_ing_sess->generated(),
                                                        user_data_ing_sess->hash().c_str(),
                                                        App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                        std::nullopt, api, app_meta));
                                ogs_assert(nm);
                                NfServer::populateResponse(nm, "", 304); // open5gs defines no constant for 304
                                ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *nm));
                                return true;
                            }
                            case Precondition::PreconditionFailed:
                                ogs_assert(true == NfServer::sendError(stream,
                                                        OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED, 1, message,
                                                        app_meta, api, "Precondition Failed",
                                                        "The If-Match entity-tag does not match this resource"));
                                return true;
                            case Precondition::Proceed:
                                break;
                            }

                            /* The answer to a retrieval carries no mbsDistSessState, which is for the response to a creation or an update.
                               Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
                            CJson user_data_ing_session_json(requestedstate::forRetrieval(user_data_ing_sess->json(false)));
                            std::string body(user_data_ing_session_json.serialise());
                            ogs_debug("Parsed JSON: %s", body.c_str());
                            std::ostringstream location;
                            location << request.uri() << "/" << user_data_ing_sess->userDataIngSessionId();
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::string(request.uri()),
                                                    body.empty()?nullptr:"application/json",
                                                    user_data_ing_sess->generated(),
                                                    user_data_ing_sess->hash().c_str(),
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt/*nullptr*/, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateResponse(response, body, response_code);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        } catch (const std::out_of_range &e) {

                            send_invalid_user_data_ing_session_err(e, stream, 2, message, app_meta, api, user_data_ing_session_id);
                        }
                        return true;
                    } else if (method == OGS_SBI_HTTP_METHOD_PUT) {

                        if (!ptr_resource1) {
                            /* The collection does not serve this method; the individual resource
                               does. Answered as the method it is rather than as a bad request. */
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1,
                                                                    message, app_meta, api, "Method Not Allowed",
                                                                    "This method is not served on the MBS User Data Ingest Sessions collection",
                                                                    std::nullopt, std::nullopt, std::nullopt,
                                                                    ing_session_allow_methods(message)));
                            return true;
                        }
                        std::string user_data_ing_session_id(ptr_resource1);

                        std::shared_ptr<UserDataIngSession> user_data_ing_sess;
                        /* The target resource is resolved before anything looks at the body. Where it
                           does not exist the answer is 404 whatever the body contains, and PUT on this
                           resource cannot create one, so nothing a body could say would change it.
                           TS 29.500 V18.10.0 clause 5.2.7.2: “If the specified target resource does
                           not exist, the NF shall reject the HTTP method with the HTTP status code
                           "404 Not Found".” */
                        try {
                            user_data_ing_sess = find(user_data_ing_session_id);
                        } catch (const std::out_of_range &e) {
                            send_invalid_user_data_ing_session_err(e, stream, 3, message, app_meta, api,
                                                                   user_data_ing_session_id);
                            return true;
                        }

                        /* This resource emits an entity-tag (the GET branch above already honours the
                           conditional headers it invites); a failing If-Match must stop the replace
                           before it happens, so it is checked here, once the target is resolved and
                           before any body is read. RFC 9110 section 13.1.1. */
                        if (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                  request.headerValue("If-None-Match", std::string()),
                                                  user_data_ing_sess->hash(), false)
                                != Precondition::Proceed) {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED,
                                                                   3, message, app_meta, api, "Precondition Failed",
                                                                   "The entity-tag condition on this request does not hold"));
                            return true;
                        }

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

                        CJson user_data_ing_sess_update(CJson::Null);
                        try {
                           user_data_ing_sess_update = CJson::parse(request.content());
                        } catch (std::exception &ex) {
                            static const char *err = "Unable to parse MBSF User Data Ingest Session update as JSON.";
                            ogs_error("%s", err);
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                    app_meta, api, "Bad MBSF User Data Ingest Session JSON update", err));
                            return true;
                        }

                        {
                            std::string txt(user_data_ing_sess_update.serialise());
                            ogs_debug("Patch Request Parsed JSON: %s", txt.c_str());
                        }

                        /* Taken out before either model is built from this request: the generated
                           map item validator refuses a NULL entry, and both the validation model
                           below and processUserDataIngSessionUpdate()'s own model parse this same
                           object. See take_nulled_dist_sess_infos() for what the entry means and
                           why removing it performs the deletion rather than losing it. The keys are
                           kept, not just logged: they are the only way processUserDataIngSessionUpdate()
                           can tell "delete this" apart from "this key is simply not mentioned," which
                           TS 29.580 V18.8.0 clause 5.3.2.4.2 treats as two different things. */
                        std::list<std::string> nulled_dist_sess_keys(take_nulled_dist_sess_infos(user_data_ing_sess_update));
                        strip_response_only_attributes(user_data_ing_sess_update);
                        drop_requested_state(user_data_ing_sess_update);
                        user_data_ing_sess->reportIgnoredAssociatedSessionIdStrings(take_associated_session_id_strings(user_data_ing_sess_update));
                        for (const auto &nulled_key : nulled_dist_sess_keys) {
                            ogs_debug("Distribution Session [%s] is set to NULL in this update, so it is to be deleted",
                                      nulled_key.c_str());
                        }

                        // Reject actPeriods/actPeriodsRepRule given together, mirroring the
                        // mutual-exclusion check validate_state_setting_options() already
                        // enforces on POST (TS 29.580 clause 6: the two are mutually exclusive).
                        // PATCH makes the same check on its own path below.
                        try {
                            MBSUserDataIngSession update_model(user_data_ing_sess_update, true);
                            validate_traffic_marking(update_model);
                            /* extTgtServAreas is not accepted at Nmb10/Nmb5, as on the create: see ExtTgtServAreasRule.hh. */
                            const std::map<std::string, std::string> ext_area_params(extservarea::invalidParams(update_model));
                            if (!ext_area_params.empty()) {
                                ogs_assert(true == NfServer::sendError(stream, ProblemCause::OPTIONAL_IE_INCORRECT, 3, message,
                                                                        app_meta, api, std::nullopt, std::nullopt, std::nullopt, ext_area_params));
                                return true;
                            }
                            /* The body is checked as a create's is: the active periods and the attributes the servType of the parent MBS User Service
                               and the operating mode permit, see IngSessionBodyRules.hh. */
                            if (refuse_invalid_ing_session_body(user_data_ing_sess, update_model, stream, message, app_meta, api)) return true;
                            if (update_model.getActPeriods() && update_model.getActPeriodsRepRule()) {
                                std::map<std::string,std::string> invalid_params;
                                invalid_params["actPeriods"] = "actPeriods cannot be present if actPeriodsRepRule is present";
                                invalid_params["actPeriodsRepRule"] = "actPeriodsRepRule cannot be present if actPeriods is present";
                                ogs_assert(true == NfServer::sendError(stream, ProblemCause::OPTIONAL_IE_INCORRECT, 3, message,
                                                                        app_meta, api, std::nullopt, std::nullopt, std::nullopt, invalid_params));
                                return true;
                            }
                        } catch (ModelException &ex) {
                            send_model_error(ex, stream, 3, message, app_meta, api, "Problem with UserDataIngSession update", "Validating UserDataIngSession update");
                            return true;
                        }

                        try {
                            user_data_ing_sess->processUserDataIngSessionUpdate(stream_id, request_ctx, user_data_ing_sess_update, nulled_dist_sess_keys);
                            user_data_ing_sess->configureUserServiceAnnouncementBundler();
                            /* An update that adds Distribution Sessions is answered once the MB-SMF and
                               MBSTF have, as a create is, so an addition they refuse is reported rather
                               than answered 200 and dropped. Review on 5G-MAG/rt-mbs-function#49. */
                            if (user_data_ing_sess->awaitsDownstreamOutcome(request_ctx)) {
                                user_data_ing_sess->m_pendingUpdate.reset(); // answered from its additions
                                return true;
                            }
                            /* Likewise an update that only changes existing Distribution Sessions, so a change
                               the MB-SMF or MBSTF refuses is reported rather than answered 200 and kept. Review
                               on 5G-MAG/rt-mbs-function#49. */
                            if (user_data_ing_sess->awaitsUpdateOutcome(request_ctx)) return true;
                            int response_code = 200;
                            CJson user_data_ing_session_json(user_data_ing_sess->json(false));
                            std::string body(user_data_ing_session_json.serialise());
                            ogs_debug("Generated JSON: %s", body.c_str());
                            /* The update succeeded, and is answered with the representation or with no content, as configured or asked for. */
                            const updateresponse::Answer answer(updateresponse::answer(App::self().context()->updateResponseStyle, request.headerValue("Prefer", std::string()),
                                                                                       response_code, false));
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::string(request.uri()),
                                                    (body.empty() || !answer.withContent) ? std::optional<std::string>() : std::optional<std::string>("application/json"),
                                                    user_data_ing_sess->generated(),
                                                    user_data_ing_sess->hash().c_str(),
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt/*nullptr*/, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateUpdateResponse(response, body, answer);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        } catch (const std::out_of_range &e) {
                            send_invalid_user_data_ing_session_err(e, stream, 3, message, app_meta, api, user_data_ing_session_id);
                        } catch (ModelException &ex) {
                            // processUserDataIngSessionUpdate(), through updateMBSDistributionSessionInfo(), throws a
                            // ModelException for an invalid update: PATCHing objDistrInfo or pckDistrInfo while the
                            // Distribution Session is not INACTIVE is correctly rejected that way. Uncaught, the exception
                            // leaves the SBI request handler and ends the process through std::terminate(), losing every
                            // other active session over one bad client request. It is converted to an error response here,
                            // the same way the actPeriods and actPeriodsRepRule validation above is.
                            send_model_error(ex, stream, 3, message, app_meta, api, "Problem with UserDataIngSession update", "Applying UserDataIngSession update");
                        }

                        return true;

                    } else if (method == OGS_SBI_HTTP_METHOD_PATCH) {

                        if (!ptr_resource1) {
                            /* The collection does not serve this method; the individual resource
                               does. Answered as the method it is rather than as a bad request. */
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1,
                                                                    message, app_meta, api, "Method Not Allowed",
                                                                    "This method is not served on the MBS User Data Ingest Sessions collection",
                                                                    std::nullopt, std::nullopt, std::nullopt,
                                                                    ing_session_allow_methods(message)));
                            return true;
                        }
                        std::string user_data_ing_session_id(ptr_resource1);

                        /* Resolved before the body is looked at, for the reason given on PUT. */
                        std::shared_ptr<UserDataIngSession> user_data_ing_sess;
                        try {
                            user_data_ing_sess = find(user_data_ing_session_id);
                        } catch (const std::out_of_range &e) {
                            send_invalid_user_data_ing_session_err(e, stream, 3, message, app_meta, api,
                                                                   user_data_ing_session_id);
                            return true;
                        }

                        /* Same obligation as PUT above, checked at the same point relative to the
                           body: RFC 9110 section 13.1.1 applies to PATCH as much as to PUT. */
                        if (evaluatePreconditions(request.headerValue("If-Match", std::string()),
                                                  request.headerValue("If-None-Match", std::string()),
                                                  user_data_ing_sess->hash(), false)
                                != Precondition::Proceed) {
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_PRECONDITION_FAILED,
                                                                   3, message, app_meta, api, "Precondition Failed",
                                                                   "The entity-tag condition on this request does not hold"));
                            return true;
                        }

                        if (NfServer::refuseUnsupportedContentCoding(request, stream, 3, message, app_meta, api, requestlimit::maximum(App::self().context()->maxRequestBodySize))) return true;
                        /* TS 29.580 V18.8.0 clause 6.2.2.2.2: “JSON object used in the HTTP PATCH
                           request shall be encoded according to "JSON Merge Patch" and shall be
                           signalled by the content type "application/merge-patch+json", as defined
                           in IETF RFC 7396 [22].” The refusal carries Accept-Patch, which
                           TS 29.500 V18.10.0 clause 5.2.7.2 requires on it. */
                        if (NfServer::refuseUnsupportedPatchDocument(request, stream, 3, message, app_meta, api)) return true;
                        if (request_too_large(request, stream, 3, message, app_meta, api)) return true;

                        CJson patch_json(CJson::Null);
                        try {
                            patch_json = CJson::parse(request.content());
                            drop_requested_state(patch_json);
                        } catch (std::exception &ex) {
                            static const char *err = "Unable to parse MBSF User Data Ingest Session patch as JSON.";
                            ogs_error("%s", err);
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                    app_meta, api, "Bad MBSF User Data Ingest Session patch", err));
                            return true;
                        }

                        /* Attributes this resource has but a patch may not carry. Table 6.2.6.2.4-1
                           defines MBSUserDataIngSessionPatch with actPeriods, actPeriodsRepRule and
                           mbsDisSessInfos and nothing else, so naming any of these is asking for a
                           change that cannot be made. The update path ignores them, which without
                           this would answer 200 and tell a consumer a change it is not allowed to
                           make had succeeded. UserService::modify() refuses servType for the same
                           reason. An attribute this NF does not know at all is left alone rather
                           than refused, which is the forward compatibility TS 29.500 V18.10.0
                           clause 5.2.7.2 asks of a receiver. */
                        static const char * const unpatchable[] = {
                            "mbsUserServId", "suppFeat", "mbsUserServAnmt", "mbsUserServiceAnmt",
                            "mbsUserServiceAnmtUrl", "redMbsServAreaInfo", "failedDistSessions"
                        };
                        if (patch_json.isObject()) {
                            bool refused = false;
                            for (std::size_t i = 0; i < patch_json.arraySize() && !refused; i++) {
                                CJson member(patch_json.index(i));
                                if (!member.key()) continue;
                                const std::string member_key(member.key());
                                for (const char *name : unpatchable) {
                                    if (member_key != name) continue;
                                    std::ostringstream reason;
                                    reason << member_key << " is not an attribute this resource accepts in a patch";
                                    std::map<std::string, std::string> invalid_params(
                                                    NfServer::makeInvalidParams(member_key, reason.str()));
                                    ogs_assert(true == NfServer::sendError(stream, ProblemCause::MANDATORY_IE_INCORRECT,
                                                            3, message, app_meta, api, "Attribute cannot be patched",
                                                            reason.str(), std::nullopt, invalid_params));
                                    refused = true;
                                    break;
                                }
                            }
                            if (refused) return true;
                        }

                        /* The patch is checked against the type table 6.2.3.3.3.3-2 names for this
                           request body before it is applied to anything, so an attribute that type
                           does not carry is refused here rather than reaching the session. */
                        try {
                            /* the string form of an associatedSessionId is not in the generated model; the update reads
                               it from the merged body below, where it is taken out as in any update */
                            CJson patch_to_check(patch_json);
                            /* TS 29.580 V18.8.0 table 6.2.8-1, MBSPatchEnh: "enhancements to the PATCH method on the
                               "Individual MBS User Data Ingest Session" resource to support individual map elements
                               removal." Where it was negotiated, a null Distribution Session entry asks for its deletion
                               and is applied below; the generated map item validator would read it as an entry with its
                               mandatory attributes missing. A patch that only deletes leaves an empty map, which the type
                               does not allow, so the check is made without it. Where it was not negotiated the null stays
                               and the type check refuses it. */
                            if (user_data_ing_sess->mbsPatchEnhNegotiated() &&
                                !take_nulled_dist_sess_infos(patch_to_check).empty() &&
                                patch_to_check.getObjectItemCaseSensitive("mbsDisSessInfos").arraySize() == 0) {
                                CJson others(CJson::newObject());
                                for (std::size_t i = 0; i < patch_to_check.arraySize(); i++) {
                                    CJson member(patch_to_check.index(i));
                                    if (!member.key() || std::string(member.key()) == "mbsDisSessInfos") continue;
                                    others.set(std::string(member.key()), member);
                                }
                                patch_to_check = std::move(others);
                            }
                            take_associated_session_id_strings(patch_to_check);
                            if (user_data_ing_sess->mbsPatchEnhNegotiated()) {
                                /* The body is a MBSUserDataIngSessionPatchEnh, whose entry for a Distribution Session that the Ingest Session holds names the attributes
                                   to change and not the mandatory ones of the whole type; the merge is checked as the whole Ingest Session below.
                                   Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.4.2. */
                                const CJson stored_json(user_data_ing_sess->json(false));
                                const CJson completed(patchenh::completeEntries(patch_to_check, stored_json));
                                MBSUserDataIngSessionPatchEnh patch_model(completed, true);
                            } else {
                                MBSUserDataIngSessionPatch patch_model(patch_to_check, true);
                            }
                        } catch (ModelException &ex) {
                            send_model_error(ex, stream, 3, message, app_meta, api,
                                             "Problem with UserDataIngSession patch", "Validating UserDataIngSession patch");
                            return true;
                        }

                        /* Applied to the stored representation, not to an empty one. The request
                           form of this model carries no mbsDisSessInfos, so building the update
                           from it read as "this session now has no Distribution Sessions" and tore
                           down every one of them; a patch of actPeriods alone ended the broadcast.
                           Merging into json(false), which does carry them, is what makes a patch
                           able to change one attribute without restating the session. */
                        CJson patched(user_data_ing_sess->json(false));
                        /* What the representation leaves out because only a request carries it is put back before the patch is merged into it, so that a patch that
                           does not name it leaves it as it was. */
                        ingestaddr::restoreRequestMembers(patched, *user_data_ing_sess->getMBSUserIngSession());
                        apply_merge_patch(patched, patch_json);

                        /* Same reason as the PUT path above: the generated map item validator
                           refuses a NULL mbsDisSessInfos entry, and apply_merge_patch() deliberately
                           leaves a patched-to-null member as JSON null (see its own comment) rather
                           than removing it, so a legitimate deletion request would otherwise be
                           rejected as an invalid patch instead of being carried out. */
                        std::list<std::string> nulled_dist_sess_keys(take_nulled_dist_sess_infos(patched));
                        for (const auto &nulled_key : nulled_dist_sess_keys) {
                            ogs_debug("Distribution Session [%s] is set to NULL in this patch, so it is to be deleted",
                                      nulled_key.c_str());
                        }
                        strip_response_only_attributes(patched);
                        user_data_ing_sess->reportIgnoredAssociatedSessionIdStrings(take_associated_session_id_strings(patched));

                        try {
                            MBSUserDataIngSession patched_model(patched, true);
                            validate_traffic_marking(patched_model);
                            /* extTgtServAreas is not accepted at Nmb10/Nmb5, as on the create: see ExtTgtServAreasRule.hh. The stored
                               session never holds it, so the patch is the only way it can be here. */
                            const std::map<std::string, std::string> ext_area_params(extservarea::invalidParams(patched_model));
                            if (!ext_area_params.empty()) {
                                ogs_assert(true == NfServer::sendError(stream, ProblemCause::OPTIONAL_IE_INCORRECT, 3, message,
                                                                        app_meta, api, std::nullopt, std::nullopt, std::nullopt, ext_area_params));
                                return true;
                            }
                            /* The merged session is checked as a create's body is, see IngSessionBodyRules.hh; the stored Distribution Sessions passed
                               it when they were created, so what it can refuse is what the patch brings. */
                            if (refuse_invalid_ing_session_body(user_data_ing_sess, patched_model, stream, message, app_meta, api)) return true;
                            if (patched_model.getActPeriods() && patched_model.getActPeriodsRepRule()) {
                                std::map<std::string,std::string> invalid_params;
                                invalid_params["actPeriods"] = "actPeriods cannot be present if actPeriodsRepRule is present";
                                invalid_params["actPeriodsRepRule"] = "actPeriodsRepRule cannot be present if actPeriods is present";
                                ogs_assert(true == NfServer::sendError(stream, ProblemCause::OPTIONAL_IE_INCORRECT, 3, message,
                                                                        app_meta, api, std::nullopt, std::nullopt, std::nullopt, invalid_params));
                                return true;
                            }
                        } catch (ModelException &ex) {
                            send_model_error(ex, stream, 3, message, app_meta, api, "Problem with UserDataIngSession patch", "Validating patched UserDataIngSession");
                            return true;
                        }

                        try {
                            user_data_ing_sess->processUserDataIngSessionUpdate(stream_id, request_ctx, patched, nulled_dist_sess_keys);
                            user_data_ing_sess->configureUserServiceAnnouncementBundler();
                            /* An update that adds Distribution Sessions is answered once the MB-SMF and
                               MBSTF have, as a create is, so an addition they refuse is reported rather
                               than answered 200 and dropped. Review on 5G-MAG/rt-mbs-function#49. */
                            if (user_data_ing_sess->awaitsDownstreamOutcome(request_ctx)) {
                                user_data_ing_sess->m_pendingUpdate.reset(); // answered from its additions
                                return true;
                            }
                            /* Likewise an update that only changes existing Distribution Sessions, so a change
                               the MB-SMF or MBSTF refuses is reported rather than answered 200 and kept. Review
                               on 5G-MAG/rt-mbs-function#49. */
                            if (user_data_ing_sess->awaitsUpdateOutcome(request_ctx)) return true;
                            CJson user_data_ing_session_json(user_data_ing_sess->json(false));
                            std::string body(user_data_ing_session_json.serialise());
                            const updateresponse::Answer answer(updateresponse::answer(App::self().context()->updateResponseStyle, request.headerValue("Prefer", std::string()),
                                                                                       OGS_SBI_HTTP_STATUS_OK, false));
                            std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::string(request.uri()),
                                                    (body.empty() || !answer.withContent) ? std::optional<std::string>() : std::optional<std::string>("application/json"),
                                                    user_data_ing_sess->generated(),
                                                    user_data_ing_sess->hash().c_str(),
                                                    App::self().context()->cacheControl.MBSUserServiceMaxAge,
                                                    std::nullopt, api, app_meta));
                            ogs_assert(response);
                            NfServer::populateUpdateResponse(response, body, answer);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                        } catch (const std::out_of_range &e) {
                            send_invalid_user_data_ing_session_err(e, stream, 3, message, app_meta, api, user_data_ing_session_id);
                        } catch (ModelException &ex) {
                            send_model_error(ex, stream, 3, message, app_meta, api, "Problem with UserDataIngSession patch", "Applying UserDataIngSession patch");
                        }

                        return true;

                    } else if (method == OGS_SBI_HTTP_METHOD_DELETE) {
                        if (message.resourceComponent(1) && !message.resourceComponent(2)) {
                            std::string user_data_ing_session_id(message.resourceComponent(1));
                            try {
                                std::shared_ptr<UserDataIngSession> user_data_ing_sess = find(user_data_ing_session_id);
                                /* Nothing registered to tear down means nothing will ever report a
                                   completion, and the consumer's stream would be held open for the
                                   life of the process. That is the state a session is left in once
                                   an update has rebuilt its Distribution Session, the old registry
                                   entry having gone with the teardown. Answer now instead. */
                                /* An ACTIVE Distribution Session is deactivated before it is released; the removal is requested so that its release is the
                                   teardown of this Ingest Session.
                                   Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
                                const bool deactivation_first = user_data_ing_sess->needsDeactivationBeforeRemoval();
                                if (deactivation_first) user_data_ing_sess->requestRemoval();
                                if ((deactivation_first ? user_data_ing_sess->sendMbstfDelRequestsAfterDeactivation() : user_data_ing_sess->sendMbstfDelRequests()) == 0) {
                                    App::self().context()->deleteUserDataIngSession(user_data_ing_session_id);
                                    std::shared_ptr<Open5GSSBIResponse> nothing_to_delete(
                                            NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt,
                                                                  std::nullopt, 0, std::nullopt, api, app_meta));
                                    ogs_assert(nothing_to_delete);
                                    NfServer::populateResponse(nothing_to_delete, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
                                    ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *nothing_to_delete));
                                    return true;
                                }
                                //user_data_ing_sess->clearDistributionSessionInfos();
                                //std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt, api, app_meta));
                                //NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
                                //ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                                user_data_ing_sess->pendingDeleteResponse(stream_id);
                            } catch (const std::out_of_range &e) {
                                std::ostringstream err;
                                err << "MBS User Data Ingest Session [" << user_data_ing_session_id << "] does not exist.";
                                ogs_error("%s", err.str().c_str());

                                static const std::string param("{sessionId}");
                                std::ostringstream reason;
                                reason << "Invalid MBS Session identifier [" << user_data_ing_session_id << "]";
                                std::map<std::string, std::string> invalid_params(
                                                                        NfServer::makeInvalidParams(param, reason.str()));

                                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 2, message,
                                                        app_meta, api, "MBS Session not found", err.str(),
                                                        std::nullopt, invalid_params));
                            }
                            return true;
                        }
                        if (!message.resourceComponent(1)) {
                            /* No session identifier names the collection, which serves POST. The
                               resource exists, so the refusal is 405 with the methods it serves.

                               TS 29.500 V18.10.0 clause 5.2.7.2: “If the NF supports the HTTP method
                               for several resources in the API, but not for the target resource of a
                               given HTTP request, the NF shall reject the request with the HTTP status
                               code "405 Method Not Allowed" and shall include in the response an Allow
                               header field containing the supported method(s) for that resource.” */
                            ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_METHOD_NOT_ALLOWED, 1,
                                                                    message, app_meta, api, "Method Not Allowed",
                                                                    "DELETE is not served on the MBS User Data Ingest Sessions collection",
                                                                    std::nullopt, std::nullopt, std::nullopt,
                                                                    ing_session_allow_methods(message)));
                            return true;
                        }
                        /* Components beyond the session identifier name no resource in this API.

                           TS 29.500 V18.10.0 clause 5.2.7.2: “If the specified target resource does not
                           exist, the NF shall reject the HTTP method with the HTTP status code "404 Not
                           Found".” */
                        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, 2, message,
                                                                app_meta, api, "Not Found",
                                                                "No such resource under an MBS User Data Ingest Session"));
                        return true;
                    }  else if (method == OGS_SBI_HTTP_METHOD_OPTIONS) {
                             std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt,
                                                        std::nullopt, std::nullopt, 0,
                                                        ing_session_allow_methods(message), api, app_meta));
                            NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
                            ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
                            return true;

                    } else {
                        std::ostringstream err;

                        err << "Invalid method [" << message.method() << "] for " << message.serviceName() << "/"
                                << message.apiVersion() << "/" << message.resourceComponent(0);
                        ogs_error("%s", err.str().c_str());
                        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message,
                                                                app_meta, api, "Bad request", err.str()));
                        return true;
                    }
                } else {
                    std::ostringstream err;
                    err << "Unknown object type \"" << message.resourceComponent(0) << "\" in MBSF User Data Ingest Session";
                    ogs_error("%s", err.str().c_str());
                    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 1, message, app_meta,
                                                            api, "Bad request", err.str()));
                    return true;
                }
            } else {
                static const char *err = "Missing service name from URL path";
                ogs_error("%s", err);
                ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 0, message, app_meta, std::nullopt,
                                                "Missing service name", err));
            }
            return true;
        }

        case MBSF_LOCAL_SEND_MBSTF_REQ_BUILD:
        {
            UserDataIngDistSessId *ids = reinterpret_cast<UserDataIngDistSessId*>(event.sbiData());
            std::shared_ptr<UserDataIngDistSessId> ids_ptr(ids);

            /* The creation is repeated by the callers while no answer has come (the announcement channel's
               worker after 5 s, an update of the Ingest Session). A repeat sent while the first request is
               still waiting is a second creation, and the MBSTF, which answers a slow request in the end,
               then holds two Distribution Sessions for the one the MBSF asked for. Events are handled one at
               a time here, so this check cannot be passed by two requests at once. */
            if (hasMbstfRequestInFlight(ids->first, ids->second)) {
                ogs_debug("The creation of MBS Distribution Session %s of Ingest Session %s is still waiting for "
                          "the MBSTF, not requesting it again", ids->second.c_str(), ids->first.c_str());
                return true;
            }

            try {
                //std::shared_ptr<UserDataIngSession> ing_session = find(ids_ptr->first);
                std::shared_ptr<UserDataIngSession> ing_session = locate(ids->first);
                /* A request queued before the MBSTF's answer arrived (the announcement channel's retry, an
                   event raised for every unanswered key) reaches here after it: the Distribution Session
                   exists and is not asked for again. sendMbstfRequests() applies the same test when it
                   queues the event. */
                if (ing_session->hasMbstfResponded(ids->second)) {
                    ogs_debug("MBS Distribution Session %s of Ingest Session %s was already answered by the MBSTF, "
                              "not requesting it again", ids->second.c_str(), ids->first.c_str());
                    return true;
                }
                /* TS 26.502 V18.6.0 table 4.6.2-1, row "Distribution Session starting": "The MBSF is
                   starting to establish the MBS Distribution session at the MBSTF." The row's
                   stimulating reference point column is empty, which the same clause defines as
                   stimulated by the MBSF itself, so the event is this send and not anything the
                   MBSTF later reports over Nmb2. */
                {
                    std::shared_ptr<ContextData> context_data(ing_session->getDistributionSessionInfoData(ids->second));
                    if (context_data && context_data->distributionSessionInfo) {
                        context_data->distributionSessionInfo->registerEvent(SubscribedEvents::DIST_SESS_STARTING);
                    }
                }
                if (!ing_session->nmbstfDiscoverAndSend(ids_ptr, Nmb2Build::buildNmb2DistSession, new UserDataIngDistSessId(*ids), nullptr)) {
                    std::shared_ptr<ContextData> establishing(ing_session->getDistributionSessionInfoData(ids->second));
                    if (establishing && establishing->release.establishing()) ing_session->reestablishMbstfResult(establishing, false);
                }
                return true;
            } catch (const std::out_of_range &e) {
                std::ostringstream err;
                err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
                ogs_error("%s", err.str().c_str());
            }
            return true;

        }
        case MBSF_LOCAL_SEND_MBSTF_PATCH_BUILD:
        {
            SessionIdContainer *ids = reinterpret_cast<SessionIdContainer*>(event.sbiData());
            try {
                //std::shared_ptr<UserDataIngSession> ing_session = find(ids->second->first);
                std::shared_ptr<UserDataIngSession> ing_session = locate(ids->second->first);
                sendMbsmfActivityStatus(ids->second);
                std::shared_ptr<UserDataIngSession::ContextData> context_data_ptr(ing_session->getDistributionSessionInfoData(ids->second->second));
                if (context_data_ptr->needsUpdate || (context_data_ptr->stateUpdate &&
                        context_data_ptr->last_reported_state !=
                                ing_session->wantedDistSessionState(context_data_ptr, context_data_ptr->info->getMbsDistSessState())
                        )
                   ) {
                    if (!ing_session->nmbstfDiscoverAndSend(ids->second, Nmb2Build::buildNmb2DistSessionPatch, nullptr, ids)) {
                        ing_session->noteUpdateOutcome(ids->second->second, false, ProblemCause::UNSPECIFIED_NF_FAILURE,
                                                       std::nullopt);
                    }
                } else {
                    // Nothing for the MBSTF to apply, so nothing will answer.
                    ing_session->noteUpdateOutcome(ids->second->second, false, std::nullopt, std::nullopt);
                }
            } catch (const std::out_of_range &e) {
                std::ostringstream err;
                err << "MBS User Data Ingest Session [" << ids->second->first << "] does not exist.";
                ogs_error("%s", err.str().c_str());
            }
            if (ids) delete ids;
            return true;

        }

        case MBSF_LOCAL_SET_DIST_SESSION_STATE:
        {
            StateRequest *request = reinterpret_cast<StateRequest*>(event.sbiData());
            try {
                std::shared_ptr<UserDataIngSession> ing_session = locate(request->ingSessionId);
                ing_session->m_stateRequestPending = false;
                std::shared_ptr<reftools::mbsf::DistSessionState> state(new reftools::mbsf::DistSessionState());
                *state = request->state;
                ing_session->setDistSessionState(state);
            } catch (const std::out_of_range &e) {
                ogs_debug("MBS User Data Ingest Session [%s] no longer exists, state request dropped",
                          request->ingSessionId.c_str());
            }
            delete request;
            return true;
        }
        case MBSF_LOCAL_SEND_IN_BAND_METADATA:
        {
            std::unique_ptr<InBandRequest> request(reinterpret_cast<InBandRequest*>(event.sbiData()));
            try {
                std::shared_ptr<UserDataIngSession> ing_session = locate(request->ingSessionId);
                std::shared_ptr<ContextData> context_data = ing_session->getDistributionSessionInfoData(request->distSessionKey);
                if (context_data) ing_session->sendInBandMetadata(context_data, *request);
            } catch (const std::out_of_range &) {
                ogs_debug("MBS User Data Ingest Session [%s] no longer exists, the in-band metadata is dropped", request->ingSessionId.c_str());
            }
            return true;
        }
        case MBSF_LOCAL_PROGRESS_RELEASE:
        {
            std::unique_ptr<UserDataIngDistSessId> ids(reinterpret_cast<UserDataIngDistSessId*>(event.sbiData()));
            try {
                std::shared_ptr<UserDataIngSession> ing_session = locate(ids->first);
                std::shared_ptr<ContextData> context_data = ing_session->getDistributionSessionInfoData(ids->second);
                if (context_data) {
                    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*ing_session->m_distSessInfosMutex);
                    context_data->release.progress(*ing_session->releasePeers(context_data));
                }
            } catch (const std::out_of_range &e) {
                ogs_debug("MBS User Data Ingest Session [%s] no longer exists, release progress dropped", ids->first.c_str());
            }
            return true;
        }
        case MBSF_LOCAL_SEND_MBSTF_DELETE_SESSION:
        {
            SessionIdContainer *ids = reinterpret_cast<SessionIdContainer*>(event.sbiData());
            try {
                //std::shared_ptr<UserDataIngSession> ing_session = find(ids->second->first);
                std::shared_ptr<UserDataIngSession> ing_session = locate(ids->second->first);
                std::shared_ptr<ContextData> context_data = ing_session->getDistributionSessionInfoData(ids->second->second);
                if (context_data->MBSSession) {
                    context_data->MBSSession->setActivityStatusFor(*ids->second, MBS_SESSION_ACTIVITY_STATUS_INACTIVE);
                    context_data->MBSSession->pushChanges();
                }
                /* The subscription made with a StatusSubscribe request goes before the Distribution Session it is of.
                   Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.7.1. */
                ing_session->unsubscribeFromMbstfStatus(context_data);
                if (!ing_session->nmbstfDiscoverAndSend(ids->second, Nmb2Build::buildNmb2DistSessionDelete, nullptr, ids)) {
                    /* Nothing will answer a release that was not sent: step 4c is over, and the release goes on with step 4d. */
                    ing_session->releaseMbstfEnded(context_data);
                }
            } catch (const std::out_of_range &e) {
                std::ostringstream err;
                err << "MBS User Data Ingest Session [" << ids->second->first << "] does not exist.";
                ogs_error("%s", err.str().c_str());
            }
            if (ids) delete ids;
            return true;
        }
        case MBSF_LOCAL_SEND_MBSTF_PATCH_ROLLBACK:
        {
            SessionIdContainer *ids = reinterpret_cast<SessionIdContainer*>(event.sbiData());
            try {
                std::shared_ptr<UserDataIngSession> ing_session = find(ids->second->first);

                std::shared_ptr<UserDataIngSession::ContextData> context_data_ptr(ing_session->getDistributionSessionInfoData(ids->second->second));
                if (context_data_ptr->needsUpdate || (context_data_ptr->stateUpdate &&
                        context_data_ptr->last_reported_state !=
                                ing_session->wantedDistSessionState(context_data_ptr, context_data_ptr->info->getMbsDistSessState()))) {
                    ing_session->nmbstfDiscoverAndSend(ids->second, Nmb2Build::buildNmb2DistSessionPatch, nullptr, ids);
                }
            } catch (const std::out_of_range &e) {
                std::ostringstream err;
                err << "MBS User Data Ingest Session [" << ids->second->first << "] does not exist.";
                ogs_error("%s", err.str().c_str());
            }
            if (ids) delete ids;
            return true;
        }

        default:
            return false;
    }
    return false;
}

void UserDataIngSession::mbstfMovedPermanently(ogs_sbi_xact_t *xact, const std::string &nf_instance_id)
{
    if (nf_instance_id.empty()) return;
    /* An instance this MBSF does not know cannot be addressed, and the instance that moved is the one that is asked again. */
    if (!ogs_sbi_nf_instance_find(const_cast<char*>(nf_instance_id.c_str()))) {
        ogs_warn("The MBSTF moved the request to NF instance %s, which is not known", nf_instance_id.c_str());
        return;
    }
    const std::shared_ptr<UserDataIngDistSessId> ids(getFromRegistry(xact));
    if (!ids) return;
    const std::shared_ptr<ContextData> context_data(getContextData(ids));
    if (!context_data) return;
    ogs_info("MBS Distribution Session %s of Ingest Session %s: the MBSTF is now NF instance %s", ids->second.c_str(), ids->first.c_str(), nf_instance_id.c_str());
    context_data->mbstfNFInstanceId = nf_instance_id;
}

ogs_sbi_xact_t *UserDataIngSession::nmbstfDiscoverOnly(const std::shared_ptr<ContextData> &data)
{
    ogs_sbi_xact_t *xact = nullptr;
    ogs_sbi_discovery_option_t *discovery_option = nullptr;

    if (!data->mbstfNFInstanceId.empty()) {
        discovery_option = ogs_sbi_discovery_option_new();
        ogs_assert(discovery_option);
        ogs_sbi_discovery_option_set_target_nf_instance_id(discovery_option, const_cast<char*>(data->mbstfNFInstanceId.c_str()));
    }


    xact = m_sbiObject->discoverOnly(data->streamId, OpenAPI_service_name_nmbstf_distsession, discovery_option);
    if (!xact) {
        ogs_error("discoverOnly() failed");
    } else {
       std::shared_ptr<UserDataIngDistSessId> ids(new UserDataIngDistSessId(data->ingSessionId, data->distSessionInfoKey));
       addToRegistry(xact, ids);
    }
    return xact;
}

ogs_sbi_xact_t *UserDataIngSession::nmbstfDiscoverAndSend(const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &ids,
                                                          ogs_sbi_build_f build, void *context, void *data)
{
    std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> user_data_ing_dist_sess_id(ids);
    ogs_sbi_xact_t *xact = nullptr;
    ogs_sbi_discovery_option_t *discovery_option = nullptr;

    std::shared_ptr<ContextData> context_data = getContextData(ids);
    if (!context_data->mbstfNFInstanceId.empty()) {
        discovery_option = ogs_sbi_discovery_option_new();
        ogs_assert(discovery_option);
        ogs_sbi_discovery_option_set_target_nf_instance_id(discovery_option,
                                                           const_cast<char*>(context_data->mbstfNFInstanceId.c_str()));
    }
    xact = m_sbiObject->discoverAndSend(context_data->streamId, OpenAPI_service_name_nmbstf_distsession, discovery_option, build, context, data);
    if (!xact) {
        ogs_error("discoverAndSend() failed");
    } else {
       addToRegistry(xact, user_data_ing_dist_sess_id);
    }
    return xact;
}

bool UserDataIngSession::sendAside(const std::shared_ptr<ContextData> &context_data, AsideRequest kind, ogs_sbi_build_f build,
                                   const std::string &subscription_id, const std::string &expiry_time, const std::string &content_type,
                                   const std::string &content_location, const std::string &content)
{
    if (!context_data || context_data->mbstfDistSessionId.empty()) return false;

    std::shared_ptr<UserDataIngDistSessId> ids(new UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey));
    /* The build function reads these during the call below and keeps nothing of them. */
    Nmb2Build::AsideArgs args{*ids, context_data->mbstfDistSessionId, subscription_id, expiry_time, content_type, content_location, content};

    ogs_sbi_discovery_option_t *discovery_option = nullptr;
    if (!context_data->mbstfNFInstanceId.empty()) {
        discovery_option = ogs_sbi_discovery_option_new();
        ogs_assert(discovery_option);
        ogs_sbi_discovery_option_set_target_nf_instance_id(discovery_option, const_cast<char*>(context_data->mbstfNFInstanceId.c_str()));
    }
    /* No inbound stream is waiting for the answer, so there is none to associate the transaction with. */
    ogs_sbi_xact_t *xact = m_sbiObject->discoverAndSend(OGS_INVALID_POOL_ID, OpenAPI_service_name_nmbstf_distsession, discovery_option, build, nullptr, &args);
    if (!xact) {
        ogs_error("The request to the MBSTF for MBS Distribution Session %s of Ingest Session %s could not be made",
                  context_data->distSessionInfoKey.c_str(), context_data->ingSessionId.c_str());
        return false;
    }
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    s_xactRegistry[xact] = ids;
    s_asideXacts[xact] = kind;
    return true;
}

static DistSessionState::Enum state_value(const std::optional<std::shared_ptr<DistSessionState>> &state);

bool UserDataIngSession::sendInBandMetadata(const std::shared_ptr<ContextData> &context_data, const InBandRequest &request)
{
    if (!context_data || !context_data->info) return false;
    bool object_distribution = false;
    bool active = false;
    {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        const auto &method = context_data->info->getDistrMethod();
        object_distribution = method && method->getValue() == DistributionMethod::VAL_OBJECT;
        active = state_value(context_data->info->getMbsDistSessState()) == DistSessionState::VAL_ACTIVE && !context_data->release.active();
    }
    /* A new version of the Session Description of a download session is sent in-band of that session, which is sending while it is ACTIVE.
       Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
    if (!inbandmetadata::toSend(true, object_distribution, active)) {
        ogs_debug("The file of MBS Distribution Session %s of Ingest Session %s is not sent in-band: it is not a download session that is ACTIVE",
                  request.distSessionKey.c_str(), request.ingSessionId.c_str());
        return false;
    }
    return sendAside(context_data, AsideRequest::IN_BAND_METADATA, Nmb2Build::buildNmb2InBandMetadata, std::string(), std::string(),
                     request.contentType, request.contentLocation, request.content);
}

/* The ADPD that the parameters of the object repair of the Distribution Session give: the repair after the session from the object repair base URL and its back-off
   parameters, and the repair during the session from the in-session parameters. */
static std::string associated_procedure_description_of(const std::shared_ptr<UserDataIngSession::ContextData> &context_data)
{
    adpd::Description description;
    if (!context_data || !context_data->distributionSessionInfo) return adpd::generate(description);

    auto number = [](const std::optional<int32_t> &value) -> std::optional<unsigned long> {
        if (!value || *value < 0) return std::nullopt;
        return static_cast<unsigned long>(*value);
    };
    const auto post = context_data->distributionSessionInfo->populateObjRepairParameters(context_data->ingSessionId, context_data->distSessionInfoKey);
    if (post && post.value() && post.value()->objectRepairParameters()) {
        const auto &model = post.value()->objectRepairParameters();
        adpd::PostSessionRepair repair;
        if (model->getObjectRepairBaseLocator()) repair.serviceUris.push_back(*model->getObjectRepairBaseLocator());
        const auto &back_off = model->getBackOffParameters();
        if (back_off && back_off.value()) {
            repair.offsetTime = number(back_off.value()->getOffsetTime());
            repair.randomTimePeriod = number(back_off.value()->getRandomTimePeriod()).value_or(0);
        }
        if (!repair.serviceUris.empty()) description.postFileRepair = repair;
    }
    const auto in_session = context_data->distributionSessionInfo->populateInSessionObjRepairParameters(context_data->ingSessionId, context_data->distSessionInfoKey);
    if (in_session && in_session.value() && in_session.value()->objectRepairParameters()) {
        const auto &model = in_session.value()->objectRepairParameters();
        adpd::InSessionRepair repair;
        repair.objectDistributionBaseLocator = model->getObjectDistributionBaseLocator();
        if (model->getObjectRepairBaseLocator()) repair.objectRepairBaseLocators.push_back(*model->getObjectRepairBaseLocator());
        const auto &back_off = model->getBackOffParameters();
        if (back_off && back_off.value()) {
            repair.offsetTime = number(back_off.value()->getOffsetTime());
            repair.randomTimePeriod = number(back_off.value()->getRandomTimePeriod());
        }
        if (model->getRepairLimitPercentage() && *model->getRepairLimitPercentage() >= 0) repair.repairLimitPercentage = static_cast<unsigned long>(std::lround(*model->getRepairLimitPercentage()));
        description.inSessionRepair = repair;
    }
    return adpd::generate(description);
}

void UserDataIngSession::refreshAssociatedProcedureDescription(const std::shared_ptr<ContextData> &context_data)
{
    if (!context_data || !context_data->info || isUserServiceAnnouncementChannel(context_data->distSessionInfoKey)) return;
    const auto &method = context_data->info->getDistrMethod();
    const bool object_distribution = method && method->getValue() == DistributionMethod::VAL_OBJECT;
    if (!object_distribution) return;

    const std::string now = associated_procedure_description_of(context_data);
    std::string sent;
    bool replica_active = false;
    {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        if (context_data->adpdSent.empty()) {
            /* The first description is what the announcement of the parameters says, and is not sent. */
            context_data->adpdSent = now;
            return;
        }
        sent = context_data->adpdSent;
        replica_active = context_data->last_reported_state.getValue() == DistSessionState::VAL_ACTIVE && !context_data->release.active();
    }
    /* The parameters of the session changed: the new description is sent in-band of the download session, where it overwrites what the clients had.
       Basis: 3GPP TS 26.346 V19.3.0, clause 9.2. */
    if (!adpd::toSend(object_distribution, replica_active, sent, now)) return;
    const InBandRequest request{context_data->ingSessionId, context_data->distSessionInfoKey, adpd::mediaType(), adpd::location(context_data->distSessionInfoKey), now};
    if (sendInBandMetadata(context_data, request)) {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        context_data->adpdSent = now;
    }
}

void UserDataIngSession::refreshMikeyInBand(const std::shared_ptr<ContextData> &context_data)
{
    if (!context_data || !context_data->info || isUserServiceAnnouncementChannel(context_data->distSessionInfoKey)) return;
    const auto &method = context_data->info->getDistrMethod();
    const bool object_distribution = method && method->getValue() == DistributionMethod::VAL_OBJECT;
    if (!object_distribution) return;
    const auto keys = MbssfService::self().currentSecurityKeys(m_UserDataIngSessionId);
    if (!keys) return;

    const std::string identity = inbandmetadata::keyIdentity(keys->mskId, keys->mtkId);
    std::string sent;
    bool replica_active = false;
    {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        sent = context_data->mikeySent;
        replica_active = context_data->last_reported_state.getValue() == DistSessionState::VAL_ACTIVE && !context_data->release.active();
    }
    if (!inbandmetadata::mikeyToSend(object_distribution, replica_active, sent, identity)) return;
    const auto message = MbssfService::self().mikeyMessage(m_UserDataIngSessionId);
    if (!message) return;
    const InBandRequest request{context_data->ingSessionId, context_data->distSessionInfoKey, inbandmetadata::mikeyMediaType(),
                                inbandmetadata::mikeyLocation(context_data->distSessionInfoKey), *message};
    if (sendInBandMetadata(context_data, request)) {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        context_data->mikeySent = identity;
    }
}

void UserDataIngSession::postInBandMetadata(const std::string &dist_session_key, const std::string &content_type, const std::string &content_location, const std::string &content)
{
    sendLocalEvent(MBSF_LOCAL_SEND_IN_BAND_METADATA, new InBandRequest{m_UserDataIngSessionId, dist_session_key, content_type, content_location, content});
}

bool UserDataIngSession::subscribeToMbstfStatus(const std::shared_ptr<ContextData> &context_data)
{
    if (!App::self().context()->mbstfStatusSubscriptionSeparate) return false;
    if (!context_data) return false;
    {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        if (!context_data->mbstfSubscriptionId.empty()) return false;
    }
    return sendAside(context_data, AsideRequest::SUBSCRIBE, Nmb2Build::buildNmb2DistSessionStatusSubscribe, std::string());
}

void UserDataIngSession::unsubscribeFromMbstfStatus(const std::shared_ptr<ContextData> &context_data)
{
    if (!context_data) return;
    std::string subscription_id;
    {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        subscription_id.swap(context_data->mbstfSubscriptionId);
        context_data->mbstfSubscriptionExpiry = std::nullopt;
        context_data->mbstfSubscriptionRenewing = false;
    }
    if (subscription_id.empty()) return;
    sendAside(context_data, AsideRequest::UNSUBSCRIBE, Nmb2Build::buildNmb2DistSessionStatusUnsubscribe, subscription_id);
}

void UserDataIngSession::noteMbstfSubscriptionExpiry(const std::shared_ptr<ContextData> &context_data, const std::optional<std::string> &expiry_time)
{
    if (!context_data) return;
    {
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
        const auto now = std::chrono::system_clock::now();
        const std::optional<std::chrono::seconds> lifetime(expiry_time ? mbstfstatussubscription::grantedLifetime(*expiry_time, now) : std::nullopt);
        if (!lifetime) {
            /* A subscription with no expiry time does not lapse, and there is nothing to renew. */
            context_data->mbstfSubscriptionExpiry = std::nullopt;
        } else {
            /* The longest lifetime that the MBSTF has granted is the one that a renewal asks for, so that the rounding of the lifetime to whole seconds does not
               shorten the subscription at every renewal. */
            if (context_data->mbstfSubscriptionLifetime < *lifetime || !context_data->mbstfSubscriptionExpiry) context_data->mbstfSubscriptionLifetime = *lifetime;
            context_data->mbstfSubscriptionExpiry = now + *lifetime;
            /* The renewal is never due in less than a second, so that a subscription that the MBSTF grants for a moment is not renewed in a tight loop. */
            context_data->mbstfSubscriptionRenewAt = std::max(mbstfstatussubscription::renewalTime(*context_data->mbstfSubscriptionExpiry, *lifetime),
                                                              now + std::chrono::seconds(1));
        }
    }
    armMbstfSubscriptionRenewal();
}

void UserDataIngSession::armMbstfSubscriptionRenewal()
{
    std::optional<std::chrono::system_clock::time_point> next;
    forEachDistributionSessionInfo([&next](const std::string &, const std::shared_ptr<ContextData> &context) -> bool {
        if (!context || context->mbstfSubscriptionId.empty() || !context->mbstfSubscriptionExpiry || context->mbstfSubscriptionRenewing) return true;
        if (!next || context->mbstfSubscriptionRenewAt < *next) next = context->mbstfSubscriptionRenewAt;
        return true;
    });
    if (!next) {
        if (m_subscriptionRenewalTimer) m_subscriptionRenewalTimer->stop();
        return;
    }
    if (!m_subscriptionRenewalTimer) {
        m_subscriptionRenewalTimer.reset(new Open5GSTimer(ogs_timer_add(ogs_app()->timer_mgr, renewMbstfSubscriptionsTimer, (void *)m_UserDataIngSessionId.c_str())));
    }
    m_subscriptionRenewalTimer->start(timerDurationMs(*next, std::chrono::system_clock::now()));
}

void UserDataIngSession::renewMbstfSubscriptionsTimer(void *data)
{
    const std::string id(reinterpret_cast<const char*>(data));
    try {
        find(id)->renewMbstfSubscriptions();
    } catch (const std::out_of_range &e) {
        ogs_error("%s", std::format("MBS User Data Ingest Session [{}] does not exist.", id).c_str());
    }
}

void UserDataIngSession::securityKeysTimer(void *data)
{
    const std::string id(reinterpret_cast<const char*>(data));
    try {
        find(id)->refreshSecurityKeys();
    } catch (const std::out_of_range &e) {
        ogs_error("%s", std::format("MBS User Data Ingest Session [{}] does not exist.", id).c_str());
    }
}

void UserDataIngSession::armSecurityKeysRefresh()
{
    /* The MSK or the MTK that is due is rotated by the key management server at its next tick, so the keys are looked at after the tick that follows the time they are due. */
    const auto due = MbssfService::self().nextKeyChange(m_UserDataIngSessionId);
    if (!due) {
        if (m_securityKeysTimer) m_securityKeysTimer->stop();
        return;
    }
    const auto now = std::chrono::system_clock::now();
    const auto look_at = std::max(*due + MbssfService::self().keyTickInterval() + std::chrono::milliseconds(100), now + std::chrono::milliseconds(500));
    if (!m_securityKeysTimer) {
        m_securityKeysTimer.reset(new Open5GSTimer(ogs_timer_add(ogs_app()->timer_mgr, securityKeysTimer, (void *)m_UserDataIngSessionId.c_str())));
    }
    m_securityKeysTimer->start(timerDurationMs(look_at, now));
}

void UserDataIngSession::refreshSecurityKeys()
{
    const auto keys = MbssfService::self().currentSecurityKeys(m_UserDataIngSessionId);
    if (keys) {
        std::vector<std::shared_ptr<MBSMFMBSSession>> sessions;
        forEachDistributionSessionInfo([&sessions](const std::string &, const std::shared_ptr<ContextData> &context) -> bool {
            if (context && context->MBSSession && !context->release.active()) sessions.push_back(context->MBSSession);
            return true;
        });
        /* The MBS Session of a multiplex is one for all its members, which see the keys as given after the first. When the MSK needs to be updated the MBSF sends the updated
           multicast session security context to the MB-SMF, with an updated MTK where there is one.
           Basis: 3GPP TS 23.247 V19.3.0, clause 6.13. */
        for (const auto &session : sessions) {
            if (session->setSecurityKeys(*keys)) session->pushChanges();
        }
        /* A download session of the Ingest Session is given the MIKEY message of the new MTK, in-band of the session.
           Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.3.2.1. */
        std::vector<std::shared_ptr<ContextData>> contexts;
        forEachDistributionSessionInfo([&contexts](const std::string &, const std::shared_ptr<ContextData> &context) -> bool {
            if (context) contexts.push_back(context);
            return true;
        });
        for (const auto &context : contexts) refreshMikeyInBand(context);
    }
    armSecurityKeysRefresh();
}

void UserDataIngSession::renewMbstfSubscriptions()
{
    const auto now = std::chrono::system_clock::now();
    std::vector<std::shared_ptr<ContextData>> to_renew;
    std::vector<std::shared_ptr<ContextData>> lapsed;
    forEachDistributionSessionInfo([&](const std::string &, const std::shared_ptr<ContextData> &context) -> bool {
        if (!context || context->mbstfSubscriptionId.empty() || !context->mbstfSubscriptionExpiry || context->mbstfSubscriptionRenewing) return true;
        if (*context->mbstfSubscriptionExpiry <= now) {
            lapsed.push_back(context);
        } else if (context->mbstfSubscriptionRenewAt <= now) {
            to_renew.push_back(context);
        }
        return true;
    });

    for (const auto &context : lapsed) {
        /* The subscription became invalid before it could be extended, so the MBSTF no longer notifies it: the MBSF subscribes again. */
        ogs_warn("The subscription to the events of MBS Distribution Session %s of Ingest Session %s at the MBSTF has expired: subscribing again",
                 context->distSessionInfoKey.c_str(), context->ingSessionId.c_str());
        {
            std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
            context->mbstfSubscriptionId.clear();
            context->mbstfSubscriptionExpiry = std::nullopt;
        }
        subscribeToMbstfStatus(context);
    }
    for (const auto &context : to_renew) {
        std::string subscription_id;
        {
            std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
            subscription_id = context->mbstfSubscriptionId;
            context->mbstfSubscriptionRenewing = true;
        }
        const std::string expiry_time(mbstfstatussubscription::renewedExpiryTime(now, context->mbstfSubscriptionLifetime));
        if (!sendAside(context, AsideRequest::UPDATE, Nmb2Build::buildNmb2DistSessionStatusUpdate, subscription_id, expiry_time)) {
            std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
            context->mbstfSubscriptionRenewing = false;
            context->mbstfSubscriptionRenewAt = now + std::chrono::milliseconds(RENEWAL_RETRY_MS);
        }
    }
    armMbstfSubscriptionRenewal();
}

bool UserDataIngSession::retrieveFromMbstf(const std::shared_ptr<ContextData> &context_data)
{
    if (!context_data) return false;
    {
        /* One reading of the Distribution Session at a time is enough to learn what the MBSTF holds. */
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        for (const auto &[xact, kind] : s_asideXacts) {
            if (kind != AsideRequest::RETRIEVE) continue;
            auto it = s_xactRegistry.find(xact);
            if (it != s_xactRegistry.end() && it->second && it->second->first == context_data->ingSessionId &&
                    it->second->second == context_data->distSessionInfoKey) return true;
        }
    }
    return sendAside(context_data, AsideRequest::RETRIEVE, Nmb2Build::buildNmb2DistSessionRetrieve, std::string());
}

std::optional<UserDataIngSession::AsideRequest> UserDataIngSession::asideRequest(ogs_sbi_xact_t *xact)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    auto it = s_asideXacts.find(xact);
    if (it == s_asideXacts.end()) return std::nullopt;
    return it->second;
}

void UserDataIngSession::handleMbstfAsideResponse(ogs_sbi_xact_t *xact, int status, const char *location, const std::string &content)
{
    const std::optional<AsideRequest> kind(asideRequest(xact));
    std::shared_ptr<UserDataIngDistSessId> ids(getFromRegistry(xact));
    if (!kind || !ids) return;

    std::shared_ptr<UserDataIngSession> ing_session;
    std::shared_ptr<ContextData> context_data;
    try {
        ing_session = locate(ids->first);
        context_data = ing_session->getDistributionSessionInfoData(ids->second);
    } catch (const std::out_of_range &) {
    }
    if (!ing_session || !context_data) {
        ogs_debug("MBS Distribution Session %s of Ingest Session %s is gone, the answer of the MBSTF to a request for it is dropped",
                  ids->second.c_str(), ids->first.c_str());
        return;
    }

    switch (*kind) {
    case AsideRequest::SUBSCRIBE:
    {
        mbstfstatussubscription::SubscribeAnswer answer(mbstfstatussubscription::readSubscribeAnswer(status, location, content, context_data->mbstfDistSessionId));
        if (!answer.created) {
            ogs_error("The subscription to the events of MBS Distribution Session %s of Ingest Session %s was not made: %s",
                      ids->second.c_str(), ids->first.c_str(), answer.problem.c_str());
            break;
        }
        {
            std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*ing_session->m_distSessInfosMutex);
            context_data->mbstfSubscriptionId = answer.subscriptionId;
        }
        ogs_info("Subscribed to the events of MBS Distribution Session %s of Ingest Session %s at the MBSTF (subscription %s)",
                 ids->second.c_str(), ids->first.c_str(), answer.subscriptionId.c_str());
        ing_session->noteMbstfSubscriptionExpiry(context_data, answer.expiryTime);
        /* The events that the MBSTF reports in its answer are those of a notification. */
        if (answer.reports && context_data->distributionSessionInfo) {
            try {
                context_data->distributionSessionInfo->processStatusNotifyReqData(ing_session, *answer.reports, true);
            } catch (const std::exception &ex) {
                ogs_error("Unable to process the events reported in the answer to the subscription: %s", ex.what());
            }
        }
        break;
    }
    case AsideRequest::UPDATE:
    {
        const mbstfstatussubscription::UpdateAnswer answer(mbstfstatussubscription::readUpdateAnswer(status, content));
        {
            std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*ing_session->m_distSessInfosMutex);
            context_data->mbstfSubscriptionRenewing = false;
        }
        if (answer.updated) {
            ogs_info("The subscription to the events of MBS Distribution Session %s of Ingest Session %s at the MBSTF is extended",
                     ids->second.c_str(), ids->first.c_str());
            ing_session->noteMbstfSubscriptionExpiry(context_data, answer.expiryTime);
            break;
        }
        if (answer.gone) {
            /* The MBSTF no longer holds it: the MBSF subscribes again. */
            ogs_warn("The MBSTF does not hold the subscription to the events of MBS Distribution Session %s of Ingest Session %s: subscribing again",
                     ids->second.c_str(), ids->first.c_str());
            {
                std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*ing_session->m_distSessInfosMutex);
                context_data->mbstfSubscriptionId.clear();
                context_data->mbstfSubscriptionExpiry = std::nullopt;
            }
            ing_session->subscribeToMbstfStatus(context_data);
            break;
        }
        ogs_warn("The subscription to the events of MBS Distribution Session %s of Ingest Session %s was not extended: %s",
                 ids->second.c_str(), ids->first.c_str(), answer.problem.c_str());
        {
            /* The subscription still holds until its expiry time, so the MBSF tries again shortly, and makes a new one if it lapses. */
            std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*ing_session->m_distSessInfosMutex);
            context_data->mbstfSubscriptionRenewAt = std::chrono::system_clock::now() + std::chrono::milliseconds(RENEWAL_RETRY_MS);
        }
        ing_session->armMbstfSubscriptionRenewal();
        break;
    }
    case AsideRequest::UNSUBSCRIBE:
        if (!mbstfstatussubscription::unsubscribed(status)) {
            ogs_warn("The MBSTF answered the removal of the subscription to MBS Distribution Session %s of Ingest Session %s with status %d",
                     ids->second.c_str(), ids->first.c_str(), status);
        }
        break;
    case AsideRequest::IN_BAND_METADATA:
    {
        const inbandmetadata::Answer answer(inbandmetadata::readAnswer(status));
        if (answer.accepted) {
            ogs_info("The MBSTF sends the file given for MBS Distribution Session %s of Ingest Session %s in-band", ids->second.c_str(), ids->first.c_str());
        } else {
            ogs_warn("The MBSTF did not take the file given for MBS Distribution Session %s of Ingest Session %s to send in-band: %s",
                     ids->second.c_str(), ids->first.c_str(), answer.problem.c_str());
        }
        break;
    }
    case AsideRequest::RETRIEVE:
        if (status != OGS_SBI_HTTP_STATUS_OK) {
            ogs_warn("The MBSTF answered the retrieval of MBS Distribution Session %s of Ingest Session %s with status %d",
                     ids->second.c_str(), ids->first.c_str(), status);
            break;
        }
        try {
            /* What the MBSTF holds is what the next decision starts from: the state that it reports is the last one reported, whatever the MBSF last asked. */
            std::shared_ptr<DistSession> dist_session(new DistSession(CJson::parse(content), false));
            std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*ing_session->m_distSessInfosMutex);
            const auto &state = dist_session->getDistSessionState();
            if (state) context_data->last_reported_state = *state;
            context_data->distSession = dist_session;
        } catch (const std::exception &ex) {
            ogs_error("The MBS Distribution Session %s of Ingest Session %s that the MBSTF returned cannot be read: %s",
                      ids->second.c_str(), ids->first.c_str(), ex.what());
        }
        break;
    }
}

UserDataIngSession &UserDataIngSession::setNFInstance(OpenAPI_service_name_e service_type, ogs_sbi_nf_instance_t *nf_instance)
{
    m_sbiObject->setNFInstance(service_type, nf_instance);
    return *this;
}

UserDataIngSession &UserDataIngSession::createTimer() {
   if (!m_activePeriodsTimer) {
       m_activePeriodsTimer.reset(new Open5GSTimer(ogs_timer_add(ogs_app()->timer_mgr, changeDistSessionState, (void *)m_UserDataIngSessionId.c_str())));
       if (!m_activePeriodsTimer) {
           ogs_error("ogs_timer_add() failed");
       }
   }
   return *this;
}

const DistSessionState &UserDataIngSession::getDistSessionState(const std::optional<std::shared_ptr<DistSessionState>> &user_state) const
{
    if(m_activePeriods) {
        return m_activePeriods->currentState(user_state);
    }
    std::shared_ptr< DistSessionState > dist_sess_state = user_state.value();
    if(!dist_sess_state) {
        throw std::runtime_error("Distribution Session State is null");
    }
    return *dist_sess_state;
}

static DistSessionState::Enum state_value(const std::optional<std::shared_ptr<DistSessionState>> &state)
{
    return (state && state.value()) ? state.value()->getValue() : DistSessionState::NO_VAL;
}

DistSessionState UserDataIngSession::wantedDistSessionState(const std::shared_ptr<ContextData> &context_data,
                                                            const std::optional<std::shared_ptr<DistSessionState>> &user_state) const
{
    if (!context_data) return getDistSessionState(user_state);

    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    /* While the entity is held INACTIVE the schedule is asked with the state that the Application Provider gave, as the INACTIVE of the entity is the clause's and not an ask.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    const DistSessionState &scheduled = getDistSessionState(entitystate::scheduleInput(context_data->entityHeld, context_data->askedState, user_state));
    /* The hold keeps a Distribution Session stopped by a severe error INACTIVE for the rest of the active period, and ends when the schedule leaves ACTIVE so
       that the next active period starts afresh.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    if (context_data->severeErrorHold && !severeerror::holdStillNeeded(scheduled.getValue())) context_data->severeErrorHold = false;
    const DistSessionState::Enum effective = severeerror::effectiveState(scheduled.getValue(), context_data->severeErrorHold);
    if (effective == scheduled.getValue()) return scheduled;
    DistSessionState wanted;
    wanted = effective;
    return wanted;
}

DistSessionState UserDataIngSession::storedDistSessionState(const std::shared_ptr<ContextData> &context_data,
                                                            const std::optional<std::shared_ptr<DistSessionState>> &user_state) const
{
    const DistSessionState wanted = wantedDistSessionState(context_data, user_state);
    if (!context_data) return wanted;
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    DistSessionState stored;
    stored = entitystate::stored(context_data->entityHeld, wanted.getValue());
    return stored;
}

void UserDataIngSession::sendMbsmfActivityStatus(
                                    const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &user_data_ing_dist_sess_ids)
{
    std::shared_ptr<ContextData> context_data = getContextData(user_data_ing_dist_sess_ids);

    std::optional<std::shared_ptr<DistSessionState>> dist_session_state = context_data->info->getMbsDistSessState();
    if (!dist_session_state.has_value()) return;

    std::shared_ptr< DistSessionState > dist_sess_state = dist_session_state.value();

    /* A Distribution Session that has been released holds no MBS Session at the MB-SMF. */
    if (!context_data->MBSSession) return;

    context_data->MBSSession->setActivityStatusFor(UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey),
                                                   mbsmfactivity::activityStatus(context_data->MBSSession->getServiceType(), dist_sess_state->getValue()));
    context_data->MBSSession->pushChanges();

}

void UserDataIngSession::sendNotificationsEvent(
                                    const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &user_data_ing_dist_sess_ids)
{
    std::shared_ptr<UserDataIngSession::ContextData> context_data = getContextData(user_data_ing_dist_sess_ids);

    std::optional<std::shared_ptr<DistSessionState>> dist_session_state = context_data->info->getMbsDistSessState();
    if (!dist_session_state.has_value()) return;

    std::shared_ptr< DistSessionState > dist_sess_state = dist_session_state.value();

    if (*dist_sess_state == DistSessionState::VAL_ESTABLISHED) {
        try {
            std::shared_ptr<UserDataIngSession> ing_session = UserDataIngSession::find(user_data_ing_dist_sess_ids->first);
            ing_session->pushNotificationsEvent();
        } catch (const std::out_of_range &e) {
                std::ostringstream err;
                err << "MBS User Data Ingest Session [" << user_data_ing_dist_sess_ids->first << "] does not exist.";
                ogs_error("%s", err.str().c_str());
        }
    }
}

void UserDataIngSession::pushNotificationsEvent() const
{
    std::shared_ptr<Open5GSEvent> event(new UserDataIngSessionNotificationEvent(*this));
    App::self().ogsApp()->pushEvent(event);
}

bool UserDataIngSession::startTimer()
{

    if (m_startTimer) {
        if (m_activePeriodsTimer) m_activePeriodsTimer->stop();
        m_startTimer = false;
    }

    ActivePeriodsBase::TimestampAndActiveFlag transition = m_activePeriods->nextTransition();

    if (transition.first.has_value()) {
        int64_t dur_ms = duration_timer(transition.first.value());
        m_activePeriodsTimer->start(dur_ms);
        ogs_debug("Next activePeriods event in %" PRIi64 "ms", dur_ms);
        m_startTimer = true;
        m_expiryArmed = false;
        return true;
    }
    /* The schedule has nothing left to do. An Ingest Session with a last active period is then released and deleted by the MBSF, which is done on the next
       turn of the event loop and not here: this runs while a request is being answered, and the deactivation that the end of the period asked of the MBSTF is
       on its way. The same holds for one whose periods were all in the past when it was provisioned, which expires at once.
       Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.2.2. */
    if (m_activePeriodsTimer && !teardownRequested() && expiry::due(false, m_activePeriods->expiryTime())) {
        m_activePeriodsTimer->start(EXPIRY_RETRY_MS);
        m_startTimer = true;
        m_expiryArmed = true;
        return true;
    }
    return false;
}

void UserDataIngSession::expire()
{
    m_expiryArmed = false;
    if (teardownRequested()) return;

    std::vector<expiry::Progress> progress;
    forEachDistributionSessionInfo([this, &progress](const std::string &key, const std::shared_ptr<ContextData> &context) -> bool {
        if (!context) return true;
        /* A Distribution Session that was released after a severe error holds nothing, and does not hold the release back. */
        progress.push_back(expiry::progress(context->receivedMBSTFResponse && context->MBSSessionStatus == MBSSessionState::CREATED,
                                            hasMbstfRequestInFlight(m_UserDataIngSessionId, key), context->release.active(), context->release.released()));
        return true;
    });
    if (!expiry::canBeReleased(progress)) {
        ogs_debug("MBS User Data Ingest Session [%s] has reached the end of its schedule, but its Distribution Sessions are not settled: trying again in %d ms",
                  m_UserDataIngSessionId.c_str(), EXPIRY_RETRY_MS);
        m_activePeriodsTimer->start(EXPIRY_RETRY_MS);
        m_startTimer = true;
        m_expiryArmed = true;
        return;
    }

    ogs_info("MBS User Data Ingest Session [%s] has reached the end of its last active period: it is released and deleted", m_UserDataIngSessionId.c_str());
    /* What the delete of the Application Provider does with no request to answer, as when the MBS User Service is removed: the Distribution Sessions are
       released at the MBSTF and at the MB-SMF and the Ingest Session goes with them. Nothing registered to release is deleted at once. */
    requestRemoval();
    if (sendMbstfDelRequests() == 0) {
        App::self().context()->deleteUserDataIngSession(m_UserDataIngSessionId);
    }
}

std::optional<SubscribedEvents::DateTime> UserDataIngSession::timeOfLatestDistributionSessionEvent(SubscribedEvents::EventTypeBitMask event_type) const
{
    std::optional<SubscribedEvents::DateTime> result;
    forEachDistributionSessionInfo([event_type, &result](const auto &id, const auto &context) -> bool {
        const SubscribedEvents &subscribed_events = context->distributionSessionInfo->eventTimestamps();
        auto timepoint = subscribed_events.timepointForEventType(event_type).first;
        if (timepoint && (!result || timepoint.value() > result.value())) {
            result = timepoint;
        }
        return true;
    });
    return result;
}

void UserDataIngSession::forEachDistributionSessionInfo(const std::function<bool(const std::string &id, const std::shared_ptr<ContextData> &ctx)> &fn)
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &[id, ctx] : m_distributionSessionInfos) {
        if (!fn(id, ctx)) break;
    }
}

void UserDataIngSession::forEachDistributionSessionInfo(const std::function<bool(const std::string &id, const std::shared_ptr<const ContextData> &ctx)> &fn) const
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &[id, ctx] : m_distributionSessionInfos) {
        if (!fn(id, std::const_pointer_cast<const ContextData>(ctx))) break;
    }
}

void UserDataIngSession::forEachServiceScheduleDesc(const std::function<bool(const std::string&, const std::shared_ptr<ServiceScheduleDesc>&)> &fn)
{
    std::lock_guard<decltype(m_serviceScheduleDescMutex)::element_type> lock(*m_serviceScheduleDescMutex);
    for (const auto &[id, desc] : m_serviceScheduleDescs) {
        if (!fn(id, desc)) break;
    }
}

void UserDataIngSession::forEachServiceScheduleDesc(const std::function<bool(const std::string&, const std::shared_ptr<const ServiceScheduleDesc>&)> &fn) const
{
    std::lock_guard<decltype(m_serviceScheduleDescMutex)::element_type> lock(*m_serviceScheduleDescMutex);
    for (const auto &[id, desc] : m_serviceScheduleDescs) {
        if (!fn(id, std::const_pointer_cast<const ServiceScheduleDesc>(desc))) break;
    }
}

void UserDataIngSession::addToDistributionSessionInfos(const std::string &key, const std::shared_ptr<ContextData> &context)
{
    auto app_context = App::self().context();
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    if (context && context->info) {
        auto &mbs_session_id = context->info->getMbsSessionId();
        if (mbs_session_id) {
            const auto &mbs_svc_area = context->info->getTgtServAreas();
            const auto &ext_mbs_svc_area = context->info->getExtTgtServAreas();
            app_context->addMbsSessionId(!!mbs_session_id.value()->getSsm(), mbs_session_id.value(),
                                         mbs_svc_area?mbs_svc_area.value():std::shared_ptr<MbsServiceArea>(),
                                         ext_mbs_svc_area?ext_mbs_svc_area.value():std::shared_ptr<ExternalMbsServiceArea>());
        }
    }
    m_distributionSessionInfos[key] = context;

    /* A Distribution Session that an Application Provider provisioned is INACTIVE until the MBSTF has created its replica, whatever the schedule says: the entity is held
       INACTIVE, with the state that was asked for kept for the schedule, and moves to the state of the schedule in moveReplicasToSchedule().
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    if (context && context->info && !isUserServiceAnnouncementChannel(key)) {
        context->entityHeld = true;
        const auto &asked = context->info->getMbsDistSessState();
        if (asked.has_value() && asked.value()) context->askedState = std::shared_ptr<DistSessionState>(new DistSessionState(*asked.value()));
        std::shared_ptr<DistSessionState> inactive(new DistSessionState());
        *inactive = DistSessionState::VAL_INACTIVE;
        context->info->setMbsDistSessState(inactive);
        if (context->distributionSessionInfo) context->distributionSessionInfo->setDistSessionState(inactive);
    }
}

std::shared_ptr<UserDataIngSession::ContextData> UserDataIngSession::getDistributionSessionInfoData(const std::string &key) const
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    auto it = m_distributionSessionInfos.find(key);
    if (it != m_distributionSessionInfos.end()) {
        return it->second;
    }
    /* The identifier of a Distribution Session is also the mbsDistSessionId the MBSF gave it, not only its key in
       mbsDisSessInfos: TS 29.580 V18.8.0 says of SubscribedEvent.mbsDistSessionId that it "Represents the identifier
       for the MBS Distribution Session to which the subscribed MBS User Data Ingest Session Status event is
       related", so a subscription may name either. */
    for (const auto &entry : m_distributionSessionInfos) {
        if (!entry.second || !entry.second->info) continue;
        const std::optional<std::string> &assigned = entry.second->info->getMbsDistSessionId();
        if (assigned.has_value() && *assigned == key) return entry.second;
    }
    return nullptr;
}

void UserDataIngSession::removeDistributionSessionInfo(const std::string &key)
{
    auto app_context = App::self().context();
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data && context_data->MBSSession) {
        context_data->MBSSession->deleteSessionFor(UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey), true);
    }
    if (context_data && context_data->distributionSessionInfo) {
        auto mbs_session_id = context_data->distributionSessionInfo->getUniqueMbsSessionId();
        if (mbs_session_id && app_context->haveMbsSessionId(mbs_session_id)) {
            app_context->deleteMbsSessionId(mbs_session_id);
        }
    }
    m_distributionSessionInfos.erase(key);
}

void UserDataIngSession::deleteDistributionSessionInfo(const std::string &key)
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    m_distributionSessionInfos.erase(key);
}

void UserDataIngSession::addToRegistry(ogs_sbi_xact_t* xact, const std::shared_ptr<UserDataIngDistSessId> &ids)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    s_xactRegistry[xact] = ids;

}

void UserDataIngSession::addToRegistry(const std::string &dist_session_id, const std::shared_ptr<UserDataIngDistSessId> &ids)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    s_distSessionIdRegistry[dist_session_id] = ids;

}

bool UserDataIngSession::hasMbstfRequestInFlight(const std::string &ing_session_id, const std::string &dist_session_key)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    for (const auto &[xact, ids] : s_xactRegistry) {
        /* The requests next to the Distribution Session (its subscription, its retrieval) are not what a step of the Ingest Session waits for. */
        if (s_asideXacts.count(xact)) continue;
        if (ids && ids->first == ing_session_id && ids->second == dist_session_key) return true;
    }
    return false;
}

void UserDataIngSession::removeFromRegistry(ogs_sbi_xact_t* xact)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    s_xactRegistry.erase(xact);
    s_asideXacts.erase(xact);
}

void UserDataIngSession::removeXact(ogs_sbi_xact_t* xact)
{
    if (!xact) return;
    removeFromRegistry(xact);
    ogs_sbi_xact_remove(xact);
    xact =nullptr;
}

void UserDataIngSession::removeXact(ogs_sbi_xact_t* xact, ogs_pool_id_t xact_id)
{
    if (!xact) return;
    removeFromRegistry(xact); // by address, the transaction is not read
    ogs_sbi_xact_t *live = ogs_sbi_xact_find_by_id(xact_id);
    if (live) ogs_sbi_xact_remove(live);
}

void UserDataIngSession::removeFromRegistry(const std::string &dist_session_id)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    s_distSessionIdRegistry.erase(dist_session_id);
}


std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> UserDataIngSession::getFromRegistry(ogs_sbi_xact_t* xact)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    auto it = s_xactRegistry.find(xact);
    if (it != s_xactRegistry.end()) {
        return it->second;
    }
    return nullptr;
}

std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> UserDataIngSession::getFromRegistry(const std::string &dist_session_id)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    auto it = s_distSessionIdRegistry.find(dist_session_id);
    if (it != s_distSessionIdRegistry.end()) {
        return it->second;
    }
    return nullptr;
}

void UserDataIngSession::changeDistSessionState(void *data)
{
    const char *id = reinterpret_cast<const char*>(data);
    std::string user_data_ing_session_id(id);
    ogs_debug("changeDistSessionState(\"%s\")", user_data_ing_session_id.c_str());
    try {
        std::shared_ptr<UserDataIngSession> user_data_ing_sess = find(user_data_ing_session_id);

        /* The tick that releases the Ingest Session at the end of its schedule has no Distribution Session to move. */
        if (user_data_ing_sess->m_expiryArmed) {
            user_data_ing_sess->expire();
            return;
        }
        user_data_ing_sess->_changeDistSessionState();
        user_data_ing_sess->configureUserServiceAnnouncementBundler();
    }  catch (const std::out_of_range &e) {
        ogs_error("%s", std::format("MBS User Data Ingest Session [{}] does not exist.", user_data_ing_session_id).c_str());
    }
}

void UserDataIngSession::_changeDistSessionState()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    /* The schedule has come to its end when it has no transition left and the Ingest Session has a last active period, which is when the Ingest Session is
       released, and the Distribution Sessions that are ACTIVE then are DEACTIVATING until it is. */
    const bool schedule_ended = m_activePeriods &&
                                expiry::due(m_activePeriods->nextTransition().first.has_value(), m_activePeriods->expiryTime());
    for (auto &[dist_sess_id, context_data] : m_distributionSessionInfos) {
        /* The entity that is held INACTIVE moves to the state of the schedule when the MBSTF has created its replica, and not before.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
        if (context_data->entityHeld) continue;
        /* A Distribution Session that was released after a severe error is established again once the schedule asks for it, which is the next active
           period, as the hold lasts until the schedule has left ACTIVE. While it is being released or established, the schedule has nothing to move.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
        if (context_data->release.active()) {
            if (context_data->release.released() && !context_data->markForDeletion &&
                    sessionrelease::wantsEstablishment(wantedDistSessionState(context_data, context_data->info->getMbsDistSessState()).getValue())) {
                context_data->release.establish(*releasePeers(context_data));
            }
            continue;
        }
        if (!context_data->mbstfDistSessionId.empty()) { // Only deal with established MBSTF DistSessions
            const DistSessionState want_dist_sess_state = wantedDistSessionState(context_data, context_data->info->getMbsDistSessState());
            if (want_dist_sess_state != context_data->last_requested_state) {
                std::shared_ptr<UserDataIngDistSessId> ids_ptr(new UserDataIngDistSessId{m_UserDataIngSessionId, dist_sess_id});

                context_data->stateUpdate = true;
                std::shared_ptr<DistSessionState> want_state_ptr(new DistSessionState(want_dist_sess_state));
                /* An ACTIVE Distribution Session at the end of the schedule is DEACTIVATING, not INACTIVE, while the deactivation goes on: the announcement is
                   withdrawn (step 4a), the MB-SMF is told that it is not active and the MBSTF is deactivated (step 4b, the PATCH below, which carries the state
                   of the schedule), and the release of the Ingest Session follows (steps 4c and 4d).
                   Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
                const bool deactivating = expiry::deactivatesAtEnd(schedule_ended, state_value(context_data->info->getMbsDistSessState()) == DistSessionState::VAL_ACTIVE);
                if (deactivating) *want_state_ptr = severeerror::STATE_ON_SEVERE_ERROR;
                context_data->info->setMbsDistSessState(want_state_ptr);
                context_data->distributionSessionInfo->setDistSessionState(want_state_ptr);
                if (deactivating) stopAdvertisingAfterSevereError();
                sendMbsmfActivityStatus(ids_ptr);
                sendNotificationsEvent(ids_ptr);

                if (context_data->needsUpdate || want_dist_sess_state != context_data->last_reported_state) {
                    SessionIdContainer session_id{context_data->mbstfDistSessionId, ids_ptr};
                    nmbstfDiscoverAndSend(ids_ptr, Nmb2Build::buildNmb2DistSessionPatch, nullptr, &session_id);
                }
            }
        }
    }
    startTimer();
}

DistSessionState UserDataIngSession::stateAtMbstfCreate(const std::shared_ptr<ContextData> &context_data)
{
    const DistSessionState wanted = wantedDistSessionState(context_data, context_data->info->getMbsDistSessState());
    DistSessionState created;
    /* The replica of a Distribution Session that an Application Provider provisioned is created INACTIVE, and moved to the state of the schedule afterwards.
     * Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    created = replicastate::atCreate(wanted.getValue(), !isUserServiceAnnouncementChannel(context_data->distSessionInfoKey));
    return created;
}

void UserDataIngSession::moveReplicasToSchedule()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    bool moved_entities = false;
    for (auto &[dist_sess_id, context_data] : m_distributionSessionInfos) {
        /* A replica that was created INACTIVE is moved to the state of the schedule once the MBSTF has answered the creation, as a replica that is ESTABLISHED again is.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
        if (!context_data || !context_data->info || context_data->release.active() || context_data->mbstfCreateFailed || context_data->mbstfDistSessionId.empty()) continue;
        const DistSessionState want = wantedDistSessionState(context_data, context_data->info->getMbsDistSessState());
        std::shared_ptr<UserDataIngDistSessId> ids_ptr(new UserDataIngDistSessId{m_UserDataIngSessionId, dist_sess_id});
        if (context_data->entityHeld) {
            /* The entity was held INACTIVE until now, so the MBSTF has created the replica: it takes the state of the schedule, the MB-SMF is given its activity
               status and the subscribers are told, before the replica is moved to the same state.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            class EntityPeers : public entitystate::Peers {
            public:
                EntityPeers(UserDataIngSession &ing_session, const std::shared_ptr<ContextData> &context, const std::shared_ptr<UserDataIngDistSessId> &ids)
                    :m_ingSession(ing_session), m_context(context), m_ids(ids) {}
                void store(entitystate::State state) override
                {
                    std::shared_ptr<DistSessionState> stored(new DistSessionState());
                    *stored = state;
                    m_context->info->setMbsDistSessState(stored);
                    m_context->distributionSessionInfo->setDistSessionState(stored);
                }
                void activityAtMbsmf(entitystate::State) override { m_ingSession.sendMbsmfActivityStatus(m_ids); }
                void notifySubscribers(entitystate::State) override { m_ingSession.sendNotificationsEvent(m_ids); }
            private:
                UserDataIngSession &m_ingSession;
                std::shared_ptr<ContextData> m_context;
                std::shared_ptr<UserDataIngDistSessId> m_ids;
            } peers(*this, context_data, ids_ptr);
            entitystate::State entity_state = state_value(context_data->info->getMbsDistSessState());
            if (entitystate::moveToSchedule(context_data->entityHeld, entity_state, want.getValue(), true, false, false, peers)) moved_entities = true;
        }
        /* The replica has been created: the parameters of the object repair that the clients are announced are the baseline of the descriptions that follow. */
        refreshAssociatedProcedureDescription(context_data);
        if (!replicastate::needsMove(want.getValue(), context_data->last_requested_state.getValue())) continue;
        context_data->stateUpdate = true;
        SessionIdContainer session_id{context_data->mbstfDistSessionId, ids_ptr};
        nmbstfDiscoverAndSend(ids_ptr, Nmb2Build::buildNmb2DistSessionPatch, nullptr, &session_id);
    }
    /* An entity that is ESTABLISHED or ACTIVE now is advertised, which the announcement of the user service takes up.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    if (moved_entities) configureUserServiceAnnouncementBundler();
}

void UserDataIngSession::deactivateOnSevereError(const std::shared_ptr<ContextData> &context_data)
{
    /* The Distribution Session of the announcement channel is kept ACTIVE by the channel's own worker and is not one an Application Provider provisioned,
       and a Distribution Session the MBSTF has no identifier for yet has nothing to deactivate. Both are left to the way a failure was handled before. */
    if (!context_data || !context_data->distributionSessionInfo || !context_data->info ||
        isUserServiceAnnouncementChannel(context_data->distSessionInfoKey) || context_data->mbstfDistSessionId.empty()) {
        return;
    }

    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    std::shared_ptr<UserDataIngDistSessId> ids_ptr(new UserDataIngDistSessId{m_UserDataIngSessionId, context_data->distSessionInfoKey});

    /* The error is severe, so the MBS Distribution Session transitions to DEACTIVATING; the hold keeps the schedule from putting it back to ACTIVE, and its
       state as reported by the MBSTF is DEACTIVATING, as when the MBSTF reports the end of ingest.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    context_data->severeErrorHold = true;
    std::shared_ptr<DistSessionState> deactivating(new DistSessionState());
    *deactivating = severeerror::STATE_ON_SEVERE_ERROR;
    context_data->info->setMbsDistSessState(deactivating);
    context_data->distributionSessionInfo->setDistSessionState(deactivating);
    context_data->last_reported_state = DistSessionState::VAL_DEACTIVATING;
    context_data->stateUpdate = true;

    /* Step 4a, the announcement goes first, as in the life-cycle. Step 4b follows.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    stopAdvertisingAfterSevereError();

    /* The MB-SMF is told that the Distribution Session is not active, as at the end of an active period. DEACTIVATING reports INACTIVE. */
    if (context_data->MBSSession) sendMbsmfActivityStatus(ids_ptr);

    /* Step 4b: the deactivation to the MBSTF, a PATCH of the state whose value the hold turns into INACTIVE (Nmb2Build::buildNmb2DistSessionPatch()).
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    SessionIdContainer session_id{context_data->mbstfDistSessionId, ids_ptr};
    if (!nmbstfDiscoverAndSend(ids_ptr, Nmb2Build::buildNmb2DistSessionPatch, nullptr, &session_id)) {
        ogs_error("The deactivation of MBS Distribution Session %s of Ingest Session %s could not be sent to the MBSTF",
                  context_data->distSessionInfoKey.c_str(), m_UserDataIngSessionId.c_str());
    }

    /* Steps 4c and 4d: the release in the MBSTF and at the MB-SMF, once the MBSTF has dealt with the deactivation. The Distribution Session stays
       DEACTIVATING until both are done, which they are whatever the peers answer (an answer, a refusal or a timeout each ends a step), and it is then
       INACTIVE and established again at the next active period. The TMGI of a broadcast MBS Session stays allocated.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    bool has_tmgi = false;
    const auto &mbs_session_id = context_data->info->getMbsSessionId();
    if (mbs_session_id && mbs_session_id.value() && mbs_session_id.value()->getTmgi()) has_tmgi = true;
    context_data->release.deactivationIssued(*releasePeers(context_data), has_tmgi);
}

std::unique_ptr<sessionrelease::Peers> UserDataIngSession::releasePeers(const std::shared_ptr<ContextData> &context_data)
{
    class ContextPeers : public sessionrelease::Peers {
    public:
        ContextPeers(UserDataIngSession &ing_session, const std::shared_ptr<ContextData> &context_data)
            :m_ingSession(ing_session), m_ctx(context_data) {}

        bool mbstfRequestInFlight() override
        {
            return UserDataIngSession::hasMbstfRequestInFlight(m_ingSession.m_UserDataIngSessionId, m_ctx->distSessionInfoKey);
        }

        bool releaseInMbstf() override
        {
            /* Step 4c: the Distribution Session is released at the MBSTF by its identifier, the one registered for it. None registered, none to release.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            return m_ingSession.sendMbstfDelRequests(m_ctx->distSessionInfoKey) > 0;
        }

        bool releaseAtMbsmf() override
        {
            /* Step 4d: the resources at the MB-SMF are released, the TMGI is not de-allocated as it is a step of its own.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            if (!m_ctx->MBSSession || !m_ctx->MBSSession->mbsmfMBSSession()) return false;
            m_ctx->MBSSession->deleteSessionFor(UserDataIngDistSessId(m_ctx->ingSessionId, m_ctx->distSessionInfoKey), false);
            return true;
        }

        void released() override
        {
            const std::string old_mbstf_id(m_ctx->mbstfDistSessionId);
            if (!old_mbstf_id.empty()) removeFromRegistry(old_mbstf_id);

            /* Neither peer holds anything for it now. What was learned from them is dropped, and the MB-SMF is not told anything more about it. The
               MBSF keeps the Distribution Session as the Application Provider provisioned it. */
            m_ctx->MBSSession.reset();
            m_ctx->tmgi = nullptr;
            m_ctx->MBSSessionStatus = MBSSessionState::DELETED;
            m_ctx->MBSTFDistSessionDeleted = true;
            m_ctx->mbstfDistSessionId.clear();
            m_ctx->receivedMBSTFResponse = false;
            m_ctx->receivedMBSTFPatchResponse = false;
            m_ctx->mbstfCreateFailed = false;
            m_ctx->distSession = nullptr;
            m_ctx->request = nullptr;
            m_ctx->needsUpdate = false;
            m_ctx->stateUpdate = false;
            m_ctx->last_requested_state = DistSessionState::VAL_INACTIVE;
            m_ctx->last_reported_state = DistSessionState::VAL_INACTIVE;

            /* As a result of the release of the resources the MBS Distribution Session is INACTIVE.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            std::shared_ptr<DistSessionState> inactive(new DistSessionState());
            *inactive = severeerror::STATE_ONCE_DEACTIVATION_ISSUED;
            m_ctx->info->setMbsDistSessState(inactive);
            m_ctx->distributionSessionInfo->setDistSessionState(inactive);
        }

        bool createAtMbsmf(bool keep_tmgi) override
        {
            /* Step 2a again at the next active period: the resources are reserved at the MB-SMF, under the TMGI that was kept.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            m_ctx->MBSSessionStatus = MBSSessionState::NO;
            m_ctx->MBSTFDistSessionDeleted = false;
            m_ctx->mbsmfProblemCause = std::nullopt;
            m_ctx->mbsmfProblemDetailJson = std::nullopt;
            /* The Distribution Session takes the state the schedule gives (ESTABLISHED shortly before the active period, as when it was provisioned), which
               is also what the MB-SMF is told of its activity and the MBSTF of its state. It is not announced until it is established. */
            m_ctx->entityHeld = false;
            std::shared_ptr<DistSessionState> wanted(new DistSessionState(m_ingSession.wantedDistSessionState(m_ctx, m_ctx->info->getMbsDistSessState())));
            m_ctx->info->setMbsDistSessState(wanted);
            m_ctx->distributionSessionInfo->setDistSessionState(wanted);
            if (keep_tmgi) {
                /* The TMGI allocated to the MBS Session identifies it again, instead of a new one being asked for. The MBSF holds it in the mbsSessionId. */
                const auto &session_id = m_ctx->info->getMbsSessionId();
                if (session_id && session_id.value() && session_id.value()->getTmgi()) m_ctx->afSuppliedTmgi = session_id.value()->getTmgi().value();
            }
            return m_ingSession.createMbsSession(m_ctx);
        }

        bool createInMbstf() override
        {
            /* Step 2b again: the Distribution Session is established in the MBSTF once the resources are reserved.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            m_ingSession.sendLocalEvent(MBSF_LOCAL_SEND_MBSTF_REQ_BUILD, new UserDataIngDistSessId(m_ctx->ingSessionId, m_ctx->distSessionInfoKey));
            return true;
        }

        void established() override
        {
            /* Advertised again, and moved on to the state of the schedule if the active period began while it was being established. */
            m_ingSession._changeDistSessionState();
            m_ingSession.configureUserServiceAnnouncementBundler();
        }

        void establishmentFailed() override
        {
            std::shared_ptr<DistSessionState> inactive(new DistSessionState());
            *inactive = severeerror::STATE_ONCE_DEACTIVATION_ISSUED;
            m_ctx->info->setMbsDistSessState(inactive);
            m_ctx->distributionSessionInfo->setDistSessionState(inactive);
            ogs_error("The MBS Distribution Session %s of Ingest Session %s could not be established again, it stays INACTIVE until the schedule asks for it again",
                      m_ctx->distSessionInfoKey.c_str(), m_ctx->ingSessionId.c_str());
        }

    private:
        UserDataIngSession &m_ingSession;
        std::shared_ptr<ContextData> m_ctx;
    };

    return std::make_unique<ContextPeers>(*this, context_data);
}

void UserDataIngSession::queueReleaseProgress(const std::shared_ptr<ContextData> &context_data)
{
    if (!context_data || !context_data->release.releasing()) return;
    sendLocalEvent(MBSF_LOCAL_PROGRESS_RELEASE, new UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey));
}

void UserDataIngSession::releaseMbstfEnded(const std::shared_ptr<ContextData> &context_data)
{
    if (!context_data) return;
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    context_data->release.mbstfReleaseEnded(*releasePeers(context_data));
}

void UserDataIngSession::mbsSessionReleased(const std::shared_ptr<ContextData> &context_data)
{
    if (!context_data) return;
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    context_data->release.mbsSessionReleased(*releasePeers(context_data));
    /* The Application Provider removed it while it was being released: the usual removal takes over. */
    if (context_data->release.released() && context_data->markForDeletion) {
        removeDistributionSessionInfo(context_data->distSessionInfoKey);
        configureUserServiceAnnouncementBundler();
    }
}

bool UserDataIngSession::teardownRequested()
{
    std::lock_guard<decltype(m_deleteRequestsMutex)::element_type> lock(*m_deleteRequestsMutex);
    return m_removalRequested || !m_deleteRequests.empty();
}

void UserDataIngSession::reestablishMbsSessionResult(const std::shared_ptr<ContextData> &context_data, bool created)
{
    if (!context_data) return;
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    std::unique_ptr<sessionrelease::Peers> peers(releasePeers(context_data));
    if (created) {
        context_data->release.mbsSessionCreated(*peers);
        return;
    }
    context_data->release.mbsSessionCreateFailed(*peers);
    /* The MB-SMF reserved nothing, and the next attempt makes the MBS Session afresh. */
    context_data->MBSSession.reset();
    context_data->tmgi = nullptr;
    context_data->MBSSessionStatus = MBSSessionState::DELETED;
}

void UserDataIngSession::reestablishMbstfResult(const std::shared_ptr<ContextData> &context_data, bool created)
{
    if (!context_data) return;
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    std::unique_ptr<sessionrelease::Peers> peers(releasePeers(context_data));
    if (created) {
        context_data->release.mbstfCreated(*peers);
    } else {
        context_data->release.mbstfCreateFailed(*peers);
    }
}

void UserDataIngSession::stopAdvertisingAfterSevereError()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);

    /* The announcement given to the Application Provider and its MBS-5 URL exist while every Distribution Session is ESTABLISHED or ACTIVE, which the one
       that failed is no longer. */
    if (!checkIfAllMBSDistributionSessionsEstablishedOrActive()) {
        userServiceAnnouncement(nullptr);
        userServiceAnnouncementUrl(std::nullopt);
        std::lock_guard<decltype(m_carouselObjectMutex)::element_type> carousel_lock(*m_carouselObjectMutex);
        m_viaMbs5Url.reset();
    }

    /* The bundle served at MBS-5 and put on the announcement channel is rebuilt without the Distribution Session that failed, or withdrawn when no
       Distribution Session of this Ingest Session is left to advertise. A session that was never announced has no bundle and is not given one here. */
    if (!m_userServiceAnnBundle) return;
    bool others_advertised = false;
    for (const auto &[key, ctx] : m_distributionSessionInfos) {
        if (!ctx || !ctx->distributionSessionInfo) continue;
        if (severeerror::advertised(state_value(ctx->distributionSessionInfo->distSessionState()), ctx->advertisementWithheld())) {
            others_advertised = true;
            break;
        }
    }
    if (others_advertised) {
        m_userServiceAnnBundle->rebuildBundle();
    } else {
        userServiceAnnBundleAvailable(false);
    }
    const std::shared_ptr<UserServiceAnnChannel> &ann_channel = App::self().context()->userServiceAnnouncementChannel();
    if (ann_channel) ann_channel->notify();
}

void UserDataIngSession::handleUserDataIngSessionUpdate(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request)
{
    setMbstfsInDesiredState();
    updateContexts(stream_id, request);
    updateMbstfRemovedDistSession();
    startTimer();
}

void UserDataIngSession::updateContexts(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request)
{
    std::shared_ptr<ContextData> ctx_data = nullptr;
    std::shared_ptr<DistSessionState> dist_sess_state = nullptr;
    const MBSUserDataIngSession::MbsDisSessInfosType &dist_sess_infos = m_MBSUserDataIngSession->getMbsDisSessInfos();

    for(const auto &[key, sess_info]: dist_sess_infos) {
        if (sess_info.has_value())
        {
            std::shared_ptr<MBSDistributionSessionInfo> info = sess_info.value();
            if (info) {

                std::shared_ptr<DistributionSessionInfo> distribution_session_info = nullptr;

                std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);

                if (context_data) {
                    if (context_data->release.active()) {
                        /* Released, or being released or established: a change is not sent to peers that do not hold the Distribution Session, and the
                           establishment is made from the Distribution Session as it stands then. */
                        context_data->needsUpdate = false;
                        context_data->stateUpdate = false;
                        continue;
                    }
                    if (context_data->needsUpdate || context_data->stateUpdate) {

                        populate_mb_smf_mbs_session(context_data, context_data->MBSSession);
                        /* A content change made by the update being answered waits for both peers. The
                           MB-SMF is waited for only when a request went to it, or is queued; the MBSTF
                           always, since the PATCH event below reports when it sends nothing. */
                        if (context_data->needsUpdate && m_pendingUpdate && m_pendingUpdate->request &&
                            request && m_pendingUpdate->request.get() == request.get()) {
                            const std::string &key = context_data->distSessionInfoKey;
                            m_pendingUpdate->keys.insert(key);
                            m_pendingUpdate->awaitingMbstf.insert(key);
                            if (context_data->MBSSession && context_data->MBSSession->resultPending()) {
                                m_pendingUpdate->awaitingMbsmf.insert(key);
                            }
                        }
                        sendLocalEventPatch(context_data->distSessionInfoKey);
                    } else {
                        continue;
                    }

                } else /*if (context_data && context_data->MBSSessionStatus == MBSSessionState::NO)*/ {

                    std::optional<std::shared_ptr< MbsSessionId > > mbs_session_id = info->getMbsSessionId();
                    if (mbs_session_id.has_value()) {
                        std::shared_ptr<MbsSessionId > mbs_sess_id = *mbs_session_id;
                        std::optional<std::shared_ptr<Ssm> > ssm = mbs_sess_id->getSsm();
                        if (ssm.has_value()) {
                            std::shared_ptr<Ssm> ssm_val = ssm.value();
                            std::shared_ptr<IpAddr> dest_ip_addr = ssm_val->getDestIpAddr();
                            std::optional<std::string> dest_ipv4_addr = dest_ip_addr->getIpv4Addr();
                            std::optional<std::shared_ptr<Ipv6Addr>> dest_ipv6_addr = dest_ip_addr->getIpv6Addr();
                            std::shared_ptr<Ssm> ssm_data(new Ssm(*ssm_val));
                            static std::random_device rd;
                            static std::uniform_int_distribution<in_port_t> ud(32768, 65535);
                            in_port_t port = ud(rd);
                            uint64_t tsi = 0;
                            if (info->getDistrMethod()->getValue() == DistributionMethod::VAL_OBJECT) {
                                tsi = get_next_tsi();
                            }

                            if (dest_ipv4_addr.has_value() || dest_ipv6_addr.has_value()) {
                                distribution_session_info.reset(new DistributionSessionInfo(info));
                                ctx_data.reset(new ContextData{
                                        .ingSessionId = m_UserDataIngSessionId,
                                        .distSessionInfoKey = key,
                                        .distributionSessionInfo = distribution_session_info,
                                        .info = info,
                                        .ssm = ssm_data,
                                        .ssm_port = port,
                                        .request = request,
                                        .streamId = stream_id,
                                        .tsi = tsi,
                                        // See createMbsSession()'s comment: captured here (an
                                        // instance method, has "this") rather than looked up later.
                                        .userServType = mbsUserService() ? mbsUserService()->getMBSUserServiceType() : std::string{}
                                });
                                addToDistributionSessionInfos(key, ctx_data);
                                createMbsSession(ctx_data);

                            } else {
                                ogs_error("Unable to resolve SSM addresses");
                                continue;
                            }
                        } else {
                            /* A TMGI-only mbsSessionId, carrying no ssm, is accepted. TS29571_CommonData.yaml V18.12.0's
                               MbsSessionId is anyOf[required: [tmgi], required: [ssm]], permitting either alone, and
                               TS 29.580 V18.8.0 cl.5.3.2.2.2 requires no ssm for a session identified by tmgi. That is the
                               shape a genuine Broadcast session carries, SSM being a Multicast-only concept (TS 23.247).
                               There is then no AF-nominated transport address to build the Distribution Session from, so ssm
                               is left null in ContextData; createMbsSession() and populate_mbstf_up_traffic_flow_info()
                               (Nmb2Build.cc) both handle a null ssm by having this MBSF nominate its own addressing
                               (Context::broadcastDistribution*, TS 26.502 V18.6.0 cl.4.5.6 and Annex B.3.1) rather than
                               deriving one from an ssm a Broadcast session does not carry. */
                            std::optional<std::shared_ptr<Tmgi> > tmgi = mbs_sess_id->getTmgi();
                            if (tmgi.has_value()) {
                                static std::random_device rd;
                                static std::uniform_int_distribution<in_port_t> ud(32768, 65535);
                                in_port_t port = ud(rd);
                                uint64_t tsi = 0;
                                if (info->getDistrMethod()->getValue() == DistributionMethod::VAL_OBJECT) {
                                    tsi = get_next_tsi();
                                }

                                distribution_session_info.reset(new DistributionSessionInfo(info));
                                ctx_data.reset(new ContextData{
                                        .ingSessionId = m_UserDataIngSessionId,
                                        .distSessionInfoKey = key,
                                        .distributionSessionInfo = distribution_session_info,
                                        .info = info,
                                        .ssm = nullptr,
                                        .ssm_port = port,
                                        .request = request,
                                        .streamId = stream_id,
                                        .afSuppliedTmgi = tmgi.value(),
                                        .tsi = tsi,
                                        .userServType = mbsUserService() ? mbsUserService()->getMBSUserServiceType() : std::string{}
                                });
                                addToDistributionSessionInfos(key, ctx_data);
                                createMbsSession(ctx_data);
                            } else {
                                /* Neither tmgi nor ssm present: not permitted by
                                   TS29571_CommonData.yaml's MbsSessionId anyOf. Answer rather than
                                   fall through in silence: the POST handler delegates its response
                                   to this processing and returns, so falling through leaves the
                                   request with no response at all. */
                                ogs_error("MBS Distribution Session [%s] has an mbsSessionId with neither tmgi nor ssm", key.c_str());
                                Open5GSSBIStream stream(stream_id);
                                Open5GSSBIMessage message;
                                message.parseHeader(*request);
                                NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, 3, message,
                                                    App::self().mbsfAppMetadata(),
                                                    g_nmbsf_userdataingsession_api_metadata,
                                                    "mbsSessionId must contain a tmgi or an ssm",
                                                    "TS29571_CommonData.yaml's MbsSessionId requires one of tmgi or ssm.");
                                return;
                            }
                        }
                    } else {
                        /* An absent mbsSessionId is accepted. TS 29.580 V18.8.0 clause 5.3.2.2.2: “if no MBS session
                           identifier is provided, i.e. the "mbsSessionId" attribute is not present, the MBSF shall later
                           request TMGI allocation as part of the creation of the corresponding MBS session at the
                           MB-SMF”. No transport address is needed first: this branch's ssm stays null exactly as the
                           TMGI-only branch's does two cases above, routing through the same "empty MBSMFMBSSession, this
                           MBSF nominates its own Nmb9 address" path (createMbsSession(), Context::broadcastDistribution*).
                           createMbsSession()'s own request_tmgi condition below covers this case, and from here on nothing
                           distinguishes it from the TMGI-only one: MB-SMF allocates the TMGI, and UserDataIngSession::tmgi(),
                           the MB-SMF create-result callback, writes it into the response's mbsSessionId.tmgi as it already
                           does for that path. */
                        static std::random_device rd;
                        static std::uniform_int_distribution<in_port_t> ud(32768, 65535);
                        in_port_t port = ud(rd);
                        uint64_t tsi = 0;
                        if (info->getDistrMethod()->getValue() == DistributionMethod::VAL_OBJECT) {
                            tsi = get_next_tsi();
                        }

                        distribution_session_info.reset(new DistributionSessionInfo(info));
                        ctx_data.reset(new ContextData{
                                .ingSessionId = m_UserDataIngSessionId,
                                .distSessionInfoKey = key,
                                .distributionSessionInfo = distribution_session_info,
                                .info = info,
                                .ssm = nullptr,
                                .ssm_port = port,
                                .request = request,
                                .streamId = stream_id,
                                .tsi = tsi,
                                .userServType = mbsUserService() ? mbsUserService()->getMBSUserServiceType() : std::string{}
                        });
                        addToDistributionSessionInfos(key, ctx_data);
                        createMbsSession(ctx_data);
                    }
                }
            }
        }
    }
}


void UserDataIngSession::userServiceAnnChannelDistributionSessionInfo()
{
    std::shared_ptr<ContextData> ctx_data = nullptr;
    std::shared_ptr<DistSessionState> dist_sess_state = nullptr;
    const MBSUserDataIngSession::MbsDisSessInfosType &dist_sess_infos = m_MBSUserDataIngSession->getMbsDisSessInfos();

    for(const auto &[key, sess_info]: dist_sess_infos) {
        if (sess_info.has_value())
        {
            std::shared_ptr<MBSDistributionSessionInfo> info = sess_info.value();
            if (info) {

                std::shared_ptr<DistributionSessionInfo> distribution_session_info = nullptr;

                std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);

                if (context_data) {
                    if(!isMBSSessionCreated(key)) {
                        createMbsSession(context_data);
                    } else if(isMBSSessionCreated(key) && !hasMbstfResponded(key)) {
                        sendMbstfRequests();
                    } else if (context_data->needsUpdate || context_data->stateUpdate) {
                        populate_mb_smf_mbs_session(context_data, context_data->MBSSession);
                        sendLocalEventPatch(context_data->distSessionInfoKey);
                    } else {
                        continue;
                    }

                } else {

                    std::optional<std::shared_ptr< MbsSessionId > > mbs_session_id = info->getMbsSessionId();
                    if (mbs_session_id.has_value()) {
                        std::shared_ptr<MbsSessionId > mbs_sess_id = *mbs_session_id;
                        std::optional<std::shared_ptr<Ssm> > ssm = mbs_sess_id->getSsm();
                        if (ssm.has_value()) {
                            const std::shared_ptr<Ssm> &ssm_val = ssm.value();
                            const std::shared_ptr<IpAddr> &dest_ip_addr = ssm_val->getDestIpAddr();
                            const std::optional<std::string> &dest_ipv4_addr = dest_ip_addr->getIpv4Addr();
                            const std::optional<std::shared_ptr<Ipv6Addr>> &dest_ipv6_addr = dest_ip_addr->getIpv6Addr();
                            std::shared_ptr<Ssm> ssm_data(new Ssm(*ssm_val));
                            // The Service Announcement channel uses the configured ssmPort, not a freshly drawn random port.
                            // A new random port per session is correct for the regular per-content-session branch above, but
                            // the announcement channel has to be a single well-known channel a client can bootstrap from
                            // static configuration: mbsf.yaml's userServiceAnnouncement.ssmPort and the matching
                            // mbsf_client.announcement_channel in rt-mbs-client.conf. A random port here would leave MBSTF
                            // transmitting the FLUTE carousel on an unpredictable port while a client listening on the
                            // configured one silently discarded every packet. Context::userServiceAnnSsmPort() carries the
                            // configured value.
                            in_port_t port = static_cast<in_port_t>(App::self().context()->userServiceAnnSsmPort());
                            uint64_t tsi = 0;
                            if (info->getDistrMethod()->getValue() == DistributionMethod::VAL_OBJECT) {
                                tsi = 1;
                            }

                            if (dest_ipv4_addr.has_value() || dest_ipv6_addr.has_value()) {
                                distribution_session_info.reset(new DistributionSessionInfo(info));
                                ctx_data.reset(new ContextData{
                                        .ingSessionId = m_UserDataIngSessionId,
                                        .distSessionInfoKey = key,
                                        .distributionSessionInfo = distribution_session_info,
                                        .info = info,
                                        .ssm = ssm_data,
                                        .ssm_port = port,
                                        .request = nullptr,
                                        .streamId = 0,
                                        .tsi = tsi,
                                        // This is the built-in Service Announcement carousel
                                        // channel (see this method's name) -- MBS-4-MC Service
                                        // Announcement is inherently a broadcast delivery, always.
                                        .userServType = std::string("BROADCAST")
                                });
                                addToDistributionSessionInfos(key, ctx_data);
                                nmbstfDiscoverOnly(ctx_data);
                                createMbsSession(ctx_data);

                            } else {
                                ogs_error("Unable to resolve SSM addresses");
                                continue;
                            }
                        }
                    }
                }
            }
        }
    }
}

std::list<std::string> UserDataIngSession::getUserServiceAnnBundleFilesList() const
{
    if (m_userServiceAnnBundle) return m_userServiceAnnBundle->filesToServe();
    return {};
}

/** Take the NULL entries out of an update's mbsDisSessInfos, returning the keys that carried them.
 *
 * TS 29.580 V18.8.0 clause 5.3.2.4.2 makes a NULL map entry the way to delete one Distribution
 * Session: “if an existing MBS Distribution Session shall be deleted, the AF shall include the
 * corresponding map entry set to the value "NULL" within the "mbsDisSessInfos" attribute with the
 * map key set to its string-based map key provisioned during the request that initially created
 * the MBS Distribution Session.”
 *
 * The generated model cannot carry such an entry: its map item validator requires the members of
 * MBSDistributionSessionInfo, so a NULL is refused as a missing maxContBitRate before any of the
 * deletion handling downstream is reached. The model is generated from the OpenAPI document and is
 * not in this repository, so the entry is removed here instead, leaving the key absent.
 *
 * Absent is what the reconciliation in processUserDataIngSessionUpdate() already treats as removal,
 * so the deletion happens by the path that was already there and already tested, rather than a
 * second one. A request that nulls every entry is left with an empty map and refused on
 * cardinality, which is correct: clause 6.2.6.2 gives mbsDisSessInfos as M, 1..N, so the last
 * Distribution Session cannot be nulled away and a consumer wanting none deletes the Ingest
 * Session.
 */
static std::list<std::string> take_nulled_dist_sess_infos(CJson &update)
{
    std::list<std::string> nulled;

    if (!update.isObject()) return nulled;
    CJson infos(update.getObjectItemCaseSensitive("mbsDisSessInfos"));
    if (!infos.isObject()) return nulled;

    CJson kept(CJson::newObject());
    const std::size_t entries = infos.arraySize();
    for (std::size_t idx = 0; idx < entries; idx++) {
        /* Within arraySize() every index names a real member, so the entry carries the key even
           when its value is JSON null, which is the case this exists for. */
        CJson entry(infos.index(idx));
        const char *entry_key = entry.key();
        if (!entry_key) continue;
        if (entry.isNull()) {
            nulled.push_back(std::string(entry_key));
            continue;
        }
        kept.set(std::string(entry_key), entry);
    }

    if (!nulled.empty()) update.set("mbsDisSessInfos", std::move(kept));

    return nulled;
}

/* The string form of associatedSessionId, taken out of each Distribution Session of a request body.
 *
 * TS 29.571 V18.12.0 clause 5.9.4.21.1 makes AssociatedSessionId an anyOf of an Ssm and a string, and the
 * generated model builds only the Ssm. A string is therefore removed from the body before the model is built and
 * handed back by key. An entry that is not an object, or carries no string, is left as it is. */
static std::map<std::string, std::string> take_associated_session_id_strings(CJson &body)
{
    std::map<std::string, std::string> strings;

    if (!body.isObject()) return strings;
    CJson infos(body.getObjectItemCaseSensitive("mbsDisSessInfos"));
    if (!infos.isObject()) return strings;

    bool found = false;
    CJson kept(CJson::newObject());
    const std::size_t entries = infos.arraySize();
    for (std::size_t idx = 0; idx < entries; idx++) {
        CJson entry(infos.index(idx));
        const char *entry_key = entry.key();
        if (!entry_key) continue;
        if (entry.isObject()) {
            CJson assoc(entry.getObjectItemCaseSensitive("associatedSessionId"));
            if (assoc.isString()) {
                strings[std::string(entry_key)] = std::string(assoc.stringValue());
                found = true;
                CJson stripped(CJson::newObject());
                const std::size_t members = entry.arraySize();
                for (std::size_t m = 0; m < members; m++) {
                    CJson member(entry.index(m));
                    const char *member_key = member.key();
                    if (!member_key || std::string(member_key) == "associatedSessionId") continue;
                    stripped.set(std::string(member_key), member);
                }
                kept.set(std::string(entry_key), std::move(stripped));
                continue;
            }
        }
        kept.set(std::string(entry_key), entry);
    }

    if (found) body.set("mbsDisSessInfos", std::move(kept));

    return strings;
}

/* The attributes of an MBS User Data Ingest Session that only a response carries (TS 29.580 V18.8.0 table 6.2.6.2.2-1:
 * mbsUserServAnmt, mbsUserServiceAnmt and mbsUserServiceAnmtUrl "may be present only in an HTTP PUT/PATCH response", and the
 * failure and reduced service area information the MBSF reports). A request body that carries them, or the stored
 * representation a PATCH is merged into, has them taken out before the body is read as a request: they describe what
 * the MBSF made of the session, not what is asked of it. */
static void drop_requested_state(CJson &body)
{
    /* The attribute is for the response, so a request that carries it is read without it unless the operator accepts it.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
    if (App::self().context()->requestedDistSessStateMode == requestedstate::Mode::IGNORE) body = requestedstate::withoutRequestedState(body);
}

static void strip_response_only_attributes(CJson &body)
{
    static const char *const response_only[] = {"mbsUserServAnmt", "mbsUserServiceAnmt", "mbsUserServiceAnmtUrl",
                                                 "failedDistSessions", "redMbsServAreaInfo"};
    if (!body.isObject()) return;
    /* objRepairUri of the Distribution Sessions is only in responses too; it is not at the top level of the body but below mbsDisSessInfos. */
    objrepairuri::strip(body);

    bool found = false;
    for (const char *name : response_only) {
        if (!body.getObjectItemCaseSensitive(name).isNull()) found = true;
    }
    if (!found) return;

    CJson kept(CJson::newObject());
    const std::size_t members = body.arraySize();
    for (std::size_t idx = 0; idx < members; idx++) {
        CJson member(body.index(idx));
        const char *member_key = member.key();
        if (!member_key) continue;
        bool drop = false;
        for (const char *name : response_only) {
            if (std::string(member_key) == name) drop = true;
        }
        if (!drop) kept.set(std::string(member_key), member);
    }
    body = std::move(kept);
}

void UserDataIngSession::associatedSessionIdStrings(std::map<std::string, std::string> strings)
{
    std::lock_guard<std::recursive_mutex> lock(*m_distSessInfosMutex);
    m_assocIdStrings = std::move(strings);
}

void UserDataIngSession::reportIgnoredAssociatedSessionIdStrings(const std::map<std::string, std::string> &strings) const
{
    for (const auto &[key, value] : strings) {
        const std::optional<std::string> stored(associatedSessionIdString(key));
        if (!stored.has_value() || *stored != value) {
            ogs_warn("The Associated Session Id of Distribution Session [%s] is not changed by an update", key.c_str());
        }
    }
}

std::optional<std::string> UserDataIngSession::associatedSessionIdString(const std::string &key) const
{
    std::lock_guard<std::recursive_mutex> lock(*m_distSessInfosMutex);
    auto it = m_assocIdStrings.find(key);
    if (it == m_assocIdStrings.end()) return std::nullopt;
    return it->second;
}

/** What this API serves on the resource a request names.
 *
 * TS 29.580 V18.8.0 gives the MBS User Data Ingest Sessions collection GET and POST, clauses
 * 6.2.3.2.3.1 and 6.2.3.2.3.2, and the Individual MBS User Data Ingest Session GET, PUT, PATCH and
 * DELETE, clauses 6.2.3.3.3.1 to 6.2.3.3.3.4. OPTIONS is served on both.
 *
 * The two lists differ, so the Allow header has to be built from which resource was named rather
 * than fixed for the API.
 */
static std::string ing_session_allow_methods(const Open5GSSBIMessage &message)
{
    return message.resourceComponent(1)
        ? OGS_SBI_HTTP_METHOD_GET ", " OGS_SBI_HTTP_METHOD_PUT ", " OGS_SBI_HTTP_METHOD_PATCH ", "
          OGS_SBI_HTTP_METHOD_DELETE ", " OGS_SBI_HTTP_METHOD_OPTIONS
        : OGS_SBI_HTTP_METHOD_GET ", " OGS_SBI_HTTP_METHOD_POST ", " OGS_SBI_HTTP_METHOD_OPTIONS;
}

/** Apply an RFC 7396 JSON Merge Patch to a representation, in place.
 *
 * TS 29.580 V18.8.0 clause 6.2.2.2.2: “JSON object used in the HTTP PATCH request shall be encoded
 * according to "JSON Merge Patch" and shall be signalled by the content type
 * "application/merge-patch+json", as defined in IETF RFC 7396 [22].”
 *
 * Merging into the stored representation is what keeps a patch to one attribute from disturbing
 * the rest: everything the patch does not name is already there and stays. An object member is
 * merged recursively, as RFC 7396 requires, so naming one attribute inside one Distribution
 * Session changes that attribute alone and not the entry around it.
 *
 * A member whose value is null is set rather than removed. RFC 7396 removes it, but removal of a
 * map element is what the MBSPatchEnh feature adds: where it was negotiated the caller takes the nulled
 * Distribution Session entries out of the merged result and deletes those sessions, and where it was not
 * the type check of the patch has already refused the null, which is the answer a consumer should get for
 * asking for a capability that was not agreed.
 */
static void apply_merge_patch(CJson &target, const CJson &patch)
{
    if (!patch.isObject() || !target.isObject()) return;

    const std::size_t members = patch.arraySize();
    for (std::size_t idx = 0; idx < members; idx++) {
        CJson member(patch.index(idx));
        const char *member_key = member.key();
        if (!member_key) continue;
        const std::string key(member_key);

        CJson existing(target.getObjectItemCaseSensitive(key));
        if (member.isObject() && existing.isObject()) {
            apply_merge_patch(existing, member);
        } else {
            target.set(key, member);
        }
    }
}

void UserDataIngSession::processUserDataIngSessionUpdate(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request, CJson &json,
                                                           const std::list<std::string> &nulled_dist_sess_keys)
{
    std::shared_ptr< DistSessionState > dist_sess_state = nullptr;

    /* The Associated Session Id of a Distribution Session is given when its MBS Session is created and is not updated
       with it: a string in an update is taken out of the body, and one that differs from the stored one is reported. */
    reportIgnoredAssociatedSessionIdStrings(take_associated_session_id_strings(json));
    std::shared_ptr<MBSUserDataIngSession> mbs_user_data_ing_session(new MBSUserDataIngSession(json, true));
    /* The generated model cannot itself carry a NULL mbsDisSessInfos entry (see
       take_nulled_dist_sess_infos()), so the caller pulled each one out of the JSON before this
       model was built and hands the keys back here. Re-inserting them as an explicit empty
       optional (into update_dist_sess_infos below) puts it back into the shape the reconciliation logic
       is written against: a key present with no value is a deletion request, exactly as TS 29.580
       V18.8.0 clause 5.3.2.4.2 defines it. */
    const ActPeriodsType &act_periods = mbs_user_data_ing_session->getActPeriods();
    const ActPeriodsType &current_act_periods = m_MBSUserDataIngSession->getActPeriods();

    const ActPeriodsRepRuleType &act_periods_rep_rule = mbs_user_data_ing_session->getActPeriodsRepRule();


    auto app_context = App::self().context();
    const MBSUserDataIngSession::MbsDisSessInfosType &current_dist_sess_infos = m_MBSUserDataIngSession->getMbsDisSessInfos();
    MBSUserDataIngSession::MbsDisSessInfosType update_dist_sess_infos = mbs_user_data_ing_session->getMbsDisSessInfos();
    /* The nulled keys go into this copy of the map, not into the model: the generated addMbsDisSessInfos() refuses an
       item that holds no value, so putting them into the model left no deletion request here and a Distribution
       Session named null in an update was kept. */
    for (const auto &nulled_key : nulled_dist_sess_keys) {
        update_dist_sess_infos.insert(std::make_pair(nulled_key, MBSUserDataIngSession::MbsDisSessInfosItemType()));
    }
    /* Iterated over a snapshot of the keys, not over the live map. The body calls
       removeMbsDisSessInfos(), which erases from the very map current_dist_sess_infos refers to,
       and advancing a range-for past an erased node is undefined. It behaved as a step backwards:
       with two stored sessions and an update naming one, the loop visited the kept session, then
       the removed one, then the kept session again. By the second visit its key had already been
       erased from update_dist_sess_infos by the first, so nothing matched, and the session the
       update asked to keep was deleted along with the one it asked to remove. */
    std::list<std::string> stored_keys;
    for (const auto &stored : current_dist_sess_infos) stored_keys.push_back(stored.first);

    /* Two passes: validate every requested change first, mutating nothing; only once every
       change in the request has been checked -- every update against its immutable fields, every
       deletion against an existing match, every addition against MBS Session Id uniqueness, and
       the resulting Distribution Session count against TS 29.580 V18.8.0 table 6.2.6.2.2-1's
       mbsDisSessInfos row (M, cardinality 1..N) -- are the changes actually applied. A request
       that fails any one check is rejected with the stored session completely untouched, rather
       than a session left in whatever state the earlier, already-applied part of a rejected
       request happened to leave it in. */
    struct PlannedChange {
        std::string key;
        std::shared_ptr<ContextData> context_data;                     // null only for a planned addition
        std::shared_ptr<MBSDistributionSessionInfo> stored_info;        // null for a planned addition
        std::shared_ptr<MBSDistributionSessionInfo> update_info;        // null for a planned deletion
        bool is_delete;
        bool content_changed;
        std::optional<std::shared_ptr<DistSessionState>> orig_update_state;
    };
    std::list<PlannedChange> plan;

    // ---- Phase 1: validate. ----
    for (const auto &key : stored_keys) {
        auto stored_it = current_dist_sess_infos.find(key);
        if (stored_it == current_dist_sess_infos.end()) continue;
        const auto &sess_info = stored_it->second;
        if (!sess_info.has_value() || !sess_info.value()) {
            // Defensive: a stored entry with no value should not occur, but is cleaned up
            // regardless of what this update asks for, matching pre-existing behaviour.
            plan.push_back(PlannedChange{key, getDistributionSessionInfoData(key), nullptr, nullptr, true, false, std::nullopt});
            continue;
        }
        const std::shared_ptr<MBSDistributionSessionInfo> &info = sess_info.value();
        std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
        ogs_assert(context_data);

        for (const auto &[key_in_update, sess_info_update]: update_dist_sess_infos) {
            if (key == key_in_update) {
                if (sess_info_update.has_value() && sess_info_update.value()) {
                    // validate update
                    std::shared_ptr<MBSDistributionSessionInfo> update_info = sess_info_update.value();

                    // TS 29.580 V18.8.0 clause 5.3.2.4.2 names mbsSessionId, mbsDistSessionId and
                    // locationDependent as "attributes, which shall never be updated after being
                    // provisioned" (the attribute names are omitted from the quotation: the
                    // specification writes each inside its own quotation marks, which cannot be
                    // nested in a quoted sentence).
                    //
                    // An update touching any of those three is rejected rather than silently restored from the stored
                    // value: restoring honours the clause in substance, but answers 200 or 204, leaving a client no
                    // way to learn its change was discarded. This matches how the structurally identical obligation on
                    // the sibling MBSUserService resource is enforced, TS 29.580 clause 5.2.2.4.2, "Only the 'servType'
                    // attribute shall not be updated", which UserService::update() rejects outright.
                    //
                    // Only a value the request carries can change one of them. mbsDistSessionId is assigned by the
                    // MBSF and, per TS 29.580 V18.8.0 Table 6.2.6.2.3-1, “This attribute shall only be present in the response to an MBS User Data Ingest Session creation request or a subsequent MBS User Data Ingest Session update/modification request.”
                    // A TMGI the MB-SMF allocated is likewise added to mbsSessionId by the MBSF (NOTE 1 of the same
                    // table). A request that leaves either out, as a conformant AF does, has changed nothing.
                    {
                        const auto &new_dist_sess_id = update_info->getMbsDistSessionId();
                        const auto &old_dist_sess_id = info->getMbsDistSessionId();
                        if (new_dist_sess_id.has_value() && new_dist_sess_id != old_dist_sess_id) {
                            throw ModelException("mbsDistSessionId cannot be changed once provisioned",
                                    "MBSDistributionSessionInfo", "mbsDistSessionId",
                                    fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
                        }
                    }
                    {
                        const auto &new_mbs_sess_id = update_info->getMbsSessionId();
                        const auto &old_mbs_sess_id = info->getMbsSessionId();
                        bool mbs_sess_id_differs = false;
                        if (new_mbs_sess_id.has_value() && new_mbs_sess_id.value()) {
                            const auto &req = *new_mbs_sess_id.value();
                            const MbsSessionId *stored = (old_mbs_sess_id.has_value() && old_mbs_sess_id.value()) ?
                                                         old_mbs_sess_id.value().get() : nullptr;
                            // Each part the request supplies must match the stored part.
                            auto part_differs = [](const auto &req_part, const auto *stored_part) {
                                if (!req_part.has_value() || !req_part.value()) return false;
                                return !stored_part || !stored_part->has_value() || !stored_part->value() ||
                                       *req_part.value() != *stored_part->value();
                            };
                            mbs_sess_id_differs = !stored ||
                                    part_differs(req.getTmgi(), &stored->getTmgi()) ||
                                    part_differs(req.getSsm(), &stored->getSsm()) ||
                                    (req.getNid().has_value() && req.getNid() != stored->getNid());
                        }
                        if (mbs_sess_id_differs) {
                            throw ModelException("mbsSessionId cannot be changed once provisioned",
                                    "MBSDistributionSessionInfo", "mbsSessionId",
                                    fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
                        }
                    }
                    {
                        const auto &new_location_dependent = update_info->getLocationDependent();
                        const auto &old_location_dependent = info->getLocationDependent();
                        if (new_location_dependent != old_location_dependent) {
                            throw ModelException("locationDependent cannot be changed once provisioned",
                                    "MBSDistributionSessionInfo", "locationDependent",
                                    fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
                        }
                    }

                    // The three are now confirmed unchanged; restore them from the stored value
                    // regardless (defends against e.g. an mbsSessionId whose has_value() and
                    // operator== both agree but some other field the model doesn't compare
                    // differs) before the content_changed comparison below.
                    update_info->setMbsDistSessionId(info->getMbsDistSessionId());
                    update_info->setMbsSessionId(info->getMbsSessionId());
                    update_info->setLocationDependent(info->getLocationDependent());
                    /* The MBSTF's addresses are in the stored Distribution Session and are in no request, so an update read from one never has them. */
                    ingestaddr::keepMbStfAddresses(update_info, info);

                    // The comparison normalises mbsDistSessState out first, so a PUT that changes only the state is
                    // classified as a stateUpdate rather than a needsUpdate. mbsDistSessState is part of
                    // MBSDistributionSessionInfo::operator!=, and activate/deactivate is the common case since this
                    // API has no separate state-only endpoint, so comparing unnormalised would send every one of them
                    // down the needsUpdate branch, rebuilding and PATCHing the entire MBSTF distribution session
                    // instead of using the lightweight state-only path built for it (setDistSessionState() and
                    // buildNmb2DistSessionPatch()'s distSessionState branch). A change to anything else still counts
                    // as needsUpdate whether or not the state changed too: that path's rebuilt DistSession carries
                    // the new state with it.
                    const auto orig_update_state = update_info->getMbsDistSessState();
                    update_info->setMbsDistSessState(info->getMbsDistSessState());
                    bool content_changed = (*update_info != *info);
                    update_info->setMbsDistSessState(orig_update_state);

                    plan.push_back(PlannedChange{key, context_data, info, update_info, false, content_changed, orig_update_state});
                } else {
                    // entry is NULL (re-inserted above from nulled_dist_sess_keys): delete existing match
                    plan.push_back(PlannedChange{key, context_data, info, nullptr, true, false, std::nullopt});
                }
                // we matched the key and decided what to do with it; remove from the update so the
                // addition pass below, and TS 29.580 V18.8.0 clause 5.3.2.4.2's "not mentioned"
                // case, only ever see keys that did not match an existing stored session.
                const std::string erased_key(key_in_update);
                update_dist_sess_infos.erase(erased_key);
                break;
            }
        }
        // A stored key matched by neither an update nor an explicit NULL entry is simply not
        // mentioned in this update and is left untouched: it is in neither `plan` above, so phase
        // 2 below never calls removeMbsDisSessInfos()/updateMBSDistributionSessionInfo() on it.
    }

    // What is left in update_dist_sess_infos are new entries, except for a NULL entry (re-inserted
    // above from nulled_dist_sess_keys) whose key matched no stored session at all: deleting a
    // Distribution Session that does not exist is a no-op, not an addition, and is not planned as
    // either.
    //
    // Validate MBS Session Id uniqueness for the genuine additions, including against each other,
    // before planning any of them.
    std::list<UniqueMbsSessionId> reserved_mbs_session_ids;
    /* Those of them that the flagged Distribution Sessions added by this update hold: a multiplex shares one */
    std::map<UniqueMbsSessionId, std::string> reserved_multiplexed_ids;
    for (const auto &[key_in_update, sess_info_update]: update_dist_sess_infos) {
        if (!sess_info_update.has_value() || !sess_info_update.value()) {
            ogs_debug("Distribution Session [%s] is set to NULL in this update but does not exist; ignored",
                      key_in_update.c_str());
            continue;
        }
        const auto &mbs_session_id = sess_info_update.value()->getMbsSessionId();
        if (mbs_session_id) {
            const auto &mbs_svc_area = sess_info_update.value()->getTgtServAreas();
            const auto &ext_mbs_svc_area = sess_info_update.value()->getExtTgtServAreas();
            UniqueMbsSessionId cmp_mbs_session_id(!!mbs_session_id.value()->getSsm(), mbs_session_id.value(),
                                    mbs_svc_area?mbs_svc_area.value():std::shared_ptr<MbsServiceArea>(),
                                    ext_mbs_svc_area?ext_mbs_svc_area.value():std::shared_ptr<ExternalMbsServiceArea>());
            /* A flagged Distribution Session may take the identifier of another flagged one of this Ingest Session,
               stored or added by this same update, with the same target service areas (the identifier carries them):
               TS 29.580 V18.8.0 table 6.2.6.2.4-1, multiplexedServFlag. */
            bool shares_multiplex = false;
            bool multiplex_differs = false;
            if (multiplexed(sess_info_update.value())) {
                const std::string update_signature = multiplex_signature(sess_info_update.value());
                const auto reserved_it = reserved_multiplexed_ids.find(cmp_mbs_session_id);
                if (reserved_it != reserved_multiplexed_ids.end()) {
                    shares_multiplex = reserved_it->second == update_signature;
                    multiplex_differs = !shares_multiplex;
                }
                if (!shares_multiplex && !multiplex_differs) {
                    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> held_lock(*m_distSessInfosMutex);
                    for (const auto &held : m_distributionSessionInfos) {
                        if (held.second && held.second->info && multiplexed(held.second->info) &&
                                held.second->distributionSessionInfo &&
                                held.second->distributionSessionInfo->getUniqueMbsSessionId() == cmp_mbs_session_id) {
                            shares_multiplex = multiplex_signature(held.second->info) == update_signature;
                            multiplex_differs = !shares_multiplex;
                            break;
                        }
                    }
                }
            }
            if (multiplex_differs) {
                throw ModelException(std::string("an MBS Distribution Session of a multiplex that names the mbsSessionId of another has to have ") +
                                     multiplex_must_share(), "MBSUserDataIngestSession",
                                     std::format("mbsDisSessInfos.{}.mbsSessionId", key_in_update),
                                     ProblemCause::MANDATORY_IE_INCORRECT);
            }
            if (!shares_multiplex && (app_context->haveMbsSessionId(cmp_mbs_session_id) ||
                    std::find(reserved_mbs_session_ids.begin(), reserved_mbs_session_ids.end(), cmp_mbs_session_id)
                            != reserved_mbs_session_ids.end())) {
                ogs_error("UserDataIngSession update adds already allocated MBS Session Id");
                /* Thrown, not answered here: this function returns to a caller that then answered 200
                   on the same stream. Still in validation, so nothing has changed yet. The cause
                   follows the create path: MBS_DIST_SESSION_ALREADY_CREATED only under
                   MBSErrorHandling, the applicability TS 29.580 V18.8.0 table 6.2.7.3-1 gives it. */
                throw ModelException("adds an MBS Session Id that is already allocated", "MBSUserDataIngestSession",
                                     std::format("mbsDisSessInfos.{}.mbsSessionId", key_in_update),
                                     mbsErrorHandlingNegotiated() ? MBSProblemCause::MBS_DIST_SESSION_ALREADY_CREATED
                                                                  : ProblemCause::MANDATORY_IE_INCORRECT);
            }
            reserved_mbs_session_ids.push_back(cmp_mbs_session_id);
            if (multiplexed(sess_info_update.value()))
                reserved_multiplexed_ids.emplace(cmp_mbs_session_id, multiplex_signature(sess_info_update.value()));
        }
        plan.push_back(PlannedChange{key_in_update, nullptr, nullptr, sess_info_update.value(), false, true, std::nullopt});
    }

    /* The MBS Session Identifiers of the Distribution Sessions as they are once this update is applied. An update may change
       the target service areas of a Distribution Session at any time, so its area is judged again against those of the others
       that share its identifier, as an added Distribution Session is above.

       Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
    {
        auto identifier_of = [](const std::shared_ptr<MBSDistributionSessionInfo> &session_info) -> std::optional<UniqueMbsSessionId> {
            const auto &session_id = session_info->getMbsSessionId();
            if (!session_id || !session_id.value()) return std::nullopt;
            const auto &area = session_info->getTgtServAreas();
            const auto &ext_area = session_info->getExtTgtServAreas();
            return UniqueMbsSessionId(!!session_id.value()->getSsm(), session_id.value(),
                                      area ? area.value() : std::shared_ptr<MbsServiceArea>(),
                                      ext_area ? ext_area.value() : std::shared_ptr<ExternalMbsServiceArea>());
        };
        auto same_area = [](const auto &a, const auto &b) {
            if (a.has_value() != b.has_value()) return false;
            if (!a.has_value()) return true;
            if (!a.value() || !b.value()) return !a.value() && !b.value();
            return *a.value() == *b.value();
        };
        auto member_of = [&identifier_of](const std::string &member_key, const std::shared_ptr<MBSDistributionSessionInfo> &session_info, bool changed) {
            mbssessionid::Member member;
            member.key = member_key;
            member.id = identifier_of(session_info);
            member.changed = changed;
            if (multiplexed(session_info)) member.multiplexSignature = multiplex_signature(session_info);
            return member;
        };
        std::map<std::string, const PlannedChange *> planned_by_key;
        for (const auto &planned : plan) planned_by_key[planned.key] = &planned;

        std::vector<mbssessionid::Member> members;
        for (const auto &[member_key, stored] : current_dist_sess_infos) {
            if (!stored.has_value() || !stored.value()) continue;
            const auto found = planned_by_key.find(member_key);
            if (found == planned_by_key.end()) {
                members.push_back(member_of(member_key, stored.value(), false));
                continue;
            }
            const PlannedChange &planned = *found->second;
            if (planned.is_delete || !planned.update_info) continue;
            const bool areas_changed = !same_area(stored.value()->getTgtServAreas(), planned.update_info->getTgtServAreas()) ||
                                       !same_area(stored.value()->getExtTgtServAreas(), planned.update_info->getExtTgtServAreas());
            members.push_back(member_of(member_key, planned.update_info, areas_changed));
        }
        for (const auto &planned : plan) {
            if (planned.is_delete || planned.context_data || !planned.update_info) continue;
            members.push_back(member_of(planned.key, planned.update_info, true));
        }

        /* What the Distribution Sessions of other Ingest Sessions hold: the registry less what this Ingest Session holds now */
        auto held_by_others = app_context->mbsSessionIds();
        for (const auto &[member_key, stored] : current_dist_sess_infos) {
            if (!stored.has_value() || !stored.value()) continue;
            const auto own = identifier_of(stored.value());
            if (own) held_by_others.remove(*own);
        }

        if (const auto conflict = mbssessionid::check(members, held_by_others)) {
            if (conflict->refusal == mbssessionid::Refusal::OverlappingServiceArea) {
                /* The cause follows the create path: the one that is named for it only under MBSErrorHandling, the applicability
                   TS 29.580 V19.6.0 table 6.2.7.3-1 gives it. */
                throw ModelException("the target service areas overlap those of another MBS Distribution Session that has the same MBS Session Id",
                                     "MBSUserDataIngestSession", std::format("mbsDisSessInfos.{}.tgtServAreas", conflict->key),
                                     mbsErrorHandlingNegotiated() ? MBSProblemCause::OVERLAPPING_MBS_SERVICE_AREA
                                                                  : ProblemCause::MANDATORY_IE_INCORRECT);
            } else if (conflict->refusal == mbssessionid::Refusal::MultiplexMembersDiffer) {
                throw ModelException(std::string("an MBS Distribution Session of a multiplex that names the mbsSessionId of another has to have ") +
                                     multiplex_must_share(), "MBSUserDataIngestSession",
                                     std::format("mbsDisSessInfos.{}.mbsSessionId", conflict->key),
                                     ProblemCause::MANDATORY_IE_INCORRECT);
            } else {
                throw ModelException("the MBS Distribution Sessions of a multiplex have to have the same mbsSessionId",
                                     "MBSUserDataIngestSession", std::format("mbsDisSessInfos.{}.mbsSessionId", conflict->key),
                                     ProblemCause::MANDATORY_IE_INCORRECT);
            }
        }
    }

    // TS 29.580 V18.8.0 table 6.2.6.2.2-1, mbsDisSessInfos row: "M", cardinality 1..N on the full
    // stored representation. A request whose deletions and additions would leave none behind is
    // rejected outright, matching clause 5.3.2.5's answer for a consumer that wants none: delete
    // the whole Ingest Session instead.
    {
        std::size_t deletions = 0, additions = 0;
        for (const auto &planned : plan) {
            if (planned.is_delete) deletions++;
            else if (!planned.context_data) additions++;
        }
        if (current_dist_sess_infos.size() - deletions + additions < 1) {
            throw ModelException("This update would leave no MBS Distribution Sessions",
                    "MBSUserDataIngSession", "mbsDisSessInfos",
                    fiveg_mag_reftools::ProblemCause::MANDATORY_IE_INCORRECT);
        }
    }

    // ---- Phase 2: apply. Nothing above this point has mutated the stored session or the
    // app-wide MBS Session Id registry. ----
    /* Activity periods are applied here, with the rest, so a rejected update leaves them as they were. */
    if (current_act_periods.has_value()) {
        m_MBSUserDataIngSession->clearActPeriods();
    }
    m_MBSUserDataIngSession->setActPeriodsRepRule(std::nullopt);

    if (act_periods.has_value() && !act_periods->empty()) {
        activePeriods(act_periods);

        m_MBSUserDataIngSession->setActPeriods(std::move(act_periods));

        createTimer();
    } else if (act_periods_rep_rule.has_value()) {
        activePeriodsRepRule(act_periods_rep_rule);

        m_MBSUserDataIngSession->setActPeriodsRepRule(std::move(act_periods_rep_rule));

        createTimer();
    } else {
        alwaysActive();
    }
    /* The identifiers that the changed Distribution Sessions held before and hold now: the registry is changed once all are updated, the old ones
       out first, so that a multiplex whose members move together does not keep an area that it has left. */
    std::vector<std::pair<UniqueMbsSessionId, UniqueMbsSessionId>> registry_moves;
    for (const auto &planned : plan) {
        if (planned.context_data) planned.context_data->needsUpdate = false;
        if (planned.is_delete) {
            planned.context_data->markForDeletion = true;
            if (planned.context_data->distributionSessionInfo) {
                auto mbs_session_id = planned.context_data->distributionSessionInfo->getUniqueMbsSessionId();
                if (mbs_session_id && app_context->haveMbsSessionId(mbs_session_id)) {
                    app_context->deleteMbsSessionId(mbs_session_id);
                }
            }
            m_MBSUserDataIngSession->removeMbsDisSessInfos(planned.key);
        } else if (planned.context_data) {
            // update
            /* A state that the Application Provider gives for itself replaces the decision the MBSF took when it stopped this Distribution Session after an
               error, so the hold ends. An update that gives no state, or the stored one, does not end it. A choice of this MBSF, not of the specification. */
            if (planned.context_data->severeErrorHold) {
                std::lock_guard<decltype(m_distSessInfosMutex)::element_type> hold_lock(*m_distSessInfosMutex);
                if (severeerror::holdReleasedByUpdate(state_value(planned.orig_update_state), state_value(planned.stored_info->getMbsDistSessState()))) {
                    planned.context_data->severeErrorHold = false;
                }
            }
            if (planned.content_changed) {
                planned.context_data->needsUpdate = true;
                /* Kept so that an update the MB-SMF refuses can be undone. The update replaces members
                   rather than changing the objects they point to, so a copy taken now is the session as
                   it stood. */
                planned.context_data->preUpdateInfo = std::make_shared<MBSDistributionSessionInfo>(*planned.stored_info);
                const UniqueMbsSessionId held_before = planned.context_data->distributionSessionInfo->getUniqueMbsSessionId();
                planned.context_data->distributionSessionInfo->updateMBSDistributionSessionInfo(planned.update_info);
                registry_moves.emplace_back(held_before, planned.context_data->distributionSessionInfo->getUniqueMbsSessionId());
            } else if (planned.orig_update_state != planned.stored_info->getMbsDistSessState()) {
                planned.context_data->stateUpdate = true;
                planned.stored_info->setMbsDistSessState(planned.orig_update_state);
                // buildNmb2DistSessionPatch()'s stateUpdate branch reads the wanted
                // state off context_data->info, which is normally the same object as
                // planned.stored_info -- set both explicitly rather than relying on that
                // aliasing.
                if (planned.context_data->info && planned.context_data->info != planned.stored_info) {
                    planned.context_data->info->setMbsDistSessState(planned.orig_update_state);
                }
            }
        } else {
            // addition
            const auto &mbs_session_id = planned.update_info->getMbsSessionId();
            if (mbs_session_id) {
                const auto &mbs_svc_area = planned.update_info->getTgtServAreas();
                const auto &ext_mbs_svc_area = planned.update_info->getExtTgtServAreas();
                UniqueMbsSessionId cmp_mbs_session_id(!!mbs_session_id.value()->getSsm(), mbs_session_id.value(),
                                        mbs_svc_area?mbs_svc_area.value():std::shared_ptr<MbsServiceArea>(),
                                        ext_mbs_svc_area?ext_mbs_svc_area.value():std::shared_ptr<ExternalMbsServiceArea>());
                app_context->addMbsSessionId(cmp_mbs_session_id);
            }
            m_MBSUserDataIngSession->addMbsDisSessInfos(planned.key, MBSUserDataIngSession::MbsDisSessInfosItemType(planned.update_info));
        }
    }

    for (const auto &[held_before, held_now] : registry_moves) {
        if (held_before && app_context->haveMbsSessionId(held_before)) app_context->deleteMbsSessionId(held_before);
    }
    for (const auto &[held_before, held_now] : registry_moves) {
        if (held_now) app_context->addMbsSessionId(held_now);
    }

    // needsUpdate reflects this cycle only. A stored key this update leaves untouched (in neither
    // `plan` above) must not carry forward a flag an earlier cycle left set.
    for (const auto &key : stored_keys) {
        bool in_plan = false;
        for (const auto &planned : plan) {
            if (planned.context_data && planned.key == key) { in_plan = true; break; }
        }
        if (in_plan) continue;
        std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
        if (context_data) context_data->needsUpdate = false;
    }

    // Reset the states for each dist session
    for(const auto &[key, sess_info] : current_dist_sess_infos) {
        if (!sess_info || !sess_info.value()) continue;
        const std::shared_ptr<MBSDistributionSessionInfo> &info = sess_info.value();
        const DistSessionState new_dist_state = storedDistSessionState(getDistributionSessionInfoData(key), info->getMbsDistSessState());
        std::shared_ptr<DistSessionState> dist_state(new DistSessionState(new_dist_state));
        info->setMbsDistSessState(dist_state);
    }

    if (mbsUserService() && mbsUserService()->isServiceAnnModePassedBack() &&
                        checkIfAllMBSDistributionSessionsEstablishedOrActive())
    {
        std::shared_ptr<UserServiceDesc> user_service_desc = userServiceDesc();
        userServiceAnnouncement(user_service_desc->userServiceDescription());
    } else {
        userServiceAnnouncement(nullptr);
    }
    userServiceAnnouncementUrl(viaMbs5AnnouncementUrl());
    if (!m_pendingUpdate) m_pendingUpdate.emplace(PendingUpdate{.request = request, .streamId = stream_id});
    handleUserDataIngSessionUpdate(stream_id, request);
}

void UserDataIngSession::processDistributionSessionInfo(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request)
{
    const ActPeriodsType &act_periods = m_MBSUserDataIngSession->getActPeriods();
    const ActPeriodsRepRuleType &act_periods_rep_rule = m_MBSUserDataIngSession->getActPeriodsRepRule();

    if (act_periods.has_value() && !act_periods->empty()) {
        activePeriods(act_periods);
        createTimer();
    } else if (act_periods_rep_rule.has_value()) {
        activePeriodsRepRule(act_periods_rep_rule);
        createTimer();
    } else {
        alwaysActive();
    }

    updateContexts(stream_id, request);

    const MBSUserDataIngSession::MbsDisSessInfosType &dist_sess_infos = m_MBSUserDataIngSession->getMbsDisSessInfos();
    for (const auto &[key, sess_info]: dist_sess_infos) {
        if (!sess_info || !sess_info.value()) continue;
        const DistSessionState new_dist_state = storedDistSessionState(getDistributionSessionInfoData(key), sess_info.value()->getMbsDistSessState());
        std::shared_ptr<DistSessionState> dist_state(new DistSessionState(new_dist_state));
        sess_info.value()->setMbsDistSessState(dist_state);
    }

    startTimer();
}

bool UserDataIngSession::processDistSession(const std::shared_ptr<DistSession> &dist_session)
{
    if (!dist_session) return false;

    std::shared_ptr<ContextData> context_data = nullptr;
    std::shared_ptr<UserDataIngDistSessId> ids = nullptr;

    {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_distSessionIdRegistry.find(dist_session->getDistSessionId());
        if (it != s_distSessionIdRegistry.end()) {
            ids = it->second;
        }
    }
    ogs_assert(ids);

    context_data = getContextData(ids);

    process_mbs_distribution_session_info(context_data, dist_session);

    // If this is an object PUSH method Distribution Session, copy DistSession.objDistributionData.objIngestBaseUrl to
    // MBSDistributionSessionInfo.objDistrInfo.objIngUri for return to the caller.
    context_data->receivedMBSTFResponse = true;
    context_data->distSession = dist_session;

    /* The MBSTF has created the Distribution Session, so the MBSF subscribes to its events, when that is a request of its own and not part of the creation.
       Basis: 3GPP TS 26.502 V19.6.0, clause 5.3 step 12. */
    try {
        locate(ids->first)->subscribeToMbstfStatus(context_data);
    } catch (const std::out_of_range &) {
        /* The Ingest Session is gone, which the rest of this function finds out for itself. */
    }

    /* TS 26.502 V18.6.0 table 4.6.2-1, row "Distribution Session established": "The MBS Distribution
       Session is established." Its stimulating reference point column is empty, so the MBSF raises it
       from its own act rather than from an Nmb2 report. This function runs only on the Nmb2 create
       response (Nmb2Handler.cc, the !update arm), which is that act completing: the failure counterpart
       in the same table, "Distribution Session establishment failure", is the same create not
       completing. The event is not the DistSessionState reaching ESTABLISHED; the MBSTF creates the
       session INACTIVE and the activity state is a separate axis. */
    if (context_data->distributionSessionInfo) {
        context_data->distributionSessionInfo->registerEvent(SubscribedEvents::DIST_SESS_STARTED);
    }
    const auto &dist_sess_obj_data = dist_session->getObjDistributionData();
    if (dist_sess_obj_data && *dist_sess_obj_data.value()->getObjAcquisitionMethod() == ObjAcquisitionMethod::VAL_PUSH) {
        // This is an object PUSH method so copy objIngestBaseUrl to MBSDistributionSessionInfo.objDistrInfo.objIngUri
        const auto &mbs_dist_sess_info = context_data->info;
        const auto &obj_distr_info = mbs_dist_sess_info->getObjDistrInfo();
        if (obj_distr_info) {
            obj_distr_info.value()->setObjIngUri(dist_sess_obj_data.value()->getObjIngestBaseUrl());
        }
    }

    try {
        //std::shared_ptr<UserDataIngSession> ing_sess = find(ids->first);
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids->first);

        if (ing_sess->isUserServiceAnnouncementChannel(ids->second))
        {
            const std::shared_ptr<UserServiceAnnChannel> &ann_channel = App::self().context()->userServiceAnnouncementChannel();
            if(ann_channel) ann_channel->notify();
            return true;
        }

        if (context_data->release.establishing()) {
            /* Step 2b of the establishment at the next active period is done. */
            ing_sess->reestablishMbstfResult(context_data, true);
            return true;
        }

        if (ing_sess->checkIfAllMBSTFResponsesReceived()) {
            ing_sess->finishMbstfCreate(ids);
        }
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }

    return true;
}

void UserDataIngSession::finishMbstfCreate(const std::shared_ptr<UserDataIngDistSessId> &ids)
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);

    std::shared_ptr<ContextData> answered = getContextData(ids);
    std::vector<std::string> failed_keys;
    std::shared_ptr<UserDataIngDistSessId> succeeded_ids;
    if (answered) {
        /* Only the sessions this request asked for: those sharing its stream. */
        for (const auto &[key, context_data] : m_distributionSessionInfos) {
            if (!context_data || context_data->streamId != answered->streamId) continue;
            if (context_data->mbstfCreateFailed) failed_keys.push_back(key);
            else if (!succeeded_ids) succeeded_ids.reset(new UserDataIngDistSessId(context_data->ingSessionId, key));
        }
    }

    if (failed_keys.empty() || !succeeded_ids) {
        sendNmbsfMbsUserDataIngestResponse(ids);
        moveReplicasToSchedule();
        return;
    }

    /* A mixed outcome is reported, not rejected, and the sessions that were created stay created.
       TS 29.580 V18.8.0 clause 6.2.6.2.2, failedDistSessions: see attachFailedDistSessions(). */
    for (const auto &key : failed_keys) {
        std::shared_ptr<ContextData> failed = getDistributionSessionInfoData(key);
        if (!failed) continue;
        recordDistSessionFailure(key, failed);
        removeFromRegistry(failed->mbstfDistSessionId);
        removeDistributionSessionInfo(key);
        m_MBSUserDataIngSession->removeMbsDisSessInfos(key);
    }
    ogs_info("%zu MBS Distribution Session(s) failed at the MBSTF and the rest were created; reporting the failures "
             "in failedDistSessions", failed_keys.size());
    sendNmbsfMbsUserDataIngestResponse(succeeded_ids);
    moveReplicasToSchedule();
}

bool UserDataIngSession::handleMbstfCreateFailure(ogs_sbi_xact_t *xact, const std::string &reason)
{
    registerDistSessionEstFailure(xact, reason);

    std::shared_ptr<UserDataIngDistSessId> ids = nullptr;
    {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_xactRegistry.find(xact);
        if (it != s_xactRegistry.end()) ids = it->second;
    }
    if (!ids) return true;
    return handleMbstfCreateFailure(ids, xact, reason);
}

bool UserDataIngSession::handleMbstfCreateFailure(const std::shared_ptr<UserDataIngDistSessId> &ids, ogs_sbi_xact_t *xact,
                                                  const std::string &reason)
{
    try {
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids->first);
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids->second);
        if (context_data && context_data->release.establishing()) {
            /* The establishment of a Distribution Session after its release failed: nobody waits for an answer, and it returns to INACTIVE. */
            ing_sess->reestablishMbstfResult(context_data, false);
            return false;
        }
        /* Without MBSErrorHandling the consumer cannot be told which sessions failed, so it gets one error
           and nothing is kept, as before. */
        if (!context_data || ing_sess->isUserServiceAnnouncementChannel(ids->second) ||
                !ing_sess->mbsErrorHandlingNegotiated()) {
            deleteMBSTFSession(xact);
            return true;
        }
        context_data->mbstfCreateFailed = true;
        context_data->receivedMBSTFResponse = true;
        context_data->mbsmfProblemCause = ProblemCause::INBOUND_SERVER_ERROR;
        if (!ing_sess->checkIfAllMBSTFResponsesReceived()) return false;

        /* The last answer is this failure. If any session was created the request is answered with the
           failures reported; if none was, the one error is the answer. */
        bool any_created = false;
        {
            std::lock_guard<decltype(ing_sess->m_distSessInfosMutex)::element_type> lock(*ing_sess->m_distSessInfosMutex);
            for (const auto &[key, other] : ing_sess->m_distributionSessionInfos) {
                if (other && other->streamId == context_data->streamId && !other->mbstfCreateFailed) any_created = true;
            }
        }
        if (any_created) {
            ing_sess->finishMbstfCreate(ids);
            return false;
        }
        deleteMBSTFSession(xact);
        return true;
    } catch (const std::out_of_range &e) {
        ogs_error("MBS User Data Ingest Session [%s] does not exist.", ids->first.c_str());
        return true;
    }
}

std::shared_ptr< UserDataIngSession::ContextData > UserDataIngSession::setDistSessionId(const std::shared_ptr<UserDataIngSession::ContextData> &context_data, const std::string &dist_session_id)
{
    context_data->info->setMbsDistSessionId(std::string(dist_session_id));
    context_data->mbstfDistSessionId = std::string(dist_session_id);
    return context_data;

}

bool UserDataIngSession::checkIfAllMBSTFResponsesReceived()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        /* A released Distribution Session has no MBSTF session to answer for it. */
        if (dist_sess_info.second->release.holdsNothing()) continue;
        if (!dist_sess_info.second->receivedMBSTFResponse) {
            return false;
        }
    }
    return true;

}

bool UserDataIngSession::checkIfAllMBSTFPatchResponsesReceived()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (!dist_sess_info.second->receivedMBSTFPatchResponse) {
            return false;
        }
    }
    return true;

}

bool UserDataIngSession::resetReceivedMBSTFResponseFlags()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        dist_sess_info.second->receivedMBSTFResponse = false;
    }
    return true;

}

bool UserDataIngSession::checkIfAllMBSDistributionSessionsEstablished()
{
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (!dist_sess_info.second->distributionSessionInfo->dataIngestSessionEstablished()) {
            return false;
        }
    }
    return true;

}

bool UserDataIngSession::checkIfAllMBSDistributionSessionsTerminated()
{
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (!dist_sess_info.second->distributionSessionInfo->dataIngestSessionTerminated()) {
            return false;
        }
    }
    return true;

}

void UserDataIngSession::resetMBSDistributionSessionsTerminatedFlag()
{
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        dist_sess_info.second->distributionSessionInfo->resetDataIngestSessionTerminated();
    }
}

void UserDataIngSession::resetMBSDistributionSessionsEstablishedFlag()
{
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        dist_sess_info.second->distributionSessionInfo->resetDataIngestSessionEstablished();
    }
}

void UserDataIngSession::setMbstfsInDesiredState()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &[dist_sess_id, dist_sess_ctx] : m_distributionSessionInfos) {
        if (!dist_sess_ctx || !dist_sess_ctx->info) continue;
        const auto &current_dist_session_state = dist_sess_ctx->info->getMbsDistSessState();
        const DistSessionState want_dist_session_state = wantedDistSessionState(dist_sess_ctx, current_dist_session_state);
        if (!current_dist_session_state || !current_dist_session_state.value() ||
            *current_dist_session_state.value() != want_dist_session_state) {
            changeDistSessionState(reinterpret_cast<void*>(const_cast<char*>(m_UserDataIngSessionId.c_str())));
            break;
        }
    }
}

void UserDataIngSession::checkDesiredState()
{
    setMbstfsInDesiredState();
    startTimer();
}

bool UserDataIngSession::checkIfAllMBSDistributionSessionsEstablishedOrActive()
{
    size_t dist_sessions = m_distributionSessionInfos.size();
    size_t number_of_established_or_active_sessions = 0;
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        /* A Distribution Session that is being released or established is not announced. */
        if (dist_sess_info.second->release.active()) return false;
        const std::optional<std::shared_ptr< reftools::mbsf::DistSessionState > > &dist_session_state = dist_sess_info.second->distributionSessionInfo->distSessionState();
        if (!dist_session_state.has_value()) return false;
        std::shared_ptr< reftools::mbsf::DistSessionState > dist_sess_state = dist_session_state.value();
        if (!dist_sess_state) return false;
        if (dist_sess_state->getValue() == reftools::mbsf::DistSessionState::VAL_ESTABLISHED || dist_sess_state->getValue() == reftools::mbsf::DistSessionState::VAL_ACTIVE)
        {
            number_of_established_or_active_sessions++;
            //return true;
        }
    }
    return (number_of_established_or_active_sessions == dist_sessions);
}

bool UserDataIngSession::checkIfAnyMBSDistributionSessionAdvertised()
{
    std::vector<sessionannouncement::Member> members;
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        const std::shared_ptr<ContextData> &ctx = dist_sess_info.second;
        if (!ctx || !ctx->distributionSessionInfo) continue;
        members.push_back({state_value(ctx->distributionSessionInfo->distSessionState()), ctx->advertisementWithheld(), ctx->announcedBefore});
    }
    return sessionannouncement::anyAdvertised(members);
}

bool UserDataIngSession::ContextData::describedInAnnouncement()
{
    if (!distributionSessionInfo) return false;
    const severeerror::State state = state_value(distributionSessionInfo->distSessionState());
    const bool withheld = advertisementWithheld();
    announcedBefore = sessionannouncement::announcedBefore(announcedBefore, state, withheld);
    return sessionannouncement::described({state, withheld, announcedBefore});
}

UserDataIngSession &UserDataIngSession::userServiceAnnouncementUrl(const std::optional<std::string> &url)
{
    m_MBSUserDataIngSession->setMbsUserServiceAnmtUrl(url);
    return *this;
}

std::optional<std::string> UserDataIngSession::viaMbs5AnnouncementUrl()
{
    if (!mbsUserService() || !mbsUserService()->isServiceAnnModeViaMbs5() || !checkIfAllMBSDistributionSessionsEstablishedOrActive()) {
        return std::nullopt;
    }
    const std::string authority(App::self().context()->userServAnnServerAuthority());
    const auto &ids = mbsUserService()->serviceIds();
    if (authority.empty() || ids.empty()) return std::nullopt;
    if (!ids.front().has_value()) return std::nullopt;
    return bundleurl::mbs5Url(authority, ids.front().value(), App::self().context()->userServAnnServerTls());
}

UserDataIngSession &UserDataIngSession::userServiceAnnouncement(const std::shared_ptr<reftools::mbsf::UserServiceDescription> &user_service_description)
{
    if (user_service_description) {
        m_MBSUserDataIngSession->setMbsUserServiceAnmt(user_service_description);
    } else {
        m_MBSUserDataIngSession->setMbsUserServiceAnmt(std::nullopt);
    }
    return *this;
}

bool UserDataIngSession::awaitsDownstreamOutcome(const std::shared_ptr<Open5GSSBIRequest> &request) const
{
    /* Matched on the request, not the stream id: stream ids are pooled and a finished create's id can
       be reused by a later update. */
    for (const auto &[key, context_data] : m_distributionSessionInfos) {
        if (context_data && context_data->request && context_data->request.get() == request.get() &&
            context_data->MBSSessionStatus != MBSSessionState::FAILED) {
            return true;
        }
    }
    return false;
}

bool UserDataIngSession::sendNmbsfMbsUserDataIngestResponse(const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &ids)
{

    std::shared_ptr<ContextData> context_data = getContextData(ids);

    std::shared_ptr<Open5GSSBIRequest> request = context_data->request;
    if(!request) return false;

    Open5GSSBIMessage message;

    ogs_sbi_stream_t *ogs_stream = reinterpret_cast<ogs_sbi_stream_t*>(ogs_sbi_stream_find_by_id(context_data->streamId));
    if (!ogs_stream) return false;

    Open5GSSBIStream stream(context_data->streamId);

    const NfServer::InterfaceMetadata &nmbsf_mbs_userdataingsession_api = g_nmbsf_userdataingsession_api_metadata;
    std::optional<NfServer::InterfaceMetadata> api(std::nullopt);

    try {
        message.parseHeader(*request);
    } catch (std::exception &ex) {
        ogs_error("Failed to parse request headers");
        return false;
    }

    std::string service_name(message.serviceName());
    ogs_debug("OGS_EVENT_SBI_SERVER: service=%s", service_name.c_str());
    if (service_name == "nmbsf-mbs-ud-ingest") {
        api.emplace(nmbsf_mbs_userdataingsession_api);
    } else {
        return false;
    }

    try {
        std::shared_ptr<UserDataIngSession> ing_sess = find(ids->first);
        // An update deferred until its additions were settled is answered as the PUT and PATCH handlers answer one that was not.
        const bool is_update = ogs_strcasecmp(message.method(), OGS_SBI_HTTP_METHOD_POST) != 0;
        const announcementmodes::ResponseAttributes announced = announcementmodes::responseAttributes(
                ing_sess->mbsUserService() ? ing_sess->mbsUserService()->announcementModes() : announcementmodes::Set(),
                ing_sess->checkIfAllMBSDistributionSessionsEstablishedOrActive(), is_update);
        if (announced.announcement) {
            std::shared_ptr<UserServiceDesc> user_service_desc = userServiceDesc();

            ing_sess->userServiceAnnouncement(user_service_desc->userServiceDescription());
        } else {
            ing_sess->userServiceAnnouncement(nullptr);
        }
        ing_sess->userServiceAnnouncementUrl(announced.announcementUrl ? ing_sess->viaMbs5AnnouncementUrl() : std::nullopt);

        // This gate must admit a VIA_MBS_5-only service as well, not only VIA_MBS_DISTRIBUTION_SESSION;
        // see UserDataIngSession::requiresUserServiceAnnouncement() for the reasoning. Gating on that
        // function alone would stop configureUserServiceAnnouncementBundler() being reached at all for
        // such a service.
        /* The bundle is made when a Distribution Session is advertised, not only when all of them are: the condition that all are is the one of the attribute of
           the answer above.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
        if (ing_sess->mbsUserService() && ing_sess->mbsUserService()->requiresUserServiceAnnouncementBundle() &&
                        ing_sess->checkIfAnyMBSDistributionSessionAdvertised() )
        {
            ing_sess->configureUserServiceAnnouncementBundler();

        }

        /* Any Distribution Session the MB-SMF rejected while others succeeded is reported in this
           representation, not as an error. attachFailedDistSessions() is a no-op when the outcome was
           not mixed, so the wholly successful case is unchanged. */
        ing_sess->attachFailedDistSessions();

        /* An update may change the parameters of the object repair of a Distribution Session that is sending, which are then sent in-band.
           Basis: 3GPP TS 26.346 V19.3.0, clause 9.2. */
        if (is_update) {
            ing_sess->forEachDistributionSessionInfo([&ing_sess](const std::string &, const std::shared_ptr<ContextData> &context) -> bool {
                ing_sess->refreshAssociatedProcedureDescription(context);
                return true;
            });
        }

        /* A narrowed MBS Service Area belongs in an update response only.
           TS 29.580 V18.8.0 clause 6.2.6.2.2, redMbsServAreaInfo: “This attribute may be present only in a response to an MBS User Data Ingest Session update/modification request.”
           A create is therefore excluded even where the MB-SMF reduced the area, and so is a consumer
           that did not negotiate MBSErrorHandling, which the row's own applicability column requires. */
        if (ing_sess->mbsErrorHandlingNegotiated() &&
            ogs_strcasecmp(message.method(), OGS_SBI_HTTP_METHOD_POST) != 0) {
            ing_sess->attachReducedServiceAreas();
        }

        CJson user_data_ing_sess_json(ing_sess->json(false));
        std::string body(user_data_ing_sess_json.serialise());
        ogs_debug("Response Parsed JSON: %s", body.c_str());
        /* The absolute URI of the created resource, not a path: a consumer behind an SCP takes the
           apiRoot from this header, and a path carries none. Same reasoning and the same helper as
           the MBS User Service create. */
        /* An update deferred until its additions were settled is answered as the PUT and PATCH
           handlers answer one that was not: 200, with the resource as it now stands. */
        std::string location(is_update ? std::string(request->uri()) :
                             NfServer::resourceUri(stream, message,
                                {std::string(message.resourceComponent(0)),
                                 ing_sess->userDataIngSessionId()}));
        if (location.empty()) {
            std::ostringstream fallback;
            fallback << request->uri() << "/" << ing_sess->userDataIngSessionId();
            location = fallback.str();
            ogs_warn("Could not determine this server's own URI; the Location header carries a path "
                     "with no apiRoot");
        }
        /* An update is answered as the PUT and PATCH handlers answer one, with the representation or with no content, unless what it reports (the Distribution
           Sessions that failed, the narrowed service area) is in the representation; a create is answered with its representation. */
        const bool reports = !user_data_ing_sess_json.getObjectItemCaseSensitive("failedDistSessions").isNull() ||
                             !user_data_ing_sess_json.getObjectItemCaseSensitive("redMbsServAreaInfo").isNull();
        const updateresponse::Answer answer(is_update ? updateresponse::answer(App::self().context()->updateResponseStyle, request->headerValue("Prefer", std::string()),
                                                                               OGS_SBI_HTTP_STATUS_OK, reports)
                                                      : updateresponse::answer(updateresponse::Style::REPRESENTATION, std::string(), OGS_SBI_HTTP_STATUS_CREATED, true));
        std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(location,
                            (body.empty() || !answer.withContent) ? std::optional<std::string>() : std::optional<std::string>("application/json"),
                            ing_sess->generated(),
                            ing_sess->hash().c_str(),
                            App::self().context()->cacheControl.MBSUserServiceMaxAge,
                            std::nullopt/*nullptr*/, api,  App::self().mbsfAppMetadata()));
        ogs_assert(response);
        NfServer::populateUpdateResponse(response, body, answer);
        ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
        ing_sess->m_createAnswered = true;

        return true;
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
    return true;
}

bool UserDataIngSession::handleMbstfDiscover(ogs_sbi_nf_instance_t *nf_instance, ogs_sbi_xact_t *xact, bool &xact_consumed)
{
    /* True once the transaction is no longer the caller's to remove: its request is in flight, awaiting the
       answer, or the transaction has already been freed. */
    xact_consumed = false;
    if (!nf_instance) {
        handle_failed_mbstf_nf_instance_discover(xact);
        return false;
    }

    std::shared_ptr<UserDataIngDistSessId> ids = nullptr;
    {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_xactRegistry.find(xact);
        if (it != s_xactRegistry.end()) {
            ids = it->second;
        }
    }

    if (!ids) {
        return false;
    }

    std::shared_ptr<UserDataIngSession> ing_session = nullptr;
    try {
        //ing_session = find(ids->first);
        ing_session = locate(ids->first);
    } catch (const std::out_of_range &e) {
        log_missing_ing_session(ids->first);
        return false;
    }

    if(!ing_session) return false;

    if (nf_instance->t_validity)  ogs_timer_stop(nf_instance->t_validity);
    ing_session->setNFInstance(xact->service_name, nf_instance);

    const auto &context_data = getContextData(ids);
    if (!context_data) {
        ogs_error("Unable to get context data from registry");
        return false;
    }

    if (context_data->mbstfNFInstanceId.empty()) context_data->mbstfNFInstanceId = std::string(nf_instance->id);

    if (xact->request) {
        /* A discover-and-send transaction holds the request that was waiting for this instance. Sent
           here, as every Open5GS NF sends it once its discovery returns; without this the request was
           dropped with the transaction and nothing ever answered its stream. The registry entry stays
           for the response, as it does when the instance was already known. */
        const ogs_sbi_request_t *request = xact->request;
        if (!request->h.uri && !ogs_sbi_client_find_by_service_name(nf_instance, request->h.service.name,
                                                                   request->h.api.version)) {
            /* Checked before sending because a send that fails frees the transaction. */
            failParkedMbstfRequest(xact, std::string("the MBSTF offers no client for ") + request->h.service.name);
            return false;
        }
        const ogs_pool_id_t stream_id = xact->assoc_stream_id;
        const bool is_create = is_mbstf_create_request(request);
        if (!ogs_sbi_send_request_to_nf_instance(nf_instance, xact)) {
            /* The transaction is gone; the registry still knows it by its key. */
            xact_consumed = true;
            const std::string reason("the request could not be sent to the MBSTF");
            if (is_create) {
                registerDistSessionEstFailure(ids, reason);
                if (handleMbstfCreateFailure(ids, xact, reason)) {
                    answer_mbstf_request_failed(stream_id, "Failed to create MBS Distribution Session in MBSTF: " + reason);
                }
            } else {
                removeFromRegistry(xact);
                answer_mbstf_request_failed(stream_id, "The request could not be sent to the MBSTF");
            }
            return false;
        }
        xact_consumed = true;
        return true;
    }
    removeFromRegistry(xact);

    return true;
}

bool UserDataIngSession::createMbsSession(const std::shared_ptr<UserDataIngSession::ContextData> &context_data)
{
    // Returns early when a session object already exists for this context, rather than building a new
    // MBSMFMBSSession and its underlying mb_smf_sc_mbs_session_new_ipv4()/_ipv6() C object and then
    // discarding it. isMBSSessionCreated() turns true only once the MB-SMF session reaches CREATED
    // state, which never happens if MBSTF rejects the distribution session, and
    // userServiceAnnChannelDistributionSessionInfo()'s periodic "if (!isMBSSessionCreated(key))
    // createMbsSession(...)" check calls this on every workerLoop iteration. Rebuilding the C session
    // object and re-notifying MB-SMF each time would be an unbounded loop at the loop's own tick rate.
    // The caller's retry-driving state (MBSSessionStatus, receivedMBSTFResponse) is what progresses
    // this, not another rebuild.
    if (context_data->MBSSession) {
        ogs_debug("createMbsSession: MBS Session already exists for this context, not recreating");
        /* This check comes round again and again, which is how an Nmbsmf_TMGI_Allocate request that nobody answered is found out. */
        context_data->MBSSession->checkTmgiAllocation();
        return true;
    }

    /* A Distribution Session flagged as part of a multiplex joins the MB-SMF MBS Session of the first flagged
       Distribution Session of the same Ingest Session that has the same target service areas, instead of
       making its own. TS 29.580 V18.8.0 table 6.2.6.2.4-1, multiplexedServFlag: "forms part of a set of MBS
       Distribution Sessions under the same parent MBS User Data Ingest Session with identical or empty set(s)
       of target service areas and multiplexed onto the same MBS Session". */
    if (context_data->info && multiplexed(context_data->info)) {
        std::shared_ptr<UserDataIngSession> ing_sess = locate(context_data->ingSessionId);
        std::shared_ptr<MBSMFMBSSession> leader_session = nullptr;
        if (ing_sess) {
            const std::string signature = multiplex_signature(context_data->info);
            ing_sess->forEachDistributionSessionInfo([&](const std::string &key, const std::shared_ptr<ContextData> &other) -> bool {
                if (other && other != context_data && other->MBSSession && other->info && multiplexed(other->info) &&
                        multiplex_signature(other->info) == signature) {
                    leader_session = other->MBSSession;
                    return false;
                }
                return true;
            });
        }
        if (leader_session) {
            ogs_debug("createMbsSession: Distribution Session [%s] joins the multiplexed MBS Session of the Ingest Session",
                      context_data->distSessionInfoKey.c_str());
            context_data->MBSSession = leader_session;
            const auto &joining_service_info = context_data->info->getMbsServInfo();
            leader_session->addMember(UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey),
                                      joining_service_info.has_value() ? joining_service_info.value() : std::shared_ptr<MbsServiceInfo>());
            return true;
        }
    }

    const auto &ssm_ptr = context_data->ssm;
    // ssm_ptr is null for a genuine Broadcast Distribution Session, which carries a TMGI-only
    // mbsSessionId and no AF-supplied SSM: TS29571_CommonData.yaml's MbsSessionId permits tmgi alone
    // and TS 29.580 cl.5.3.2.2.2 does not require ssm. Leaving all four *_addr optionals unset routes
    // a null ssm_ptr into the "!src_ipv4_addr && !src_ipv6_addr" empty-MBSMFMBSSession branch below,
    // which builds the no-SSM session correctly (mb_smf_sc_mbs_session_new(), setTunnelRequest(true)).
    // Reading ssm_ptr->getDestIpAddr() here instead would dereference null.
    std::optional<std::string> dest_ipv4_addr, src_ipv4_addr;
    std::optional<std::shared_ptr<Ipv6Addr>> dest_ipv6_addr, src_ipv6_addr;
    if (ssm_ptr) {
        const auto &dest_ip_addr = ssm_ptr->getDestIpAddr();
        dest_ipv4_addr = dest_ip_addr?dest_ip_addr->getIpv4Addr():std::nullopt;
        dest_ipv6_addr = dest_ip_addr?dest_ip_addr->getIpv6Addr():std::nullopt;
        const auto &src_ip_addr = ssm_ptr->getSourceIpAddr();
        src_ipv4_addr = src_ip_addr?src_ip_addr->getIpv4Addr():std::nullopt;
        src_ipv6_addr = src_ip_addr?src_ip_addr->getIpv6Addr():std::nullopt;
    }

    std::shared_ptr<MBSMFMBSSession> mb_smf_mbs_session = nullptr;
    if (!src_ipv4_addr && !src_ipv6_addr) {
        ogs_debug("Making empty MBSMFMBSSession");
        mb_smf_mbs_session.reset(new MBSMFMBSSession(mb_smf_sc_mbs_session_new()));
        mb_smf_mbs_session->setTunnelRequest(true);
    } else if (src_ipv4_addr && dest_ipv4_addr) {
        struct addrinfo *ai_src = NULL, *ai_dest = NULL;
        void *src_addr = NULL, *dest_addr = NULL;

        if (resolve_src_dest_addr(src_ipv4_addr.value(), dest_ipv4_addr.value(), &ai_src, &ai_dest))
        {
            if (get_src_dest_of_same_addr_family(AF_INET, ai_src, ai_dest, &src_addr, &dest_addr))
            {
                ogs_debug("Making MBSMFMBSSession: src=%s dst=%s", src_ipv4_addr.value().c_str(), dest_ipv4_addr.value().c_str());
                mb_smf_mbs_session.reset(new MBSMFMBSSession(
                            mb_smf_sc_mbs_session_new_ipv4((const struct in_addr*)src_addr, (const struct in_addr*)dest_addr)));
            } else {
               ogs_error("Unable to resolve SSM addresses for IPv4 address family");
               if (ai_src) {
                   freeaddrinfo(ai_src);
                   ai_src = NULL;
               }

               if (ai_dest) {
                   freeaddrinfo(ai_dest);
                   ai_dest = NULL;
                }
                return false;
            }
        } else {
            ogs_error("Unable to resolve SSM addresses for IPv4 address family");
            return false;
        }
        if (ai_src) {
            freeaddrinfo(ai_src);
            ai_src = NULL;
        }

        if (ai_dest) {
            freeaddrinfo(ai_dest);
            ai_dest = NULL;
        }
    } else if (src_ipv6_addr && dest_ipv6_addr) {
        struct addrinfo *ai_src = NULL, *ai_dest = NULL;
        void *src_addr = NULL, *dest_addr = NULL;

        if (resolve_src_dest_addr(*src_ipv6_addr.value(), *dest_ipv6_addr.value(), &ai_src, &ai_dest))
        {
            if (get_src_dest_of_same_addr_family(AF_INET6, ai_src, ai_dest, &src_addr, &dest_addr))
            {
                ogs_debug("Making MBSMFMBSSession: src=%s dst=%s", src_ipv6_addr.value()->c_str(), dest_ipv6_addr.value()->c_str());
                mb_smf_mbs_session.reset(new MBSMFMBSSession(
                mb_smf_sc_mbs_session_new_ipv6((const struct in6_addr*)src_addr, (const struct in6_addr*)dest_addr)));

           } else {
               ogs_error("Unable to resolve SSM addresses for IPv6 address family");
               if (ai_src) freeaddrinfo(ai_src);
               if (ai_dest) freeaddrinfo(ai_dest);
               return false;
           }
        } else {
            ogs_error("Unable to resolve SSM addresses for IPv6 address family");
            return false;
        }
        if (ai_src) freeaddrinfo(ai_src);
        if (ai_dest) freeaddrinfo(ai_dest);

    } else {
       ogs_error("Unable to resolve SSM addresses");
       return false;
    }

    // This block runs whether or not the MBSMFMBSSession carries an SSM. None of it is SSM-specific:
    // populate_mb_smf_mbs_session() reads only context_data->info fields, and setServiceType() and
    // setCallback() are the only way the MB-SMF session just created is told its service type or
    // reports back. Gating it on ssm() would leave a genuine Broadcast (TMGI-only) Distribution
    // Session created locally but never announced to MB-SMF, with no caller notified of completion.
    // code-derived, no spec claim.
    {

        mb_smf_mbs_session->setTunnelRequest(true);
        /* TS 29.580 V18.8.0 clause 5.3.2.2.2 gives two triggers for TMGI allocation, evaluated per
           map entry of mbsDisSessInfos:

             “if no MBS session identifier is provided, i.e. the "mbsSessionId" attribute is not
              present, the MBSF shall later request TMGI allocation as part of the creation of the
              corresponding MBS session at the MB-SMF; and”

             “if a source specific multicast address (SSM) is provided within the "mbsSessionId"
              attribute and the "locationDependent" attribute is present and set to "true" (i.e. to
              indicate a location dependent MBS service), the MBSF shall also request TMGI
              allocation as part of the creation of the corresponding MBS session at the MB-SMF.”

           The second is an additional case, not a narrowing of the first: an absent mbsSessionId
           requires a TMGI whatever locationDependent says, because there is otherwise no identifier
           for the session at all.

           The test is on the provisioned mbsSessionId, not on the SSM resolved above, which is
           present here either way. */
        bool request_tmgi = false;
        bool session_id_nominated = true;
        if (context_data->info) {
            const std::optional<std::shared_ptr<MbsSessionId> > &mbs_session_id =
                    context_data->info->getMbsSessionId();
            if (!mbs_session_id.has_value() || !mbs_session_id.value()) {
                request_tmgi = true;
                session_id_nominated = false;
            } else {
                const std::optional<bool> &location_dependent = context_data->info->getLocationDependent();
                if (mbs_session_id.value()->getSsm().has_value() &&
                    location_dependent.has_value() && location_dependent.value()) {
                    request_tmgi = true;
                }
            }
        }
        // Three mutually-exclusive states, per the vendored mb-smf-service-consumer library's
        // own contract (mbs-session.h's own documented contract for
        // mb_smf_sc_mbs_session_set_tmgi(): setting a TMGI and the TMGI-request flag are
        // mutually exclusive): an AF-supplied TMGI (context_data->afSuppliedTmgi, parsed from
        // mbsSessionId.tmgi), a request for MB-SMF to allocate one (request_tmgi, computed
        // above), or neither. request_tmgi as computed above can never be true at the same
        // time as afSuppliedTmgi is set (it is only set when mbsSessionId is absent, or when
        // an SSM -- not a tmgi -- was supplied with locationDependent=true), so the two
        // branches are not a priority order in practice, but afSuppliedTmgi is checked first
        // to honour the library's own mutual-exclusivity rule regardless.
        if (context_data->afSuppliedTmgi) {
            mb_smf_mbs_session->setTmgi(context_data->afSuppliedTmgi);
        } else if (request_tmgi) {
            /* Where the operator has it so, the TMGI is allocated before the MBS Session is created, which then takes it as the identifier it is given.
               Basis: 3GPP TS 26.502 V19.6.0, clause 5.3. */
            /* Where the MBSF interacts with the PCF, the PCF is given the MBS session identifier, so the TMGI is there before the context is created.
               Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
            if (pcfglue::tmgiBeforeContext(App::self().context()->mbsPolicyAuthorization, true) ||
                    tmgiallocation::allocateFirst(App::self().context()->tmgiAllocationMode, session_id_nominated)) {
                mb_smf_mbs_session->expectTmgiFirst();
            } else {
                mb_smf_mbs_session->setTmgiRequest(true);
            }
            context_data->tmgiRequestedFromMbsmf = true;
        }
        mb_smf_mbs_session->setTmgiRequestedByMbsf(context_data->tmgiRequestedFromMbsmf);

        // The service type sent to the SMF and MB-SMF comes from the parent MBS User Service's own
        // servType, read through UserService::getMBSUserServiceType(), not a fixed value. SMF's Nmbsmf
        // handler (n4mb-handler.c) makes the Namf_MBSBroadcast context-create call, the step that drives
        // NGAP Broadcast Session Setup to the gNB, only "if the service type is broadcast service"
        // (TS 23.247 cl.7.3.1 step 2); for MULTICAST it correctly does nothing here, multicast UE-join
        // being a separate Namf_MBSCommunication procedure. Sending MULTICAST for a BROADCAST service
        // would therefore let PFCP/N4mb and MBSTF FLUTE transmission complete while NGAP never reached
        // the gNB, leaving no MRB for the session and content with no bearer, and no error anywhere.
        mb_smf_mbs_session->setServiceType(
            ogs_strcasecmp(context_data->userServType.c_str(), "BROADCAST") == 0
                ? MBS_SERVICE_TYPE_BROADCAST : MBS_SERVICE_TYPE_MULTICAST);
        if (!context_data->MBSSession) context_data->MBSSession = mb_smf_mbs_session;
        mb_smf_mbs_session->setCallback(UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey));
        /* The MBS activation time and the MBS termination time of the MBS Session are the range of the active periods of this Ingest Session.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */
        try {
            const ActivePeriodsBase::TimeRange active_range(locate(context_data->ingSessionId)->activeTimeRange());
            mb_smf_mbs_session->setActiveTimeRange(active_range.first, active_range.second);
        } catch (const std::out_of_range &) {
            /* the Ingest Session is not registered (yet): its active periods are not known here, so the MBS Session has no times */
        }
        /* The NEF/MBSF decides, from its local configuration, whether to interact with the PCF; the context of the MBS Session is made at the PCF before
           the MBS Session is made at the MB-SMF, which is not given the MBS Service Information.
           Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
        /* The Data Network Name and the S-NSSAI are the MBSF's selection, which is its configuration here.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */
        mb_smf_mbs_session->setNetwork(App::self().context()->mbsSessionDnn, App::self().context()->mbsSessionSnssai);
        mb_smf_mbs_session->setContactPcfIndication(App::self().context()->mbsContactPcfIndication);
        if (App::self().context()->mbsPolicyAuthorization) {
            std::string provisioned_id;
            if (context_data->info && context_data->info->getMbsSessionId().has_value() && context_data->info->getMbsSessionId().value()) {
                provisioned_id = context_data->info->getMbsSessionId().value()->toJSON(true).serialise();
            }
            mb_smf_mbs_session->expectPolicy(PcfClient::create(), provisioned_id, App::self().context()->pcfBindingLookup);
        }
        populate_mb_smf_mbs_session(context_data, mb_smf_mbs_session);
        /* The changes above wait for the TMGI, which is asked for now that they are all in. */
        mb_smf_mbs_session->requestTmgiFirst();
        /* And for the context at the PCF, which is made now, or when the TMGI is there. */
        mb_smf_mbs_session->startPolicy();
    }

    return true;
}

void UserDataIngSession::deleteMBSTFSession(ogs_sbi_xact_t *xact)
{
    std::shared_ptr<UserDataIngDistSessId> ids = nullptr;

    {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_xactRegistry.find(xact);
        if (it != s_xactRegistry.end()) {
            ids = it->second;
        }
    }

    try {
        std::shared_ptr<UserDataIngSession> ing_sess = find(ids->first);
        ing_sess->sendMbstfDelRequests();
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
}

bool UserDataIngSession::handlePatchUpdateResponse(ogs_sbi_xact_t *xact, const std::shared_ptr<reftools::mbsf::DistSession> &dist_session)
{
    std::shared_ptr<UserDataIngDistSessId> ids = nullptr;

     {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_xactRegistry.find(xact);
        if (it != s_xactRegistry.end()) {
            ids = it->second;
        }
    }

    try {
        //std::shared_ptr<UserDataIngSession> ing_session = find(ids->first);
        std::shared_ptr<UserDataIngSession> ing_session = locate(ids->first);
        std::shared_ptr<ContextData> context_data = getContextData(ids);
        context_data->receivedMBSTFPatchResponse = true;
        context_data->patchUpdateSucceded = true;
        context_data->needsUpdate = false;
        context_data->stateUpdate = false;
        if (dist_session) context_data->distSession = dist_session; // none with a 204
        ing_session->noteUpdateOutcome(ids->second, false, std::nullopt, std::nullopt);
        /* The release after a severe error waits for this answer before it goes on to step 4c. */
        ing_session->queueReleaseProgress(context_data);
        if (ing_session->isUserServiceAnnouncementChannel(ids->second))
        {
            const std::shared_ptr<UserServiceAnnChannel> &ann_channel = App::self().context()->userServiceAnnouncementChannel();
            if(ann_channel) ann_channel->notify();
            return true;
        }

        ing_session->checkDesiredState();

    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
    return true;

}


void UserDataIngSession::rollbackMBSTFDistSessionState(ogs_sbi_xact_t *xact, int status)
{
    std::shared_ptr<UserDataIngDistSessId> ids = nullptr;


    {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_xactRegistry.find(xact);
        if (it != s_xactRegistry.end()) {
            ids = it->second;
        }
    }

    try {
        //std::shared_ptr<UserDataIngSession> ing_sess = find(ids->first);
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids->first);

        std::shared_ptr<ContextData> context_data = getContextData(ids);

        context_data->receivedMBSTFPatchResponse = true;
        context_data->patchUpdateSucceded = false;
        context_data->needsUpdate = false;
        {
            /* Reported with the MBSTF's status where it refused, so sendDownstreamRefusal() relays a 400,
               403 or 404 as one and treats a 5xx as the inbound server error it is. */
            CJson refusal(CJson::newObject());
            refusal.set("detail", CJson::newString("The MBSTF refused the MBS Distribution Session update"));
            if (status >= 400 && status <= 599) refusal.set("status", CJson::newNumber(status));
            ing_sess->noteUpdateOutcome(ids->second, false,
                                        (status >= 400 && status <= 599) ? ProblemCause::INBOUND_SERVER_ERROR
                                                                          : ProblemCause::UNSPECIFIED_NF_FAILURE,
                                        refusal);
        }
        if (context_data->release.active()) {
            /* The deactivation of a Distribution Session that is being released was refused or failed. The release that follows stops the MBSTF all the
               same, so nothing is rolled back and nothing is sent again, which a refusal would otherwise repeat for ever. */
            context_data->stateUpdate = false;
            ing_sess->queueReleaseProgress(context_data);
            return;
        }
        /* The update was refused or failed, so the state that the MBSTF holds is read from it, as the MBSF may not know whether it was applied.
           Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.5.1. */
        ing_sess->retrieveFromMbstf(context_data);
        ing_sess->setMbstfsInDesiredState();
        if (!context_data->stateUpdate) return;
        if (ing_sess->checkIfAllMBSTFPatchResponsesReceived()) {
            ing_sess->sendMbstfPatchRollbackRequests();
        }
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
}


std::shared_ptr< UserDataIngSession::ContextData > UserDataIngSession::getContextData(const std::shared_ptr<UserDataIngDistSessId> &ids)
{
    try {
        //std::shared_ptr<UserDataIngSession> ing_sess = find(ids->first);
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids->first);
        return ing_sess->getDistributionSessionInfoData(ids->second);
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
    return nullptr;

}


void UserDataIngSession::removeDistributionSessionInfos(const UserDataIngDistSessId &ids)
{
    try{
        std::shared_ptr<UserDataIngSession> ing_sess = find(ids.first);
        // Do something here?
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids.first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
}

void UserDataIngSession::clearDistributionSessionInfos()
{
    auto app_context = App::self().context();
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (auto &dist_sess_info : m_distributionSessionInfos)
    {
        std::shared_ptr<ContextData> context_data = dist_sess_info.second;
        if (context_data->MBSSession) {
            context_data->MBSSession->deleteSessionFor(UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey), true);
        }
        if (app_context && context_data->distributionSessionInfo) {
            auto mbs_session_id = context_data->distributionSessionInfo->getUniqueMbsSessionId();
            if (mbs_session_id && app_context->haveMbsSessionId(mbs_session_id)) {
                app_context->deleteMbsSessionId(mbs_session_id);
            }
        }
    }

    m_distributionSessionInfos.clear();
}

bool UserDataIngSession::checkIfAllMBSSessionCreated()
{
    bool all_mbs_sessions_created = true;

    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (dist_sess_info.second->release.holdsNothing()) continue;
        if (dist_sess_info.second->MBSSessionStatus != MBSSessionState::CREATED) {
            all_mbs_sessions_created = false;
            break;
        }
    }
    if (all_mbs_sessions_created) {
        sendMbstfRequests();
    }
    return all_mbs_sessions_created;

}

bool UserDataIngSession::checkIfAllMBSSessionDeletionsReceived()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (dist_sess_info.second->MBSSessionStatus != MBSSessionState::DELETED) {
            return false;
        }
    }
    return true;
}

void UserDataIngSession::sendMbstfRequests()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (auto &dist_sess_info : m_distributionSessionInfos)
    {

        std::shared_ptr<ContextData> context_data(dist_sess_info.second);
        if (context_data->receivedMBSTFResponse) continue;
        UserDataIngDistSessId *ids = new UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey);

        sendLocalEvent(MBSF_LOCAL_SEND_MBSTF_REQ_BUILD, ids);

    }
}

bool UserDataIngSession::checkIfAllMBSTFDistSessionDeleted()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (!dist_sess_info.second->MBSTFDistSessionDeleted) {
            return false;
        }
    }

    std::erase_if(s_distSessionIdRegistry,
                  [this](std::pair<const std::string, std::shared_ptr< UserDataIngDistSessId >> &x) -> bool
                  {
                    return x.second->first == m_UserDataIngSessionId;
                  });

    //App::self().context()->deleteUserDataIngSession(m_UserDataIngSessionId);

    return true;
}

std::size_t UserDataIngSession::sendMbstfDelRequests(const std::optional<std::string>& key)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
    std::size_t issued = 0;

    for (auto &[dist_sess_id, user_ing_sess_id_ptr] : s_distSessionIdRegistry) {
        // match session id and, if key provided, match the key
        if (user_ing_sess_id_ptr->first == m_UserDataIngSessionId &&
            (!key.has_value() || user_ing_sess_id_ptr->second == *key))
        {
            SessionIdContainer* session_id = new SessionIdContainer(dist_sess_id, user_ing_sess_id_ptr);
            sendLocalEvent(MBSF_LOCAL_SEND_MBSTF_DELETE_SESSION, session_id);
            issued++;

            // if a key was provided, only process the first match
            if (key.has_value()) break;
        }
    }
    return issued;
}

bool UserDataIngSession::needsDeactivationBeforeRemoval(const std::shared_ptr<ContextData> &context_data, bool marked)
{
    if (!context_data || !context_data->info || context_data->markForDeletion != marked) return false;
    return expiry::deactivatesBeforeRemoval(state_value(context_data->info->getMbsDistSessState()) == DistSessionState::VAL_ACTIVE,
                                            !context_data->release.active(),
                                            !context_data->mbstfDistSessionId.empty() && !isUserServiceAnnouncementChannel(context_data->distSessionInfoKey));
}

bool UserDataIngSession::needsDeactivationBeforeRemoval()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &[key, context_data] : m_distributionSessionInfos) {
        if (needsDeactivationBeforeRemoval(context_data, false)) return true;
    }
    return false;
}

std::size_t UserDataIngSession::sendMbstfDelRequestsAfterDeactivation()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);

    /* The Application Provider destroys the Ingest Session: an ACTIVE Distribution Session transitions to DEACTIVATING and the announcement is withdrawn, the
       MB-SMF is told it is not active, and the MBSTF is deactivated (steps 4a and 4b); its release at the MBSTF and at the MB-SMF (steps 4c and 4d) follows when
       the MBSTF has answered, and is the usual teardown, as the removal has been requested.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
    std::set<std::string> deactivated;
    for (const auto &[key, context_data] : m_distributionSessionInfos) {
        if (!needsDeactivationBeforeRemoval(context_data, false)) continue;
        deactivateOnSevereError(context_data);
        if (context_data->release.releasing()) deactivated.insert(context_data->mbstfDistSessionId);
    }

    /* The others are deleted at the MBSTF now, as they were. */
    std::size_t expected = deactivated.size();
    std::lock_guard<decltype(s_registry_mutex)> registry_lock(s_registry_mutex);
    for (auto &[dist_sess_id, user_ing_sess_id_ptr] : s_distSessionIdRegistry) {
        if (user_ing_sess_id_ptr->first != m_UserDataIngSessionId || deactivated.count(dist_sess_id)) continue;
        sendLocalEvent(MBSF_LOCAL_SEND_MBSTF_DELETE_SESSION, new SessionIdContainer(dist_sess_id, user_ing_sess_id_ptr));
        expected++;
    }
    return expected;
}

void UserDataIngSession::requestDistSessionState(const std::shared_ptr<reftools::mbsf::DistSessionState> &state)
{
    if (!state || m_stateRequestPending.exchange(true)) return;
    sendLocalEvent(MBSF_LOCAL_SET_DIST_SESSION_STATE, new StateRequest{m_UserDataIngSessionId, state->getValue()});
}

void UserDataIngSession::sendLocalEventPatch(const std::optional<std::string>& key)
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);

    for (auto &[dist_sess_id, user_ing_sess_id_ptr] : s_distSessionIdRegistry) {
        // match session id and, if key provided, match the key
        if (user_ing_sess_id_ptr->first == m_UserDataIngSessionId &&
            (!key.has_value() || user_ing_sess_id_ptr->second == *key))
        {
            SessionIdContainer* session_id = new SessionIdContainer(dist_sess_id, user_ing_sess_id_ptr);
            sendLocalEvent(MBSF_LOCAL_SEND_MBSTF_PATCH_BUILD, session_id);

            // if a key was provided, only process the first match
            if (key.has_value())
                break;
        }
    }
}

void UserDataIngSession::updateMbstfRemovedDistSession()
{
    {
        /* A Distribution Session the Application Provider removes while it is released has nothing at the MBSTF or the MB-SMF to delete, so it is removed
           here, and one that is being released or established leaves that to the usual removal, which follows. */
        std::lock_guard<decltype(m_distSessInfosMutex)::element_type> dist_lock(*m_distSessInfosMutex);
        std::list<std::string> removed;
        for (const auto &[key, context_data] : m_distributionSessionInfos) {
            if (!context_data || !context_data->markForDeletion || !context_data->release.active()) continue;
            if (context_data->release.released()) removed.push_back(key);
            context_data->release.abandon();
        }
        for (const auto &key : removed) removeDistributionSessionInfo(key);
        if (!removed.empty()) configureUserServiceAnnouncementBundler();

        /* A Distribution Session that is ACTIVE when the Application Provider removes it is deactivated first (steps 4a and 4b), and is released at the MBSTF
           and at the MB-SMF (steps 4c and 4d) when the MBSTF has answered, so the delete below leaves it to that.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
        for (const auto &[key, context_data] : m_distributionSessionInfos) {
            if (needsDeactivationBeforeRemoval(context_data, true)) deactivateOnSevereError(context_data);
        }
    }

    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);

    for (auto &[dist_sess_id, user_ing_sess_id_ptr] : s_distSessionIdRegistry) {
        if (user_ing_sess_id_ptr->first == m_UserDataIngSessionId)
        {
            std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(user_ing_sess_id_ptr->second);
            if (context_data && context_data->markForDeletion && !context_data->release.releasing()) {
                SessionIdContainer* session_id = new SessionIdContainer(dist_sess_id, user_ing_sess_id_ptr);
                sendLocalEvent(MBSF_LOCAL_SEND_MBSTF_DELETE_SESSION, session_id);
            }
        }
    }
}

void UserDataIngSession::sendMbstfPatchRollbackRequests()
{
    std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);

    for (auto &[dist_sess_id, user_ing_sess_id_ptr] : s_distSessionIdRegistry) {
        if (user_ing_sess_id_ptr->first == m_UserDataIngSessionId) {
            SessionIdContainer* session_id = new SessionIdContainer(dist_sess_id, user_ing_sess_id_ptr);
            sendLocalEvent(MBSF_LOCAL_SEND_MBSTF_PATCH_ROLLBACK, session_id);
        }

    }
}

void UserDataIngSession::sendLocalEvent(OgsExtendedEventId event_id, void *data)
{
    int rv;

    Open5GSEvent local_event(ogs_event_new(event_id));
    local_event.setSbiData(data);

    rv = ogs_queue_push(ogs_app()->queue, local_event.ogsEvent());
    if (rv != OGS_OK) {
        ogs_error("Failed to push MBSF local  Build MBSTF event onto the eveint queue");
        return;
    }
    /* process the event queue */
    ogs_pollset_notify(ogs_app()->pollset);
}


const char *UserDataIngSession::localEventGetName( ogs_event_t *event)
{

    if (ogs_unlikely(!event)) return "*** No Event ***";

    switch (event->id) {
        case MBSF_LOCAL_SEND_MBSTF_REQ_BUILD:
            return "MBSF_LOCAL_SEND_MBSTF_REQ_BUILD";
        case MBSF_LOCAL_SEND_MBSTF_PATCH_ROLLBACK:
            return "MBSF_LOCAL_SEND_MBSTF_PATCH_ROLLBACK";
        case MBSF_LOCAL_SET_DIST_SESSION_STATE:
            return "MBSF_LOCAL_SET_DIST_SESSION_STATE";
        case MBSF_LOCAL_SEND_IN_BAND_METADATA:
            return "MBSF_LOCAL_SEND_IN_BAND_METADATA";
        default:
            return ogs_event_get_name(event);
    }

    return "Unknown MBSF LOCAL Event";
}

void UserDataIngSession::setMBSSessionFlag(const UserDataIngDistSessId &ids)
{
    try {
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids.first);
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids.second);
        context_data->MBSSessionStatus = MBSSessionState::CREATED;
        ing_sess->armSecurityKeysRefresh();
        if (context_data->release.establishing()) {
            /* Step 2a of the establishment at the next active period; step 2b, the Distribution Session in the MBSTF, follows. Nothing answers a
               request here, the Ingest Session was answered when it was created. */
            ing_sess->reestablishMbsSessionResult(context_data, true);
            return;
        }
        if (ing_sess->isUserServiceAnnouncementChannel(ids.second))
        {
            const std::shared_ptr<UserServiceAnnChannel> &ann_channel = App::self().context()->userServiceAnnouncementChannel();
            if(ann_channel) ann_channel->notify();
            return;
        }
        if (ing_sess->checkIfAllMBSSessionResponsesReceived() && !ing_sess->checkIfAllMBSSessionCreated()) {
            if (ing_sess->handleFailedMBSSession()) {
                App::self().context()->deleteUserDataIngSession(ids.first);
            }
        }
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids.first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
}

void UserDataIngSession::setMBSSessionDeleted(const UserDataIngDistSessId &ids)
{
    try {
        // locate(), not find(): the announcement channel's own MBS User Data Ingest Session is
        // constructed directly by UserServiceAnnChannel rather than through
        // Context::addUserDataIngSession(), so find()'s lookup can never succeed for it and MB-SMF
        // deletion handling for that session would always throw "does not exist" below and do nothing.
        // setMBSSessionFlag() above uses locate() for the same reason.
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids.first);
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids.second);
        /* Already removed: a failed Distribution Session is taken out of the Ingest Session before its
           MBS Session is released, and a session the MB-SMF never created is reported deleted at once.
           Nothing is left to mark. */
        if (!context_data) {
            ogs_debug("MBS Session of Distribution Session [%s] deleted after its context was removed",
                      ids.second.c_str());
            return;
        }
        if (context_data->release.active() && ing_sess->teardownRequested()) {
            std::lock_guard<decltype(ing_sess->m_distSessInfosMutex)::element_type> lock(*ing_sess->m_distSessInfosMutex);
            context_data->release.abandon();
        }
        if (context_data->release.stage() == sessionrelease::Stage::RELEASING_MBS_SESSION) {
            /* Step 4d is done, or the establishment that failed has released what it had reserved: the Distribution Session is INACTIVE.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            ing_sess->mbsSessionReleased(context_data);
        }
        context_data->MBSSessionStatus = MBSSessionState::DELETED;
        if (ing_sess->checkIfAllMBSSessionDeletionsReceived()) {
            const NfServer::AppMetadata &app_meta = App::self().mbsfAppMetadata();
            std::lock_guard<decltype(ing_sess->m_deleteRequestsMutex)::element_type> lock(*ing_sess->m_deleteRequestsMutex);
            /* Whether a consumer asked for this Ingest Session to go away, as opposed to one of its
               MBS Distribution Sessions being torn down and rebuilt while the Ingest Session stays.
               m_deleteRequests holds the streams waiting for the 204 of a DELETE, so it is empty
               for an update-driven teardown, and m_removalRequested is set when the parent MBS User
               Service is removing the Ingest Session, which has no stream of its own waiting.
               Captured before the loop below clears it. */
            const bool ingest_session_deletion_requested = !ing_sess->m_deleteRequests.empty() || ing_sess->m_removalRequested;
            for (auto id : ing_sess->m_deleteRequests) {
                Open5GSSBIStream stream(id);
                std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, std::nullopt, std::nullopt, std::nullopt, 0, std::nullopt, g_nmbsf_userdataingsession_api_metadata, app_meta));
                NfServer::populateResponse(response, "", OGS_SBI_HTTP_STATUS_NO_CONTENT);
                ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
            }
            ing_sess->m_deleteRequests.clear();
            if (context_data->markForDeletion) {
                // The keys come from context_data's own fields, not from the ids pair: removeFromRegistry() is
                // keyed by the MBSTF-assigned distribution session ID while removeDistributionSessionInfo() is
                // keyed by distSessionInfoKey, and the ids pair holds them the other way round. erase() by a
                // wrong key no-ops with no exception and no log, so s_distSessionIdRegistry and
                // m_distributionSessionInfos would never be cleared, leaving the deleted session's MbsSessionId
                // and its SSM address registered in Context::m_mbsSessionIds for the life of the process; the
                // next create reusing that SSM then trips Context::addMbsSessionId's "Attempt to insert
                // duplicate" warning.
                removeFromRegistry(context_data->mbstfDistSessionId);
                ing_sess->removeDistributionSessionInfo(context_data->distSessionInfoKey);
                /* The announcement is built from the Distribution Sessions held, so one removed from a live Ingest Session
                   is announced as gone only once the bundle is built again without it. */
                if (!ingest_session_deletion_requested) ing_sess->configureUserServiceAnnouncementBundler();
            }
            /* checkIfAllMBSSessionDeletionsReceived() is satisfied as soon as every Distribution
               Session currently held is DELETED, which a session with one Distribution Session
               reaches the moment that one is torn down. Removing the Ingest Session here
               unconditionally therefore deleted it during an update as well: a PUT changing any
               attribute tore down the MBS session, this ran, and the Ingest Session went with it,
               leaving mbsDisSessInfos empty and the next request answered 404. */
            if (ingest_session_deletion_requested) {
                App::self().context()->deleteUserDataIngSession(ing_sess->m_UserDataIngSessionId);
            }
        }
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids.first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
}

void UserDataIngSession::setMBSSessionDeliveryStatus(const UserDataIngDistSessId &ids, bool started)
{
    try {
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids.first);
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids.second);
        if (!context_data || !context_data->distributionSessionInfo) return;
        /* The events are recorded whatever was negotiated, as for the others: whether they may be sent is decided where they are sent.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.2. */
        for (const auto &[event, info] : mbssessionstatus::eventsForDeliveryStatus(started)) {
            context_data->distributionSessionInfo->registerEvent(event, info);
        }
    } catch (const std::out_of_range &e) {
        ogs_error("MBS User Data Ingest Session [%s] does not exist.", ids.first.c_str());
    }
}

void UserDataIngSession::setMBSSessionFailureFlag(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause, const std::optional<CJson> &problem_detail_json)
{
    /* The MB-SMF could not give the Distribution Session its MBS Session: the Distribution Session could not be started because the resources were not
       allocated by the MBS system. Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.2. */
    recordMbsSessionFailure(ids, cause, problem_detail_json, SubscribedEvents::DIST_SESS_SERV_MNGT_FAILURE,
                            mbssessionstatus::serviceManagementFailureInfo(cause));
}

void UserDataIngSession::setMBSSessionPolicyFailure(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause, const std::optional<CJson> &problem_detail_json)
{
    /* The PCF refused the MBS Application Session Context, or did not answer: the Distribution Session could not be started because of a policy
       authorization failure or rejection. Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.2. */
    recordMbsSessionFailure(ids, cause, problem_detail_json, SubscribedEvents::DIST_SESS_POL_CRTL_FAILURE,
                            mbssessionstatus::policyControlFailureInfo(cause));
}

void UserDataIngSession::recordMbsSessionFailure(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                                                 const std::optional<CJson> &problem_detail_json, SubscribedEvents::EventTypeBitMask failure_event,
                                                 const std::string &failure_info)
{
    std::string ids_first(ids.first);
    try {
        // locate() rather than find(), for the reason given in setMBSSessionDeleted() above: find()
        // always throws for the announcement channel's own MBS Session, so a failed MB-SMF Create for it
        // could never be recorded and would fall through to the catch below.
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids.first);
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids.second);
        if (context_data && context_data->distributionSessionInfo) {
            context_data->distributionSessionInfo->registerEvent(failure_event, failure_info);
        }
        if (context_data->release.establishing()) {
            /* The MB-SMF could not reserve the resources: the Distribution Session returns to INACTIVE and is tried again at the next opportunity, it is
               not removed from the Ingest Session.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
            ing_sess->registerDistSessionEstFailure(std::make_shared<UserDataIngDistSessId>(ids), "The MB-SMF refused the MBS Session");
            ing_sess->reestablishMbsSessionResult(context_data, false);
            return;
        }
        context_data->MBSSessionStatus = MBSSessionState::FAILED;
        //context_data->hasMBSSession = true;
        /* Keep what the MB-SMF said about this session, not just that it failed. handleFailedMBSSession()
           reports a failure from the stored fields rather than from this call's arguments, and they were
           never written, so every failure it reported arrived as a bare INBOUND_SERVER_ERROR carrying
           print_mbs_session_error()'s fixed wording, whatever the MB-SMF had actually returned. The cause
           is in hand here; storing it is what lets the reported error match the real one. */
        context_data->mbsmfProblemCause = cause;
        context_data->mbsmfProblemDetailJson = problem_detail_json;
        if (ing_sess->checkIfAllMBSSessionResponsesReceived()) {
            /* The same decision as when the last response to arrive is a success. Answering here on
               this session's error alone made the outcome depend on arrival order: with
               MBSErrorHandling negotiated, one success and one failure gave a 201 with
               failedDistSessions if the failure came first and a 4xx if it came last. */
            if (ing_sess->isUserServiceAnnouncementChannel(ids.second)) {
                populateAndSendError(new UserDataIngDistSessId(ids), cause, problem_detail_json);
                App::self().context()->deleteUserDataIngSession(ids_first);
            } else if (ing_sess->handleFailedMBSSession()) {
                App::self().context()->deleteUserDataIngSession(ids_first);
            }
        }
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids_first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
}

void UserDataIngSession::setMBSSessionUpdateResult(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause, const std::optional<CJson> &problem_detail_json)
{
    try {
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids.first);
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids.second);
        if (!context_data) return;
        if (!cause.has_value()) {
            // Kept while the update waits: a refusal from the MBSTF may still undo this change.
            if (!(ing_sess->m_pendingUpdate && ing_sess->m_pendingUpdate->keys.count(ids.second))) {
                context_data->preUpdateInfo.reset();
            }
            ing_sess->noteUpdateOutcome(ids.second, true, std::nullopt, std::nullopt);
            return;
        }

        /* The MB-SMF still holds the MBS Session as it was before this update, and the service consumer
           has put its own copy back, so the MBSF's representation goes back too: otherwise it would
           report, and announce, a session the MB-SMF does not have. The MBSTF was sent the updated
           Distribution Session alongside, so it is sent the restored one. */
        ogs_error("MB-SMF refused the update of MBS Distribution Session [%s] (%s); restoring it",
                  ids.second.c_str(), cause->cause().c_str());
        context_data->mbsmfProblemCause = cause;
        context_data->mbsmfProblemDetailJson = problem_detail_json;
        ing_sess->restoreFromSnapshot(ids.second, context_data, false);
        ing_sess->noteUpdateOutcome(ids.second, true, cause, problem_detail_json);
    } catch (const std::out_of_range &e) {
        ogs_error("MBS User Data Ingest Session [%s] does not exist.", ids.first.c_str());
    }
}

void UserDataIngSession::restoreFromSnapshot(const std::string &key, const std::shared_ptr<ContextData> &context_data,
                                             bool resync_mbsmf)
{
    if (!context_data || !context_data->preUpdateInfo) return;
    const auto &stored = m_MBSUserDataIngSession->getMbsDisSessInfos();
    auto it = stored.find(key);
    /* The registry of the MBS Session Identifiers follows the target service areas the session goes back to */
    const bool have_identifier = context_data->distributionSessionInfo != nullptr;
    const UniqueMbsSessionId held_before = have_identifier ? context_data->distributionSessionInfo->getUniqueMbsSessionId() : UniqueMbsSessionId();
    if (it != stored.end() && it->second.has_value() && it->second.value()) {
        *it->second.value() = *context_data->preUpdateInfo;
    }
    if (context_data->info && (it == stored.end() || context_data->info != it->second.value())) {
        *context_data->info = *context_data->preUpdateInfo;
    }
    if (have_identifier) {
        const auto app_context = App::self().context();
        if (held_before && app_context->haveMbsSessionId(held_before)) app_context->deleteMbsSessionId(held_before);
        const UniqueMbsSessionId held_now = context_data->distributionSessionInfo->getUniqueMbsSessionId();
        if (held_now) app_context->addMbsSessionId(held_now);
    }
    context_data->preUpdateInfo.reset();
    /* A peer that applied the change is sent the restored session. The MB-SMF is sent nothing when it is
       the one that refused: the service consumer has already put its own copy back. */
    if (resync_mbsmf && context_data->MBSSession) populate_mb_smf_mbs_session(context_data, context_data->MBSSession);
    context_data->needsUpdate = true;
    sendLocalEventPatch(key);
}

bool UserDataIngSession::awaitsUpdateOutcome(const std::shared_ptr<Open5GSSBIRequest> &request)
{
    if (!m_pendingUpdate || !request || m_pendingUpdate->request.get() != request.get()) return false;
    if (m_pendingUpdate->keys.empty() ||
        (m_pendingUpdate->awaitingMbsmf.empty() && m_pendingUpdate->awaitingMbstf.empty())) {
        for (const auto &key : m_pendingUpdate->keys) {
            std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
            if (context_data) context_data->preUpdateInfo.reset();
        }
        m_pendingUpdate.reset();
        return false;
    }
    m_pendingUpdate->armed = true;
    return true;
}

void UserDataIngSession::noteUpdateOutcome(const std::string &key, bool from_mbsmf,
                                           const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                                           const std::optional<CJson> &problem_detail_json)
{
    if (!m_pendingUpdate) return;
    std::set<std::string> &waiting = from_mbsmf ? m_pendingUpdate->awaitingMbsmf : m_pendingUpdate->awaitingMbstf;
    if (!waiting.erase(key)) return; // not this update's, or already answered
    if (cause.has_value() && !m_pendingUpdate->failures.count(key)) {
        m_pendingUpdate->failures.emplace(key, UpdateFailure{cause, problem_detail_json});
    }
    if (m_pendingUpdate->armed && m_pendingUpdate->awaitingMbsmf.empty() && m_pendingUpdate->awaitingMbstf.empty()) {
        finishPendingUpdate();
    }
}

void UserDataIngSession::mbstfRequestTimedOut(ogs_sbi_xact_t *xact)
{
    if (!xact || !xact->request) return;
    if (asideRequest(xact)) {
        /* The MBSTF did not answer a request that no step of the Ingest Session waits for. */
        ogs_warn("The MBSTF did not answer the request [%s %s]", xact->request->h.method ? xact->request->h.method : "",
                 xact->request->h.uri ? xact->request->h.uri : "");
        return;
    }
    const ogs_sbi_header_t &h = xact->request->h;
    if (!h.method || !h.service.name || std::string(h.service.name) != "nmbstf-distsession") return;
    const bool is_patch = ogs_strcasecmp(h.method, OGS_SBI_HTTP_METHOD_PATCH) == 0;
    const bool is_delete = ogs_strcasecmp(h.method, OGS_SBI_HTTP_METHOD_DELETE) == 0;

    std::shared_ptr<UserDataIngDistSessId> ids;
    {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_xactRegistry.find(xact);
        if (it != s_xactRegistry.end()) ids = it->second;
    }
    if (!ids) return;
    try {
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids->first);
        /* A request of the release or of the establishment after a severe error that the MBSTF did not answer ends the step it belongs to: the release goes
           on, and the establishment has failed. */
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids->second);
        if (context_data) {
            if (is_delete && context_data->release.stage() == sessionrelease::Stage::RELEASING_MBSTF) {
                ing_sess->releaseMbstfEnded(context_data);
            } else if (is_mbstf_create_request(xact->request) && context_data->release.establishing()) {
                ing_sess->reestablishMbstfResult(context_data, false);
            } else if (is_patch) {
                ing_sess->queueReleaseProgress(context_data);
                /* An update that the MBSTF did not answer may or may not have been applied, which the MBSTF is asked.
                   Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.5.1. */
                if (!context_data->release.active()) ing_sess->retrieveFromMbstf(context_data);
            }
        }
        /* Only an MBSTF PATCH can be what a waiting update waits for. */
        if (is_patch) ing_sess->noteUpdateOutcome(ids->second, false, ProblemCause::UNSPECIFIED_NF_FAILURE, std::nullopt);
    } catch (const std::out_of_range &) {
    }
}

static std::string update_failure_cause(const fiveg_mag_reftools::ProblemCause *cause, const std::optional<CJson> &detail)
{
    // As recordDistSessionFailure() reports a create's: the MB-SMF's own cause where it kept one.
    if (detail.has_value()) {
        CJson cause_node = detail->getObjectItemCaseSensitive("cause");
        if (!cause_node.isNull() && cause_node.isString()) return std::string(cause_node);
    }
    return cause ? cause->cause() : ProblemCause::INBOUND_SERVER_ERROR.cause();
}

void UserDataIngSession::finishPendingUpdate()
{
    PendingUpdate pending(std::move(*m_pendingUpdate));
    m_pendingUpdate.reset();

    const bool negotiated = mbsErrorHandlingNegotiated();
    size_t succeeded = 0;
    for (const auto &key : pending.keys) if (!pending.failures.count(key)) succeeded++;

    /* A mixed outcome is reported rather than rejected where MBSErrorHandling was negotiated, as for a
       create: TS 29.580 V18.8.0 clause 6.2.6.2.2, failedDistSessions, covers "the creation/update of at
       least one of the requested/targeted MBS Distribution Session(s)". Otherwise the update failed, and
       every change it made is undone, the accepted ones included. */
    const bool partial = !pending.failures.empty() && negotiated && succeeded > 0;
    for (const auto &key : pending.keys) {
        std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
        if (!context_data) continue;
        const bool undo = pending.failures.count(key) || (!pending.failures.empty() && !partial);
        if (undo) {
            restoreFromSnapshot(key, context_data, true);
        } else {
            context_data->preUpdateInfo.reset();
        }
    }

    if (pending.failures.empty() || partial) {
        Open5GSSBIStream stream;
        try {
            stream = std::move(Open5GSSBIStream(pending.streamId));
        } catch (std::runtime_error &ex) {
            return;
        }
        CJson body_json(json(false));
        if (partial) {
            auto sets = std::make_shared<reftools::mbsf::MbsDistSessFailureSets>();
            reftools::mbsf::MbsDistSessFailureSets::CausesType causes;
            for (const auto &[key, failure] : pending.failures) {
                auto entry = std::make_shared<reftools::mbsf::MbsDistSessFailure>();
                auto cause = std::make_shared<reftools::mbsf::DistSessionFailure>();
                cause->fromString(update_failure_cause(failure.cause ? &failure.cause.value() : nullptr,
                                                       failure.problemDetailJson));
                entry->setCause(cause);
                causes[key] = entry;
            }
            sets->setCauses(std::move(causes));
            body_json.set("failedDistSessions", sets->toJSON(false));
        }
        std::string body(body_json.serialise());
        std::optional<NfServer::InterfaceMetadata> api(g_nmbsf_userdataingsession_api_metadata);
        /* The update that was waiting for the MB-SMF and the MBSTF is answered as one that did not, unless it reports the Distribution Sessions that failed. */
        const updateresponse::Answer answer(updateresponse::answer(App::self().context()->updateResponseStyle,
                                                                   pending.request ? pending.request->headerValue("Prefer", std::string()) : std::string(),
                                                                   OGS_SBI_HTTP_STATUS_OK, partial));
        std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(
                pending.request && pending.request->uri() ? std::optional<std::string>(pending.request->uri()) : std::nullopt,
                answer.withContent ? std::optional<std::string>("application/json") : std::nullopt, generated(), hash().c_str(),
                App::self().context()->cacheControl.MBSUserServiceMaxAge, std::nullopt, api, App::self().mbsfAppMetadata()));
        ogs_assert(response);
        NfServer::populateUpdateResponse(response, body, answer);
        ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
        return;
    }

    /* One error. With MBSErrorHandling and every change refused for differing causes, the causes are
       given per Distribution Session, as for a create; otherwise the first refusal is answered. */
    std::set<std::string> distinct;
    for (const auto &[key, failure] : pending.failures) {
        distinct.insert(update_failure_cause(failure.cause ? &failure.cause.value() : nullptr, failure.problemDetailJson));
    }
    if (negotiated && distinct.size() > 1) {
        Open5GSSBIStream stream;
        try {
            stream = std::move(Open5GSSBIStream(pending.streamId));
        } catch (std::runtime_error &ex) {
            return;
        }
        auto sets = std::make_shared<reftools::mbsf::MbsDistSessFailureSets>();
        reftools::mbsf::MbsDistSessFailureSets::CausesType causes;
        for (const auto &[key, failure] : pending.failures) {
            auto entry = std::make_shared<reftools::mbsf::MbsDistSessFailure>();
            auto cause = std::make_shared<reftools::mbsf::DistSessionFailure>();
            cause->fromString(update_failure_cause(failure.cause ? &failure.cause.value() : nullptr, failure.problemDetailJson));
            entry->setCause(cause);
            causes[key] = entry;
        }
        sets->setCauses(std::move(causes));
        CJson problem(sets->toJSON(false));
        problem.set("title", CJson::newString("MBS Distribution Session creation/update failed"));
        problem.set("status", CJson::newNumber(OGS_SBI_HTTP_STATUS_BAD_REQUEST));
        problem.set("detail", CJson::newString(std::format("none of the {} targeted MBS Distribution Session(s) "
                                                           "could be updated, and their causes differ",
                                                           pending.failures.size())));
        std::optional<NfServer::InterfaceMetadata> api(g_nmbsf_userdataingsession_api_metadata);
        std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, "application/problem+json",
                                                                           std::nullopt, std::nullopt, 0, std::nullopt,
                                                                           api, App::self().mbsfAppMetadata()));
        NfServer::populateResponse(response, problem.serialise(), OGS_SBI_HTTP_STATUS_BAD_REQUEST);
        ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
        return;
    }

    const auto &[first_key, first] = *pending.failures.begin();
    std::string error;
    if (first.problemDetailJson.has_value()) {
        CJson detail_node = first.problemDetailJson->getObjectItemCaseSensitive("detail");
        if (!detail_node.isNull() && detail_node.isString()) error = std::string(detail_node);
    }
    if (error.empty()) error = std::format("MBS Distribution Session [{}] could not be updated", first_key);
    sendDownstreamRefusal(pending.streamId, negotiated, first.cause, first.problemDetailJson, error);
}

bool UserDataIngSession::mbsErrorHandlingNegotiated() const
{
    /* TS 29.580 V18.8.0 table 6.2.8-1 numbers MBSErrorHandling 3, so bit 3 (value 4) of the negotiated
       bitmask. The encoding is TS 29.571's SupportedFeatures: each hex character carries four features
       and the last character carries features 1 to 4, which is the only character this API can use. */
    const auto &supp_feat = m_MBSUserDataIngSession->getSuppFeat();
    if (!supp_feat.has_value() || supp_feat->empty()) return false;
    char last = supp_feat->back();
    unsigned mask = 0;
    if (last >= '0' && last <= '9') mask = (unsigned)(last - '0');
    else if (last >= 'a' && last <= 'f') mask = (unsigned)(last - 'a' + 10);
    else if (last >= 'A' && last <= 'F') mask = (unsigned)(last - 'A' + 10);
    return (mask & 0x4) != 0;
}

bool UserDataIngSession::mbsEventsExtNegotiated() const
{
    /* TS 29.580 V18.8.0 table 6.2.8-1 numbers MBSEventsExt 2, so bit 2 (value 2) of the negotiated
       bitmask, read the same way as mbsErrorHandlingNegotiated() above. */
    const auto &supp_feat = m_MBSUserDataIngSession->getSuppFeat();
    if (!supp_feat.has_value() || supp_feat->empty()) return false;
    char last = supp_feat->back();
    unsigned mask = 0;
    if (last >= '0' && last <= '9') mask = (unsigned)(last - '0');
    else if (last >= 'a' && last <= 'f') mask = (unsigned)(last - 'a' + 10);
    else if (last >= 'A' && last <= 'F') mask = (unsigned)(last - 'A' + 10);
    return (mask & 0x2) != 0;
}

bool UserDataIngSession::mbsPatchEnhNegotiated() const
{
    /* TS 29.580 V18.8.0 table 6.2.8-1 numbers MBSPatchEnh 4, so bit 4 (value 8) of the negotiated bitmask, read the
       same way as mbsErrorHandlingNegotiated() above. */
    const auto &supp_feat = m_MBSUserDataIngSession->getSuppFeat();
    if (!supp_feat.has_value() || supp_feat->empty()) return false;
    char last = supp_feat->back();
    unsigned mask = 0;
    if (last >= '0' && last <= '9') mask = (unsigned)(last - '0');
    else if (last >= 'a' && last <= 'f') mask = (unsigned)(last - 'a' + 10);
    else if (last >= 'A' && last <= 'F') mask = (unsigned)(last - 'A' + 10);
    return (mask & 0x8) != 0;
}

static bool is_mbstf_create_request(const ogs_sbi_request_t *request)
{
    if (!request) return false;
    const ogs_sbi_header_t &h = request->h;
    if (!h.method || ogs_strcasecmp(h.method, OGS_SBI_HTTP_METHOD_POST) != 0) return false;
    if (!h.service.name || std::string(h.service.name) != "nmbstf-distsession") return false;
    if (!h.resource.component[0] || std::string(h.resource.component[0]) != "dist-sessions") return false;
    return !h.resource.component[1];
}

void UserDataIngSession::registerDistSessionEstFailure(ogs_sbi_xact_t *xact, const std::string &reason)
{
    std::shared_ptr<UserDataIngDistSessId> ids = nullptr;

    /* Only the Nmb2 creation of a Distribution Session can fail to establish one. A transaction for
       any other request on that API reaching here would report a failure that did not happen, so the
       request the transaction carries is what decides, not the caller. */
    if (!xact || !is_mbstf_create_request(xact->request)) return;

    {
        std::lock_guard<decltype(s_registry_mutex)> lock(s_registry_mutex);
        auto it = s_xactRegistry.find(xact);
        if (it != s_xactRegistry.end()) {
            ids = it->second;
        }
    }
    if (!ids) return;
    registerDistSessionEstFailure(ids, reason);
}

void UserDataIngSession::registerDistSessionEstFailure(const std::shared_ptr<UserDataIngDistSessId> &ids, const std::string &reason)
{
    try {
        std::shared_ptr<UserDataIngSession> ing_sess = locate(ids->first);
        /* The event is recorded whatever was negotiated. Whether it may be sent is decided where it
           is sent, in UserDataIngStatSubsc::makeEventNotifications(), because that is what the
           obligation is about and because every event carrying an applicability needs the same
           check. */
        std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids->second);
        if (context_data && context_data->distributionSessionInfo) {
            context_data->distributionSessionInfo->registerEvent(SubscribedEvents::DIST_SESS_EST_FAILURE, reason);
        }
    } catch (const std::out_of_range &e) {
        std::ostringstream err;
        err << "MBS User Data Ingest Session [" << ids->first << "] does not exist.";
        ogs_error("%s", err.str().c_str());
    }
}

void UserDataIngSession::recordDistSessionFailure(const std::string &dist_session_info_key,
                                                  const std::shared_ptr<ContextData> &context_data)
{
    /* The cause is relayed from what the MB-SMF said rather than re-derived, which is what the feature
       asks for: TS 29.580 V18.8.0 table 6.2.8-1 lists "Support of the missing MBS Session related error
       handling procedures to enable end-to-end relaying of errors" among MBSErrorHandling's
       functionalities. */
    auto failure = std::make_shared<reftools::mbsf::MbsDistSessFailure>();
    auto cause = std::make_shared<reftools::mbsf::DistSessionFailure>();

    std::string cause_str;
    if (context_data->mbsmfProblemDetailJson.has_value()) {
        CJson cause_node = context_data->mbsmfProblemDetailJson->getObjectItemCaseSensitive("cause");
        if (!cause_node.isNull() && cause_node.isString()) cause_str = std::string(cause_node);
    }
    if (!cause_str.empty()) {
        cause->fromString(cause_str);
    } else {
        /* No Nmbsf cause from the MB-SMF (none sent, or one this API does not define, which is removed
           before this point). The cause the MBSF itself gave this failure is used, the one its error
           response carries, so the two agree; "OTHER" is no DistSessionFailure value. Review on
           5G-MAG/rt-mbs-function#49 asked for INBOUND_SERVER_ERROR here, the cause the MBSF gives an
           MB-SMF failure. */
        cause->fromString(context_data->mbsmfProblemCause ? context_data->mbsmfProblemCause->cause()
                                                          : ProblemCause::INBOUND_SERVER_ERROR.cause());
    }
    failure->setCause(cause);
    /* A service area that no single MB-SMF covers is returned as the groups that each can serve.
       Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.2. */
    if (areagroups::carriesGroups(cause->getString()) && context_data->MBSSession) {
        std::shared_ptr<reftools::mbsf::ReducedMbsServArea> groups = areagroups::reducedAreaOf(context_data->MBSSession->getRefusedAreaGroups());
        if (groups) failure->setRedMbsServArea(groups);
    }
    m_failedDistSessions[dist_session_info_key] = failure;
}

void UserDataIngSession::recordDistSessionFailure(const std::string &dist_session_info_key, const std::string &cause_str)
{
    auto failure = std::make_shared<reftools::mbsf::MbsDistSessFailure>();
    auto cause = std::make_shared<reftools::mbsf::DistSessionFailure>();
    cause->fromString(cause_str);
    failure->setCause(cause);
    m_failedDistSessions[dist_session_info_key] = failure;
}

void UserDataIngSession::attachFailedDistSessions()
{
    if (m_failedDistSessions.empty()) return;

    auto sets = std::make_shared<reftools::mbsf::MbsDistSessFailureSets>();
    reftools::mbsf::MbsDistSessFailureSets::CausesType causes;
    for (const auto &[key, failure] : m_failedDistSessions) causes[key] = failure;
    sets->setCauses(std::move(causes));
    m_MBSUserDataIngSession->setFailedDistSessions(sets);
}

void UserDataIngSession::attachReducedServiceAreas()
{
    /* The MB-SMF may accept only part of a requested MBS Service Area and keep the rest. Where it does,
       the consumer is told which sessions were narrowed and to what.

       TS 29.580 V18.8.0 clause 6.2.6.2.2, redMbsServAreaInfo: “Contains the MBS Distribution Session(s) for which the provided MBS Service Area was only partially accepted by the MB-SMF and the corresponding retained (reduced) MBS Service Area.”

       Keyed by the consumer's own map key, as the same row requires, so a session can be identified.
       The read-back this uses was added earlier and had no consumer until now. */
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);

    MBSUserDataIngSession::RedMbsServAreaInfoType::value_type areas;
    for (const auto &[key, context_data] : m_distributionSessionInfos) {
        if (!context_data || !context_data->MBSSession) continue;
        std::shared_ptr<MbsServiceArea> reduced = context_data->MBSSession->getReducedServiceArea();
        if (!reduced) continue;
        auto entry = std::make_shared<reftools::mbsf::ReducedMbsServArea>();
        entry->setReducedMbsServArea(reduced);
        areas[key] = entry;
    }
    if (areas.empty()) return;
    m_MBSUserDataIngSession->setRedMbsServAreaInfo(std::move(areas));
}

bool UserDataIngSession::handleFailedMBSSession()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);

    /* Only the Distribution Sessions this request asked for count. On an update the ingest session
       also holds sessions created by earlier requests, which were not requested/targeted now and must
       neither be counted as successes nor rolled back. Every context a request creates shares the
       stream that request arrived on, and the first failure identifies it. */
    std::shared_ptr<ContextData> first_failed;
    for (const auto &[key, context_data] : m_distributionSessionInfos) {
        if (context_data->MBSSessionStatus == MBSSessionState::FAILED) { first_failed = context_data; break; }
    }
    if (!first_failed) return false;
    const ogs_pool_id_t this_request = first_failed->streamId;

    std::vector<std::string> failed_keys;
    std::vector<std::string> this_request_keys;
    size_t succeeded = 0;
    for (const auto &[key, context_data] : m_distributionSessionInfos) {
        if (context_data->streamId != this_request) continue;
        this_request_keys.push_back(key);
        if (context_data->MBSSessionStatus == MBSSessionState::FAILED) failed_keys.push_back(key);
        else if (context_data->MBSSessionStatus == MBSSessionState::CREATED) succeeded++;
    }

    /* Not read from the request: an update is answered before the MB-SMF has replied for the sessions
       it adds, so by the time a failure arrives here that request and its stream may already be gone,
       and parsing it read freed memory. */
    const bool is_create = !m_createAnswered;

    const bool error_handling = mbsErrorHandlingNegotiated();
    for (const auto &key : failed_keys) {
        std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
        if (context_data) recordDistSessionFailure(key, context_data);
    }

    /* A mixed outcome is reported rather than rejected, so the sessions that were created stay created.
       TS 29.580 V18.8.0 clause 6.2.6.2.2, failedDistSessions: “This attribute may be present only in responses from the MBSF and only when the creation/update of at least one of the requested/targeted MBS Distribution Session(s) failed and the creation/update of at least one of the requested/targeted MBS Distribution Session(s) succeeded.”
       Gated on the feature having been negotiated: a consumer that did not ask for MBSErrorHandling
       cannot be told which sessions failed, so it gets one error below. */
    if (error_handling && succeeded > 0) {
        for (const auto &key : failed_keys) {
            removeDistributionSessionInfo(key);
            m_MBSUserDataIngSession->removeMbsDisSessInfos(key);
        }
        ogs_info("%zu MBS Distribution Session(s) failed and %zu succeeded; reporting the failures in "
                 "failedDistSessions", failed_keys.size(), succeeded);
        /* The MBSTF step starts only once every remaining session is created, and it was waiting on
           checkIfAllMBSSessionCreated(), which the failures had made false. Nothing asked again after
           they were removed, so the created sessions never reached the MBSTF and the request was never
           answered. They are all created now. */
        sendMbstfRequests();
        return false;
    }

    /* One error, not one per failed session.

       RFC 9110 section 15: “A single request can have multiple associated responses: zero or more "interim" (non-final) responses with status codes in the "informational" (1xx) range, followed by exactly one "final" response with a status code in one of the other ranges.”

       Where every requested session failed and the consumer negotiated MBSErrorHandling, their causes
       may differ, and the MBS problem details carry them per session.
       TS 29.580 V18.8.0 table 6.2.6.4.1-1, MbsDistSessFailureSets: “This attribute shall be present only when the cause of the MBS Distribution Session creation/update failure is not the same for all the requested/targeted MBS Distribution Session(s) within the MBS User Data Ingest Session.”
       and, in the same row: “When this data type is present, the "cause" attribute of the ProblemDetails data type shall not be present as the value of the "causes" attribute of this data type replaces the value of the "cause" attribute of the ProblemDetails data type.”
       Where they share one cause, that cause is answered on its own, as before. */
    std::set<std::string> distinct_causes;
    for (const auto &[key, failure] : m_failedDistSessions) {
        const auto &cause = failure ? failure->getCause() : nullptr;
        distinct_causes.insert(cause ? cause->getString() : std::string());
    }

    if (error_handling && distinct_causes.size() > 1) {
        sendDistSessionFailures(first_failed);
    } else {
        UserDataIngDistSessId *ids = new UserDataIngDistSessId(first_failed->ingSessionId, first_failed->distSessionInfoKey);
        populateAndSendError(ids, first_failed->mbsmfProblemCause, first_failed->mbsmfProblemDetailJson);
    }
    for (const auto &key : failed_keys) {
        if (key == first_failed->distSessionInfoKey) continue;
        ogs_warn("MBS Distribution Session [%s] also failed; covered by the one answer already sent", key.c_str());
    }

    /* The request failed, so nothing it created may remain. TS 29.580 gives no partial result without
       MBSErrorHandling, and none where every session failed. A create is undone by deleting the ingest
       session, whose destructor releases every MB-SMF session it holds. An update is undone only as far
       as its own additions: deleting the ingest session there destroyed the sessions earlier requests
       had created, which this request never touched. */
    if (is_create) return true;
    for (const auto &key : this_request_keys) {
        removeDistributionSessionInfo(key);
        m_MBSUserDataIngSession->removeMbsDisSessInfos(key);
    }
    return false;
}


bool UserDataIngSession::checkIfAllMBSSessionResponsesReceived()
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (dist_sess_info.second->release.holdsNothing()) continue;
        if (dist_sess_info.second->MBSSessionStatus != MBSSessionState::CREATED &&
            dist_sess_info.second->MBSSessionStatus != MBSSessionState::FAILED) {
            return false;
        }
    }
    return true;
}

void UserDataIngSession::setMBSTFDistSessionDeletedFlag(const std::string &dist_session_id)
{
    ogs_debug("Deleted Dist Session %s on MBSTF", dist_session_id.c_str());

    /* getFromRegistry() answers nullptr for an identifier it does not hold, and the dereference
       that followed ended the process. The identifier reaching here comes from the MBSTF's
       response, so it is whatever was asked about, including one this MBSF has stopped tracking:
       an update that rebuilds a Distribution Session leaves the old identifier registered nowhere,
       and the delete that follows is answered 404 by the MBSTF and brought the MBSF down on the
       way back. There is nothing to mark deleted for a session this MBSF no longer holds. */
    std::shared_ptr<UserDataIngDistSessId> ids = getFromRegistry(dist_session_id);
    if (!ids) {
        ogs_error("MBSTF Distribution Session [%s] is not one this MBSF holds, nothing to mark deleted",
                  dist_session_id.c_str());
        return;
    }

    std::shared_ptr<UserDataIngSession> ing_sess;
    try {
        ing_sess = find(ids->first);
    } catch (const std::out_of_range &e) {
        /* find() throws rather than returning null, and the throw would leave this function, leave
           the event handler that called it, and end the process through std::terminate(). */
        log_missing_ing_session(ids->first);
        removeFromRegistry(dist_session_id);
        return;
    }
    if (!ing_sess) return;

    std::shared_ptr<ContextData> context_data = getContextData(ids);
    if (context_data && context_data->release.active() && ing_sess->teardownRequested()) {
        /* The whole Ingest Session is being taken down: the usual teardown below has the Distribution Session, which is released with the rest. */
        std::lock_guard<decltype(ing_sess->m_distSessInfosMutex)::element_type> lock(*ing_sess->m_distSessInfosMutex);
        context_data->release.abandon();
    }
    if (context_data && context_data->release.stage() == sessionrelease::Stage::RELEASING_MBSTF && !context_data->markForDeletion) {
        /* Step 4c is done: the MBSTF has released the Distribution Session and has stopped ingesting. Step 4d follows, the release of the resources at the
           MB-SMF, and the MBSF is INACTIVE once that is done. The Distribution Session stays provisioned.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.1. */
        removeFromRegistry(dist_session_id);
        ing_sess->releaseMbstfEnded(context_data);
        return;
    }
    if (context_data) {
        context_data->MBSTFDistSessionDeleted = true;
        if (context_data->MBSSession) {
            ogs_debug("Deleting MBS Session for Dist Session %s", dist_session_id.c_str());
            context_data->MBSSession->deleteSessionFor(UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey), true);
        }
        // dist_session_id, this function's own parameter, is already the registry key; no field lookup is
        // needed. removeDistributionSessionInfo() is keyed by distSessionInfoKey rather than by the
        // ingSessionId UUID, and erase() by the wrong key no-ops silently, so passing the wrong one here
        // would leave the session in s_distSessionIdRegistry and m_distributionSessionInfos and never drop
        // the UserDataIngSession's last shared_ptr. Its MbsSessionId and SSM address would then stay in
        // Context::m_mbsSessionIds for the life of the process, and the next create reusing that SSM would
        // trip Context::addMbsSessionId's "Attempt to insert duplicate" warning.
        if (context_data->markForDeletion) {
            removeFromRegistry(dist_session_id);
            ing_sess->removeDistributionSessionInfo(context_data->distSessionInfoKey);
            /* As in setMBSSessionDeleted(): announce the removal of a Distribution Session of a live Ingest Session. */
            if (ing_sess->m_deleteRequests.empty() && !ing_sess->m_removalRequested) ing_sess->configureUserServiceAnnouncementBundler();
            return;
        }
    }
    // deleteUserDataIngSession() is deliberately not called here. setMBSSessionDeleted() is the
    // authoritative "whole ingest session torn down" trigger: it sends the deferred DELETE responses
    // queued in m_deleteRequests before destroying the session, gated on
    // checkIfAllMBSSessionDeletionsReceived(). A normal delete fires both this function, for the MBSTF
    // distribution session, and setMBSSessionDeleted(), for the MB-SMF MBS Session, against the same
    // logical session; destroying the UserDataIngSession from here would race the two and can win,
    // leaving setMBSSessionDeleted() unable to send its queued response and the client's DELETE
    // waiting for one that can no longer come. checkIfAllMBSTFDistSessionDeleted() still runs for its
    // s_distSessionIdRegistry cleanup, and omits the same call for the same reason.
    ing_sess->checkIfAllMBSTFDistSessionDeleted();
}

void UserDataIngSession::populateAndSendError(UserDataIngDistSessId *ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause, const std::optional<CJson> &problem_detail_json)
{

    std::shared_ptr<UserDataIngDistSessId> ids_ptr(ids);
    std::shared_ptr<ContextData> context_data = getContextData(ids_ptr);

    std::optional<NfServer::InterfaceMetadata> api(std::nullopt);

    std::shared_ptr<Open5GSSBIRequest> request = context_data->request;
    Open5GSSBIStream stream;
    try {
        stream = std::move(Open5GSSBIStream(context_data->streamId));
    } catch (std::runtime_error &ex) {
        /* Stream doesn't exist, so nowhere to send the error */
        return;
    }
    Open5GSSBIServer server(stream.server());
    Open5GSSBIMessage message;

    try {
            message.parseHeader(*request);
    } catch (std::exception &ex) {
       ogs_error("Failed to parse headers");
       return;
    }

    removeDistributionSessionInfos(*ids);

    std::ostringstream err;

    // An upstream problem detail is preferred over print_mbs_session_error(), whose message is
    // hardcoded to "already exists in the MBS System". That wording fits a client's Create clashing
    // with an existing session or TMGI, but not the other failures reaching this function: an MB-SMF
    // Create timeout, or a 403 or other rejection whose detail arrived on the wire in
    // problem_detail_json. The fallback is kept for a bare timeout carrying no problem_details, the
    // one remaining case the hardcoded wording still describes.
    std::string error;
    if (problem_detail_json.has_value()) {
        CJson detail_node = problem_detail_json->getObjectItemCaseSensitive("detail");
        if (!detail_node.isNull() && detail_node.isString()) {
            error = std::string(detail_node);
        }
    }
    if (error.empty()) {
        error = print_mbs_session_error(context_data);
    }

    bool negotiated = false;
    try {
        negotiated = locate(ids_ptr->first)->mbsErrorHandlingNegotiated();
    } catch (const std::out_of_range &) {
        negotiated = false;
    }
    sendDownstreamRefusal(context_data->streamId, negotiated, cause, problem_detail_json, error);
}


void UserDataIngSession::sendDownstreamRefusal(ogs_pool_id_t stream_id, bool negotiated,
                                               const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                                               const std::optional<CJson> &problem_detail_json, const std::string &error)
{
    Open5GSSBIStream stream;
    try {
        stream = std::move(Open5GSSBIStream(stream_id));
    } catch (std::runtime_error &ex) {
        return;
    }

    /* Where the MB-SMF named a cause of its own, relay it rather than flatten it to a generic one.
       Table 6.2.7.3-1's MBS application errors are exactly the kind this carries, and four of the six
       are names TS 29.532 also uses, so a relay preserves them without a translation table.

       TS 29.580 V18.8.0 table 6.2.8-1, MBSErrorHandling: “Support of the missing MBS Session related error handling procedures to enable end-to-end relaying of errors.”

       Gated on the feature: a consumer that did not negotiate MBSErrorHandling is answered with the
       generic causes it was written against. */
    std::string relay_cause;
    int relay_status = 0;
    if (problem_detail_json.has_value()) {
        CJson cause_node = problem_detail_json->getObjectItemCaseSensitive("cause");
        if (!cause_node.isNull() && cause_node.isString()) relay_cause = std::string(cause_node);
        CJson status_node = problem_detail_json->getObjectItemCaseSensitive("status");
        if (!status_node.isNull() && status_node.isNumber()) relay_status = (int)(double)status_node;
    }
    bool relay = false;
    if (!relay_cause.empty() && relay_status >= 400 && relay_status <= 599) {
        relay = negotiated;
    }

    /* A refusal the MB-SMF gave with no cause this API defines (UNKNOWN_TMGI, say, which is removed before
       this point) is still a refusal of what the consumer asked for, so its status and detail are relayed
       and the cause is left out. INBOUND_SERVER_ERROR would misdescribe it.

       TS 29.500 V18.10.0 table 5.2.7.2-1, INBOUND_SERVER_ERROR: “The request is rejected due to the receipt of an 5xx error from an inbound server”

       TS 29.501 V18.7.0 clause 4.8.2: “All the application error causes supported by an API should be defined in a specific clause "Application Errors" under the "Error Handling" clause specified for the API.”

       Limited to 400, 403 and 404, the error statuses the POST, PUT and PATCH response tables of
       TS 29.580 V18.8.0 list for ProblemDetailsMBS. Not gated on MBSErrorHandling: no cause is relayed,
       and the cause it replaces is wrong for any consumer. Review on 5G-MAG/rt-mbs-function#49. */
    const bool relay_status_only = !relay && relay_cause.empty() &&
                                   (relay_status == OGS_SBI_HTTP_STATUS_BAD_REQUEST ||
                                    relay_status == OGS_SBI_HTTP_STATUS_FORBIDDEN ||
                                    relay_status == OGS_SBI_HTTP_STATUS_NOT_FOUND);

    if (relay) {
        ogs_assert(true == Open5GSSBIServer::sendError(stream, relay_status, std::nullopt,
                                                       "MBS Distribution Session failure", error.c_str(),
                                                       relay_cause.c_str()));
    } else if (relay_status_only) {
        ogs_assert(true == Open5GSSBIServer::sendError(stream, relay_status, std::nullopt,
                                                       "MBS Distribution Session failure", error.c_str(),
                                                       nullptr));
    } else if (cause.has_value()) {
        ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, cause.value(), error.c_str()));

    } else {

        ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::INBOUND_SERVER_ERROR, error.c_str()));

    }
}

void UserDataIngSession::sendDistSessionFailures(const std::shared_ptr<ContextData> &context_data)
{
    /* The status: table 6.2.7.3-1 gives each named cause its own, and with differing causes no one of
       them describes the whole. 400 is the status the POST response table lists first for
       ProblemDetailsMBS, and the reviewer's suggestion; it is a choice, not something a clause fixes. */
    Open5GSSBIStream stream;
    try {
        stream = std::move(Open5GSSBIStream(context_data->streamId));
    } catch (std::runtime_error &ex) {
        return;
    }
    std::optional<NfServer::InterfaceMetadata> api(g_nmbsf_userdataingsession_api_metadata);
    std::shared_ptr<Open5GSSBIResponse> response(NfServer::newResponse(std::nullopt, "application/problem+json",
                                                                       std::nullopt, std::nullopt, 0, std::nullopt,
                                                                       api, App::self().mbsfAppMetadata()));
    auto sets = std::make_shared<reftools::mbsf::MbsDistSessFailureSets>();
    reftools::mbsf::MbsDistSessFailureSets::CausesType causes;
    for (const auto &[key, failure] : m_failedDistSessions) causes[key] = failure;
    sets->setCauses(std::move(causes));

    CJson problem(sets->toJSON(false));
    problem.set("title", CJson::newString("MBS Distribution Session creation/update failed"));
    problem.set("status", CJson::newNumber(OGS_SBI_HTTP_STATUS_BAD_REQUEST));
    problem.set("detail", CJson::newString(std::format("none of the {} requested MBS Distribution Session(s) "
                                                       "could be created, and their causes differ",
                                                       m_failedDistSessions.size())));
    std::string body(problem.serialise());
    NfServer::populateResponse(response, body, OGS_SBI_HTTP_STATUS_BAD_REQUEST);
    ogs_assert(true == Open5GSSBIServer::sendResponse(stream, *response));
}


bool UserDataIngSession::tmgi(mb_smf_sc_tmgi_t *tmgi, const UserDataIngDistSessId &ids)
{
    bool tmgi_set = false;

    //const char *tmgi_repr = mb_smf_sc_tmgi_repr(tmgi);
    //char *plmn_id = ogs_plmn_id_to_string(&tmgi->plmn, buf);
    char *mcc = ogs_plmn_id_mcc_string(&tmgi->plmn);
    char *mnc = ogs_plmn_id_mnc_string(&tmgi->plmn);

    //std::shared_ptr<UserDataIngSession> ing_sess = find(ids.first);
    std::shared_ptr<UserDataIngSession> ing_sess = locate(ids.first);
    std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids.second);
    if (context_data && context_data->info) {
        if (tmgi) context_data->tmgi = tmgi;
        std::shared_ptr<Tmgi> mgi = nullptr;
        std::shared_ptr<PlmnId> plmn_id = nullptr;

        plmn_id.reset(new PlmnId());
        plmn_id->setMcc(std::string(mcc));
        plmn_id->setMnc(std::string(mnc));

        mgi.reset(new Tmgi());
        mgi->setMbsServiceId(std::string(tmgi->mbs_service_id));
        mgi->setPlmnId(plmn_id);

        /* TS 29.580 V18.8.0 clause 6.2.6.2.3, mbsSessionId NOTE 1: “If this attribute is absent, TMGI allocation shall be performed by the MBSF and this attribute may be present in the HTTP POST response to the corresponding MBS User Data Ingest session creation request and contain the allocated TMGI value.”
           The same note requires it, if available, in the PUT/PATCH response, so an absent mbsSessionId
           is created to carry the TMGI rather than the TMGI being dropped. */
        std::optional<std::shared_ptr< MbsSessionId > > mbs_sess_id = context_data->info->getMbsSessionId();
        if (mbs_sess_id.has_value() && mbs_sess_id.value()) {
            mbs_sess_id.value()->setTmgi(mgi);
        } else {
            std::shared_ptr< MbsSessionId > sess_id(new MbsSessionId());
            sess_id->setTmgi(mgi);
            context_data->info->setMbsSessionId(sess_id);
        }
        tmgi_set = true;
    }

    //ogs_info(" TMGI [%s], SERVICE ID [%s], PLMN [%s], MCC [%s], MNC [%s]", tmgi_repr, tmgi->mbs_service_id, ogs_plmn_id_to_string(&tmgi->plmn, buf), ogs_plmn_id_mcc_string(&tmgi->plmn), ogs_plmn_id_mnc_string(&tmgi->plmn));
    ogs_free(mcc);
    ogs_free(mnc);

    return tmgi_set;

}

bool UserDataIngSession::tmgiAllocatedBeforeSession(const UserDataIngDistSessId &ids)
{
    std::shared_ptr<UserDataIngSession> ing_sess = locate(ids.first);
    if (!ing_sess) return false;
    const std::shared_ptr<ContextData> context_data = ing_sess->getDistributionSessionInfoData(ids.second);
    return context_data && context_data->MBSSession && context_data->MBSSession->tmgiAllocatedFirst();
}

void UserDataIngSession::requiresUserServiceAnnouncement()
{
    const std::shared_ptr<reftools::mbsf::MBSUserDataIngSession> &mbs_user_data_ing_session = getMBSUserIngSession();

    const std::string &user_service_id = mbs_user_data_ing_session->getMbsUserServId();
    try {
        const std::shared_ptr<UserService> user_service = UserService::find(user_service_id);
        // The bundle write is gated on the broader predicate, not on requiresUserServiceAnnouncement()
        // and an existing carousel channel. TS 26.517 cl.5.2.6 and TS 29.580 cl.6.1.6.2.2 define
        // VIA_MBS_5, VIA_MBS_DISTRIBUTION_SESSION and PASSED_BACK as three independent announcement
        // distribution modes over identical bundle content, and UserServiceAnnBundle and
        // setUserServiceAnnBundler() depend on no carousel channel. Gating on the narrower pair would
        // leave a service declaring VIA_MBS_5 or PASSED_BACK alone with no bundle written at all, and
        // MBS-5 discovery and retrieval for it answering 204 permanently. The carousel-specific
        // bookkeeping below stays on the narrower predicate, which is correctly scoped for it.
        // code-derived: no clause requires this particular gating, only that all three modes are served.
        if(user_service->requiresUserServiceAnnouncementBundle()) {
            setUserServiceAnnBundler();
        }
        if(user_service->requiresUserServiceAnnouncement()) {
            const std::shared_ptr<UserServiceAnnChannel> &ann_channel = App::self().context()->userServiceAnnouncementChannel();
            if(ann_channel) {
                //ann_channel->addUserDataIngSession(user_data_ing_session);
                resetCarouselObject();
                includedInCarouselObjectManifest(false);
                resetUserSerAdReported();
            }
        }
    } catch (std::exception &ex) {
       ogs_error("Unable to find the User Service [%s]", user_service_id.c_str());
    }
}

void UserDataIngSession::configureUserServiceAnnouncementBundler()
{
    const std::shared_ptr<reftools::mbsf::MBSUserDataIngSession> &mbs_user_data_ing_session = getMBSUserIngSession();

    const std::string &user_service_id = mbs_user_data_ing_session->getMbsUserServId();
    try {
        const std::shared_ptr<UserService> user_service = UserService::find(user_service_id);
        /* The announcement is made as soon as a Distribution Session is advertised and describes the ones that are.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
        if (!user_service || !checkIfAnyMBSDistributionSessionAdvertised()) return;

        // Uses the broader announcement predicate for the same reason as
        // requiresUserServiceAnnouncement() above; see its comment.
        if(user_service->requiresUserServiceAnnouncementBundle()) {
            setUserServiceAnnBundler();
        }
        if(user_service->requiresUserServiceAnnouncement()) {
            const std::shared_ptr<UserServiceAnnChannel> &ann_channel = App::self().context()->userServiceAnnouncementChannel();
            if(ann_channel /*&& !user_data_ing_session->getUserServiceAnnBundler()*/) {
                resetCarouselObject();
                includedInCarouselObjectManifest(false);
                resetUserSerAdReported();
            }
        }
    } catch (std::exception &ex) {
       ogs_error("Unable to find the User Service [%s]", user_service_id.c_str());
    }

}

UserDataIngSession &UserDataIngSession::setUserServiceAnnBundler()
{
    if (m_userServiceAnnBundle) {
        m_userServiceAnnBundle->rebuildBundle();
    } else {
        m_userServiceAnnBundle.reset(new UserServiceAnnBundle(weak_from_this().lock()));
    }
    return *this;
}

std::shared_ptr< ObjDistributionOperatingMode > UserDataIngSession::getOperatingMode(const std::shared_ptr<MBSDistributionSessionInfo> &info)
{
    std::optional<std::shared_ptr< ObjectDistrMethInfo > > obj_dist_method_info = info->getObjDistrInfo();
    if (obj_dist_method_info.has_value()) {
        std::shared_ptr< ObjectDistrMethInfo > dist_method_info = obj_dist_method_info.value();
        return dist_method_info->getOperatingMode();
    }
    return nullptr;
}

std::shared_ptr< ObjAcquisitionMethod > UserDataIngSession::getAcquisitionMethod(const std::shared_ptr<MBSDistributionSessionInfo> &info)
{
    std::optional<std::shared_ptr< ObjectDistrMethInfo > > obj_dist_method_info = info->getObjDistrInfo();
    if (obj_dist_method_info.has_value()) {
        std::shared_ptr< ObjectDistrMethInfo > dist_method_info = obj_dist_method_info.value();
        return dist_method_info->getObjAcqMethod();
    }
    return nullptr;
}

std::optional<std::string> UserDataIngSession::getObjectIngestUrl(const std::shared_ptr<MBSDistributionSessionInfo> &info)
{
    std::optional<std::shared_ptr< ObjectDistrMethInfo > > obj_dist_method_info = info->getObjDistrInfo();
    if (obj_dist_method_info.has_value()) {
        std::shared_ptr< ObjectDistrMethInfo > dist_method_info = obj_dist_method_info.value();
        return dist_method_info->getObjIngUri();
    }
    return std::nullopt;
}

std::optional<std::string> UserDataIngSession::objectIngestBaseUrl(const std::string &key)
{
    std::shared_ptr<UserDataIngSession::ContextData> context_data = getDistributionSessionInfoData(key);
    if(!context_data || !context_data->distSession) return std::nullopt;
    return getObjectIngestBaseUrl(context_data->distSession);
}


std::optional<std::string> UserDataIngSession::getObjectIngestBaseUrl(const std::shared_ptr<reftools::mbsf::DistSession> &session)
{
    std::optional<std::shared_ptr< reftools::mbsf::ObjDistributionData > > obj_distribution_data =  session->getObjDistributionData();
    if (!obj_distribution_data || !*obj_distribution_data) return std::nullopt;

    return obj_distribution_data.value()->getObjIngestBaseUrl();

}

std::optional<std::string> UserDataIngSession::objectAcquisitionIdPush(const std::string &key)
{
    std::shared_ptr<UserDataIngSession::ContextData> context_data = getDistributionSessionInfoData(key);
    if(!context_data || !context_data->distSession) return std::nullopt;
    return getObjectAcquisitionIdPush(context_data->distSession);
}


std::optional<std::string> UserDataIngSession::getObjectAcquisitionIdPush(const std::shared_ptr<reftools::mbsf::DistSession> &session)
{
    std::optional<std::shared_ptr< reftools::mbsf::ObjDistributionData > > obj_distribution_data =  session->getObjDistributionData();
    if (!obj_distribution_data || !*obj_distribution_data) return std::nullopt;

    return obj_distribution_data.value()->getObjAcquisitionIdPush();

}



std::list<std::optional<std::string>, fiveg_mag_reftools::OgsAllocator<std::optional<std::string>>>
UserDataIngSession::getObjectAcquisitionIds(const std::shared_ptr<MBSDistributionSessionInfo> &info)
{
    std::optional<std::shared_ptr<ObjectDistrMethInfo>> obj_dist_method_info = info->getObjDistrInfo();
    if (obj_dist_method_info.has_value()) {
        std::shared_ptr< ObjectDistrMethInfo > dist_method_info = obj_dist_method_info.value();
        return dist_method_info->getObjAcqIds();
    }
    return {};
}

std::optional<std::string> UserDataIngSession::getObjectDistributionUrl(const std::shared_ptr<MBSDistributionSessionInfo> &info)
{
    std::optional<std::shared_ptr< ObjectDistrMethInfo > > obj_dist_method_info = info->getObjDistrInfo();
    if (obj_dist_method_info.has_value()) {
        std::shared_ptr< ObjectDistrMethInfo > dist_method_info = obj_dist_method_info.value();
        return dist_method_info->getObjDistrUri();
    }
    return std::nullopt;
}

void UserDataIngSession::pendingDeleteResponse(ogs_pool_id_t stream_id)
{
    std::lock_guard<decltype(m_deleteRequestsMutex)::element_type> lock(*m_deleteRequestsMutex);
    m_deleteRequests.push_back(stream_id);
}

bool UserDataIngSession::failPendingDeleteRequests(ogs_sbi_xact_t *xact, const ProblemCause &cause, const char *reason)
{
    if (!xact) return false;
    /* A request next to the Distribution Session is not a request of a consumer's DELETE. */
    if (asideRequest(xact)) return false;

    std::shared_ptr<UserDataIngDistSessId> ids(getFromRegistry(xact));
    if (!ids) return false;

    std::shared_ptr<UserDataIngSession> ing_sess;
    try {
        // locate(), not find(): the announcement channel's own Ingest Session is not in the
        // Context, for the reason given in setMBSSessionDeleted().
        ing_sess = locate(ids->first);
    } catch (const std::out_of_range &e) {
        return false;
    }
    if (!ing_sess) return false;

    std::lock_guard<decltype(ing_sess->m_deleteRequestsMutex)::element_type> lock(*ing_sess->m_deleteRequestsMutex);
    if (ing_sess->m_deleteRequests.empty()) return false;

    for (auto id : ing_sess->m_deleteRequests) {
        Open5GSSBIStream stream(id);
        if (!stream) continue;
        ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, cause, reason));
    }
    ing_sess->m_deleteRequests.clear();

    /* The Ingest Session stays. Whether the MBSTF deleted its Distribution Session is exactly
       what is not known here, and removing this side would leave a Distribution Session nothing
       refers to. s_distSessionIdRegistry keeps its entry, so a repeated DELETE issues the Nmb2
       delete again, which DELETE being idempotent is safe whether or not the first one arrived. */
    return true;
}

std::list<std::shared_ptr<DistributionSessionDesc>> UserDataIngSession::distributionSessionDescs()
{
    std::list<std::shared_ptr<DistributionSessionDesc>> distribution_session_descs = std::list<std::shared_ptr<DistributionSessionDesc>>();
    const bool broadcast_service = mbsUserService() && mbsUserService()->getMBSUserServiceType() == "BROADCAST";
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (const auto &dist_sess_info : m_distributionSessionInfos) {
        if (!dist_sess_info.second->distributionSessionInfo) continue;
        /* The announcement describes the Distribution Sessions that are ESTABLISHED or ACTIVE, and keeps the ones that were; one that the MBSF stopped after a
           severe error is left out.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
        if (!dist_sess_info.second->describedInAnnouncement()) continue;
        std::shared_ptr< DistributionSessionDesc > distribution_session_desc = dist_sess_info.second->distributionSessionInfo->populateDistributionSessionDesc( m_UserDataIngSessionId, dist_sess_info.first, broadcast_service);
        /* A Distribution Session that the MBSSF protects is announced with the security description that its key management gives.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.2. */
        if (distribution_session_desc) {
            const reftools::mbsf::MBSUserService::ExtServiceIdsType no_ids;
            MbssfService::self().announce(m_UserDataIngSessionId, mbsUserService() ? mbsUserService()->serviceIds() : no_ids, distribution_session_desc.get());
        }
        distribution_session_descs.push_back(std::move(distribution_session_desc));
    }
    return distribution_session_descs;

}

std::optional<std::list<std::shared_ptr<ServiceScheduleDesc>>>  UserDataIngSession::serviceScheduleDescs()
{
    if(!m_activePeriods) return std::nullopt;
    return m_activePeriods->serviceScheduleDescriptions();
}

void UserDataIngSession::serviceScheduleDescsUpdate(const std::shared_ptr<MBSUserDataIngSession> &mbs_user_data_ing_session)
{
    const std::optional<std::shared_ptr< reftools::mbsf::UserServiceDescription > > &user_service_description = mbs_user_data_ing_session->getMbsUserServiceAnmt();
    if (user_service_description.has_value()) {
        std::shared_ptr< reftools::mbsf::UserServiceDescription > user_service_desc = user_service_description.value();
        //std::optional<std::list<std::optional<std::shared_ptr< ServiceScheduleDescription > >
        reftools::mbsf::UserServiceDescription::ServiceScheduleDescriptionsType  service_schedule_descriptions = user_service_desc->getServiceScheduleDescriptions();
        if (service_schedule_descriptions.has_value()) {
            for(const auto &service_schedule_description : service_schedule_descriptions.value()) {
                 // ServiceScheduleDescriptionsType is std::optional<std::list<std::optional<...>>>: the
                 // outer has_value() above only clears the list itself, not each element's own optional
                 // (same generated-model shape as UserService.cc's fixed bug) -- guard it here too,
                 // matching the per-element check every other consumer of this shape already does
                 // (e.g. ExternalServiceArea.cc's "if (geo_area.has_value())").
                 if (!service_schedule_description.has_value()) continue;
                 const std::string &id = service_schedule_description.value()->getId();
                 {
                     std::lock_guard<decltype(m_serviceScheduleDescMutex)::element_type> lock(*m_serviceScheduleDescMutex);
                     auto it =  m_serviceScheduleDescs.find(id);
                     if (it !=  m_serviceScheduleDescs.end()) {
                         std::shared_ptr< ServiceScheduleDesc > schedule = it->second;
                         std::shared_ptr< reftools::mbsf::ServiceScheduleDescription > new_service_schedule_description = service_schedule_description.value();
                         std::shared_ptr< reftools::mbsf::ServiceScheduleDescription > current_service_schedule_description = schedule->serviceScheduleDescription();
                         if (*new_service_schedule_description == *current_service_schedule_description) {
                             continue;
                         } else {
                            schedule->changeServiceScheduleDescription(new_service_schedule_description);

                         }

                      }
                 }
            }
        }
    }
}

std::shared_ptr<UserServiceDesc> UserDataIngSession::userServiceDesc()
{
   std::shared_ptr<UserServiceDesc> user_service_desc = nullptr;
   const std::string &mbs_user_service_id = m_MBSUserDataIngSession->getMbsUserServId();
   if (mbs_user_service_id.empty()) return nullptr;

   try {
       const std::shared_ptr<UserService> &mbs_user_service = UserService::find(mbs_user_service_id);
       user_service_desc.reset(new UserServiceDesc(mbs_user_service->serviceIds(), mbs_user_service->serviceClass(),
                              mbs_user_service->UserServiceDescriptionNames(), mbs_user_service->UserServiceDescriptionDescs(),
                              distributionSessionDescs(), serviceScheduleDescs(),
                              servicelang::announced(mbs_user_service->mainServiceLanguage())) );
   } catch (std::out_of_range &ex) {
       ogs_error("Unable to find the parent MBS User Service");
       return nullptr;
   }
   return user_service_desc;
}

const std::shared_ptr<UserService> &UserDataIngSession::mbsUserService()
{
    static const std::shared_ptr<UserService> null_retval(nullptr);
    const std::string &mbs_user_service_id = m_MBSUserDataIngSession->getMbsUserServId();
    if (mbs_user_service_id.empty()) return null_retval;

    try {
        const std::shared_ptr<UserService> &mbs_user_service = UserService::find(mbs_user_service_id);
        return mbs_user_service;
    } catch (std::out_of_range &ex) {
        ogs_error("Unable to find the parent MBS User Service");
        return null_retval;
    }
    return null_retval;

}

bool UserDataIngSession::isMBSSessionCreated(const std::string &key)
{
    std::shared_ptr<UserDataIngSession::ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data) return context_data->MBSSessionStatus == MBSSessionState::CREATED;
    return false;
}

bool UserDataIngSession::hasMbstfResponded(const std::string &key)
{
    std::shared_ptr<UserDataIngSession::ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data) return context_data->receivedMBSTFResponse;
    return false;
}

const DistSessionState &UserDataIngSession::lastReportedState(const std::string &key) const
{
    static const DistSessionState no_val_state;

    std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data) return context_data->last_reported_state;
    return no_val_state;
}

bool UserDataIngSession::inDesiredState(const std::string &key)
{
    std::shared_ptr<UserDataIngSession::ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data) return !context_data->stateUpdate && !context_data->needsUpdate;
    return true;
}

const DistSessionState &UserDataIngSession::stateOfDistSession(const std::string &key)
{
    static const DistSessionState session_state_no_val;
    std::shared_ptr<UserDataIngSession::ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data && context_data->distSession) {
        return *context_data->distSession->getDistSessionState();
    }
    return session_state_no_val;
}

bool UserDataIngSession::distributionSessionInfoHasMbstfandMbsSession(const std::string &key)
{
    std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data && !context_data->mbstfNFInstanceId.empty() && context_data->MBSSession) {
        return true;
    }
    return false;
}

bool UserDataIngSession::userDataIngSessionForServiceAnnChannel(const std::shared_ptr<UserDataIngDistSessId> &ids)
{
    if (ids->second == "USER SERVICE ANNOUNCEMENT CHANNEL") return true;
    return false;
}

bool UserDataIngSession::isUserServiceAnnouncementChannel(const std::string &distribution_session_info_key)
{
    if (distribution_session_info_key == "USER SERVICE ANNOUNCEMENT CHANNEL") return true;
    return false;
}

void UserDataIngSession::populateCarouselObject(const std::shared_ptr<Open5GSSBINFInstance> &nf_instance)
{
    // Find first address available and use that for the carousel object

    int number_of_ipv6 = nf_instance->numberOfIPv6();
    if (number_of_ipv6) {
        ogs_sockaddr_t **addrs_v6 = nf_instance->Ipv6();
        for (int i = 0; i < number_of_ipv6; i++) {
            if (addrs_v6[i]) {
                ogs_sockaddr_t *addr_v6 = addrs_v6[i];
                reftools::common::httpxpp::SockAddr remote_mbstf_sock_addr(addr_v6->sa);
                try {
                    populateObjectCarousel(App::self().context()->userServAnnObjectLocatorForRemote(remote_mbstf_sock_addr, m_UserDataIngSessionId));
                    return;
                } catch (std::out_of_range &ex) {
                    // go onto next address if we couldn't find a server port that will serve the NF address
                }
            }
        }
    }

    int number_of_ipv4 = nf_instance->numberOfIPv4();
    if (number_of_ipv4) {
        ogs_sockaddr_t **addrs = nf_instance->Ipv4();
        for (int i = 0; i < number_of_ipv4; i++) {
            if (addrs[i]) {
                ogs_sockaddr_t *addr = addrs[i];
                reftools::common::httpxpp::SockAddr remote_mbstf_sock_addr(addr->sa);
                try {
                    populateObjectCarousel(App::self().context()->userServAnnObjectLocatorForRemote(remote_mbstf_sock_addr, m_UserDataIngSessionId));
                    return;
                } catch (std::out_of_range &ex) {
                    // go onto next address if we couldn't find a server port that will serve the NF address
                }
            }
        }
    }
}

void UserDataIngSession::populateObjectCarousel(const std::string &object_locator)
{
    if (object_locator.empty()) return;

    std::shared_ptr<CarouselObject> object(new CarouselObject(object_locator, App::self().context()->repetitionInterval(),
                                                               App::self().context()->keepUpdated()));
    setCarouselObject(object);
}

void UserDataIngSession::userServiceAnnBundled()
{
    // userServiceAnnBundleAvailable(true) is set here, before the carousel-specific early return
    // below. This runs immediately after UserServiceAnnBundle::worker() has written announcement.json
    // and every dependent SDP file (writeAnnouncement() and writeServiceDescriptionProtocolDoc() have
    // both returned by now), so the bundle's content is on disk whether or not an MBS-4-MC carousel
    // channel exists. The rest of this function is carousel-specific and correctly returns early
    // without one; setting the flag from inside that path instead would leave a VIA_MBS_5-only or
    // PASSED_BACK-only service's written bundle never reported available, and
    // UserServiceDiscoveryHandler's isUserServiceAnnBundleAvailable() check false, so MBS-5 discovery
    // and retrieval would answer 204 with the files already present. code-derived, no spec claim.
    userServiceAnnBundleAvailable(true);

    // TS 26.517 V19.2.0 clause 8A.2: the bundle of a PASSED_BACK service is made available to the MBS Application Provider at MBS-1, and its URL is
    // indicated in the statusAddInfo of the USER_SER_AD notification. The URL is the one of the co-located server and needs neither the announcement
    // channel nor a carousel object, so it is set and the notification driven here.
    const std::shared_ptr<UserService> &announced_service = mbsUserService();
    if (announced_service && announced_service->isServiceAnnModePassedBack()) {
        const std::string authority(App::self().context()->userServAnnServerAuthority());
        if (!authority.empty()) {
            {
                std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
                m_passedBackMbs1Url = bundleurl::mbs1Url(authority, m_UserDataIngSessionId, App::self().context()->userServAnnServerTls());
            }
            pushNotificationsEvent();
        }
        // Only the application provider is given this bundle: it is not put on the MBS-4-MC announcement channel (VIA_MBS_DISTRIBUTION_SESSION)
        // and MBS-5 discovery (VIA_MBS_5) does not list it, see UserServiceDiscoveryHandler.
        if (announced_service->isServiceAnnModePassedBackOnly()) return;
    }
    /* TS 26.502 V19.6.0 clause 5.2 step 3a: the notification may include the URL at MBS-5 (option 4b) as it may the one at MBS-1, so the one of a VIA_MBS_5 service
       is kept for it and the notification driven. */
    if (announced_service && announced_service->isServiceAnnModeViaMbs5()) {
        const std::optional<std::string> mbs5_url(viaMbs5AnnouncementUrl());
        if (mbs5_url) {
            {
                std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
                m_viaMbs5Url = *mbs5_url;
            }
            pushNotificationsEvent();
        }
    }

    /* Only a service that chose the MBS Distribution Session is advertised on the announcement channel.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.3. */
    if (announced_service && !announcementmodes::onAnnouncementChannel(announced_service->announcementModes())) return;

    std::shared_ptr<Open5GSSBINFInstance> nf_instance = nullptr;

    const std::shared_ptr<UserServiceAnnChannel> &ann_channel = App::self().context()->userServiceAnnouncementChannel();
    if(!ann_channel) {
        return;
    }

    const std::shared_ptr<UserDataIngSession> &ann_channel_user_data_ing_session = ann_channel->annChannelUserDataIngSession();
    if(!ann_channel_user_data_ing_session) return;
    std::shared_ptr< UserDataIngSession::ContextData > context_data = ann_channel_user_data_ing_session->getDistributionSessionInfoData(ann_channel->key());
    if(!context_data || context_data->mbstfNFInstanceId.empty())
    {
        return;
    }

    try {
        nf_instance.reset(new Open5GSSBINFInstance(context_data->mbstfNFInstanceId, false));
    } catch (const std::runtime_error &ex) {
        // Open5GSSBINFInstance's by-id constructor throws, rather than leaving the pointer null, when
        // MBSTF's NF instance is not yet in MBSF's local SBI NF instance cache, which is a normal timing
        // gap rather than an error. The "if(!nf_instance)" fallback below is written for exactly this
        // case, so the exception is caught and takes that same path; uncaught it would end the process
        // through std::terminate().
        nf_instance = nullptr;
    }
    if(!nf_instance)
    {
        ann_channel_user_data_ing_session->nmbstfDiscoverOnly(context_data);
        return;
    }

    try {
        populateCarouselObject(nf_instance);
    } catch (std::exception &ex) {
        ogs_error("Failed to populate Carousel Object Manifest:[%s]", ex.what());
        return;
    }

    pushNotificationsEvent();

    /* m_carouselObjectMutex is released before the channel is called. The channel's worker holds the
       channel's mutex while it reads each session's carousel object, which takes this mutex; calling
       the channel with this mutex held took the two in the opposite order, and a bundle worker and the
       channel worker then waited on each other for good. */
    bool has_carousel_object;
    {
        std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
        has_carousel_object = static_cast<bool>(m_carouselObject);
    }
    if (has_carousel_object) {
        //m_carouselObjectManifest.reset(new ObjManifest(objects, object_locators));
        userServiceAnnBundleAvailable(true);
        ann_channel->addUserDataIngSession(weak_from_this().lock());
    } else {
        ogs_debug("No Objects for carousel object manifest");
    }
}

void UserDataIngSession::setCarouselObject(const std::shared_ptr<CarouselObject> &carousel_object)
{
    std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
    m_carouselObject = carousel_object;
}

std::shared_ptr<CarouselObject> UserDataIngSession::getCarouselObject() const
{
    std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
    return m_carouselObject;
}

void UserDataIngSession::resetCarouselObject()
{
    std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
    m_carouselObject.reset();
}


void UserDataIngSession::forEachMbs1AnnouncementUrl(std::function<void(const std::string &)> fn) const
{
    std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
    if (!m_carouselObject) {
        // A PASSED_BACK service has no carousel object when it is not on the announcement channel: its URL was set from the server's authority.
        if (m_passedBackMbs1Url) fn(*m_passedBackMbs1Url);
        return;
    }
    const auto url = bundleurl::mbs1UrlFromObjectLocator(m_carouselObject->object()->getLocator());
    if (url) fn(*url);
}

void UserDataIngSession::forEachAnnouncementUrl(std::function<void(const std::string &)> fn) const
{
    std::optional<std::string> mbs1_url;
    std::optional<std::string> mbs5_url;
    {
        std::lock_guard<decltype(m_carouselObjectMutex)::element_type> lock(*m_carouselObjectMutex);
        if (m_carouselObject) mbs1_url = bundleurl::mbs1UrlFromObjectLocator(m_carouselObject->object()->getLocator());
        else mbs1_url = m_passedBackMbs1Url;
        mbs5_url = m_viaMbs5Url;
    }
    for (const std::string &url : bundleurl::notificationUrls(mbs1_url, mbs5_url)) fn(url);
}

void UserDataIngSession::resetUserSerAdReported() const
{
    const auto &stat_subscs = App::self().context()->userDataIngStatSubscs();
    for (const auto &entry : stat_subscs) {
        if (entry.second && entry.second->userDataIngSessionId() == m_UserDataIngSessionId) {
            entry.second->userSerAdReported(false);
        }
    }
}

const DistSessionState &UserDataIngSession::getDistributionSessionInfoState(const std::string &key) const
{
    static const DistSessionState state_no_val;
    std::shared_ptr<ContextData> context_data = getDistributionSessionInfoData(key);
    if (context_data) {
        const auto &state = context_data->info->getMbsDistSessState();
        if (state) return *state.value();
    }
    return state_no_val;
}

void UserDataIngSession::setDistSessionState(const std::shared_ptr<DistSessionState> &state)
{
    std::lock_guard<decltype(m_distSessInfosMutex)::element_type> lock(*m_distSessInfosMutex);
    for (auto &[dist_sess_id, context_data] : m_distributionSessionInfos) {
        if (context_data->entityHeld) continue;
        const auto &dist_sess_state = context_data->info->getMbsDistSessState();
        if (dist_sess_state.has_value()) {
            if (dist_sess_state.value()->getValue() == state->getValue()) {
                context_data->needsUpdate = false;
                context_data->stateUpdate = false;
                continue;
            }
        }
        std::shared_ptr<UserDataIngDistSessId> ids_ptr(new UserDataIngDistSessId{m_UserDataIngSessionId, dist_sess_id});
        context_data->stateUpdate = true;
        context_data->info->setMbsDistSessState(state);
        sendMbsmfActivityStatus(ids_ptr);
        sendNotificationsEvent(ids_ptr);

        if (context_data->needsUpdate || (dist_sess_state && *dist_sess_state.value() != context_data->last_reported_state)) {
            SessionIdContainer session_id{context_data->mbstfDistSessionId, ids_ptr};
            nmbstfDiscoverAndSend(ids_ptr, Nmb2Build::buildNmb2DistSessionPatch, nullptr, &session_id);
        }
    }
}

/**** Local functions ****/

static void process_mbs_distribution_session_info(const std::shared_ptr<UserDataIngSession::ContextData> &context_data, const std::shared_ptr<DistSession> &dist_session)
{
    if (!context_data || !context_data->info || !dist_session) return;
    auto &obj_distribution_method_info = context_data->info->getObjDistrInfo();
    if (obj_distribution_method_info.has_value()) {
        auto &obj_dist_method_info = obj_distribution_method_info.value();
        if (obj_dist_method_info->getOperatingMode()->getString() == "PUSH") {
            auto &obj_distribution_data = dist_session->getObjDistributionData();
            if (obj_distribution_data.has_value()) {
                auto &obj_dist_data = obj_distribution_data.value();
                auto &obj_acquisition_method = obj_dist_data->getObjAcquisitionMethod();
                if (obj_acquisition_method->getString() == "PUSH") {
                    obj_dist_method_info->setObjIngUri(obj_dist_data->getObjIngestBaseUrl());
                }
            }
        }
    }
    auto &pkt_distribution_method_info = context_data->info->getPckDistrInfo();
    if (pkt_distribution_method_info) {
        auto &pkt_ing_endpoint_addr = pkt_distribution_method_info.value()->getIngEndpointAddrs();
        auto &pkt_distribution_data = dist_session->getPktDistributionData();
        if (ogs_likely(pkt_distribution_data)) {
            auto &pkt_mbstf_ingest_addr = pkt_distribution_data.value()->getMbStfIngestAddr();
            // merge the MBSTF values from mbStfIngestAddr into the existing ingEndpointAddrs (both MbStfIngestAddr types).
            pkt_ing_endpoint_addr->setMbStfIngressTunAddr(pkt_mbstf_ingest_addr->getMbStfIngressTunAddr());
            pkt_ing_endpoint_addr->setMbStfListenAddr(pkt_mbstf_ingest_addr->getMbStfListenAddr());
        }
    }
}

static bool resolve_src_dest_addr(const std::string &src_addr, const std::string &dest_addr, struct addrinfo **src_addrinfo, struct addrinfo **dest_addrinfo)
{
        ogs_debug("resolving SSM");
        int result;

        result = getaddrinfo(src_addr.c_str(), NULL, NULL, src_addrinfo);
        if (result) {
            ogs_error("Unable to resolve SSM source address '%s': %s", src_addr.c_str(), gai_strerror(result));
            if (src_addrinfo && *src_addrinfo) {
                freeaddrinfo(*src_addrinfo);
                *src_addrinfo = NULL;
            }
            return false;
        }

        result = getaddrinfo(dest_addr.c_str(), NULL, NULL, dest_addrinfo);
        if (result) {
            ogs_error("Unable to resolve SSM multicast destination address '%s': %s", dest_addr.c_str(), gai_strerror(result));
            if (src_addrinfo && *src_addrinfo) {
                freeaddrinfo(*src_addrinfo);
                *src_addrinfo = NULL;
            }
            if (dest_addrinfo && *dest_addrinfo) {
                freeaddrinfo(*dest_addrinfo);
                *dest_addrinfo = NULL;
            }
            return false;
        }
        return true;

}

static bool get_src_dest_of_same_addr_family(int family, struct addrinfo *src_addrinfo, struct addrinfo *dest_addrinfo, void **src_addr, void **dest_addr)
{
    while (src_addrinfo && src_addrinfo->ai_family != family) src_addrinfo = src_addrinfo->ai_next;
    if (!src_addrinfo) return false;

    while (dest_addrinfo && dest_addrinfo->ai_family != family) dest_addrinfo = dest_addrinfo->ai_next;
    if (!dest_addrinfo) return false;

    if (family == AF_INET) {
        struct sockaddr_in *addr = (struct sockaddr_in*)src_addrinfo->ai_addr;
        *src_addr = &addr->sin_addr;
        addr = (struct sockaddr_in*)dest_addrinfo->ai_addr;
        *dest_addr =  &addr->sin_addr;
    } else if (family == AF_INET6) {
        struct sockaddr_in6 *addr = (struct sockaddr_in6*)src_addrinfo->ai_addr;
        *src_addr = &addr->sin6_addr;
        addr = (struct sockaddr_in6*)dest_addrinfo->ai_addr;
        *dest_addr = &addr->sin6_addr;
    } else {
        *src_addr = NULL;
        *dest_addr = NULL;
    }
    return true;
}

static std::string print_mbs_session_error(const std::shared_ptr<UserDataIngSession::ContextData> &context_data) {
    // ssm and MBSSession are both checked rather than dereferenced. ssm is null whenever the
    // Distribution Session carries no AF-supplied SSM, the normal case in which this MBSF nominates
    // its own broadcastDistribution address instead (see the .ssm = nullptr construction sites
    // above), and MBSSession is null whenever the MB-SMF Create that would have populated it did not
    // succeed. Both hold on the failure path that reaches this function,
    // setMBSSessionFailureFlag() -> populateAndSendError(), so either is treated as absent, the same
    // way the loop below treats an empty optional.
    auto ssm_val = context_data->ssm;
    std::optional<std::string> src_ipv4_addr, dest_ipv4_addr, src_ipv6_addr, dest_ipv6_addr;
    if (ssm_val) {
        auto src_ip_addr  = ssm_val->getSourceIpAddr();
        auto dest_ip_addr = ssm_val->getDestIpAddr();

        src_ipv4_addr  = src_ip_addr->getIpv4Addr();
        dest_ipv4_addr = dest_ip_addr->getIpv4Addr();

        const std::optional<std::shared_ptr<Ipv6Addr>> &src_ipv6_addr_obj  = src_ip_addr->getIpv6Addr();
        const std::optional<std::shared_ptr<Ipv6Addr>> &dest_ipv6_addr_obj = dest_ip_addr->getIpv6Addr();
        src_ipv6_addr  = src_ipv6_addr_obj?std::make_optional<std::string>(*src_ipv6_addr_obj.value()):std::nullopt;
        dest_ipv6_addr = dest_ipv6_addr_obj?std::make_optional<std::string>(*dest_ipv6_addr_obj.value()):std::nullopt;
    }

    std::optional<std::string> tmgi_opt;
    if (context_data->MBSSession) {
        const char* tmgi_cstr = context_data->MBSSession->tmgi();
        ogs_debug("TMGI Error: %s", tmgi_cstr);
        if (tmgi_cstr && *tmgi_cstr) {
            tmgi_opt = tmgi_cstr;
        }
    }

    std::vector<std::pair<const char*, const std::optional<std::string>*>> fields = {
        { "tmgi",            &tmgi_opt      },
        { "sourceIpAddr",    &src_ipv4_addr },
        { "destIpAddr",      &dest_ipv4_addr},
        { "sourceIpv6Addr",  &src_ipv6_addr },
        { "destIpv6Addr",    &dest_ipv6_addr}
    };

    std::ostringstream oss;
    oss << "MBS Session ID [";

    bool first = true;
    for (auto const& [label, optPtr] : fields) {
        if (!*optPtr) continue;               // skip empty
        if (!first)   oss << ", ";
        oss << label << ": " << **optPtr;
        first = false;
    }

    oss << "] could not be created\n";
    return oss.str();

}

static void answer_mbstf_request_failed(ogs_pool_id_t stream_id, const std::string &detail)
{
    if (!ogs_sbi_stream_find_by_id(stream_id)) return;
    Open5GSSBIStream stream(stream_id);
    /* UNSPECIFIED_NF_FAILURE: TS 29.500 V18.10.0 table 5.2.7.2-1 NOTE 3 reserves it for a condition no other
       row names, and no MBSTF answered here, so INBOUND_SERVER_ERROR, scoped to a 503 or 429 actually
       received, does not describe it. */
    ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::UNSPECIFIED_NF_FAILURE, detail.c_str()));
}

void UserDataIngSession::failParkedMbstfRequest(ogs_sbi_xact_t *xact, const std::string &reason)
{
    if (!xact) return;
    if (is_mbstf_create_request(xact->request)) {
        const ogs_pool_id_t stream_id = xact->assoc_stream_id;
        ogs_error("Cannot create the MBS Distribution Session: %s", reason.c_str());
        if (handleMbstfCreateFailure(xact, reason)) {
            answer_mbstf_request_failed(stream_id, "Failed to create MBS Distribution Session in MBSTF: " + reason);
        }
        return;
    }
    ogs_error("Cannot send the MBSTF request: %s", reason.c_str());
    handle_failed_mbstf_nf_instance_discover(xact);
}

static void handle_failed_mbstf_nf_instance_discover(ogs_sbi_xact_t *xact)
{
    /* A consumer DELETE waits on a stream this transaction does not name: assoc_stream_id still
       carries the stream the Distribution Session was created on, closed long before any delete,
       so the lookup below finds nothing and, until this call, returned having answered nobody.
       The consumer was then left holding a DELETE that no later event could complete, discovery
       having already failed. */
    if (UserDataIngSession::failPendingDeleteRequests(xact, ProblemCause::UNSPECIFIED_NF_FAILURE,
                                                     "No MBSTF was found in the network")) return;

    ogs_sbi_stream_t *ogs_stream = reinterpret_cast<ogs_sbi_stream_t*>(ogs_sbi_stream_find_by_id(xact->assoc_stream_id));
    if (!ogs_stream) return;
    Open5GSSBIStream stream(xact->assoc_stream_id);

    /* The cause attribute carries a value, not a sentence: TS 29.571 V18.12.0 clause 5.2.4.1,
       table 5.2.4.1-1, row cause: “A machine-readable application error cause specific to this
       occurrence of the problem”. The values common to several APIs are those of TS 29.500
       V18.10.0 table 5.2.7.2-1, whose NOTE 3 reserves UNSPECIFIED_NF_FAILURE for a condition no
       other row names, which this is: TARGET_NF_NOT_REACHABLE would tell the consumer the NF it
       addressed is unreachable, and that NF is this one, answering. What could not be discovered
       stays in the detail, where free text belongs. */
    ogs_assert(true == Open5GSSBIServer::sendError(stream, std::nullopt, ProblemCause::UNSPECIFIED_NF_FAILURE,
                                                   "No MBSTF was found in the network"));

}

static int64_t duration_timer(const std::chrono::system_clock::time_point &tp) {
    return timerDurationMs(tp, std::chrono::system_clock::now());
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

/* TS 29.500 V18.10.0 cl.6.6.2 (feature negotiation): the server determines the negotiated
 * features by comparing the client's requested bitmask against its own supported set, and
 * returns the intersection. TS 29.580 V18.8.0 cl.6.2.8, Table 6.2.8-1 (Nmbsf_MBSUserDataIngestSession
 * API) defines exactly four features: 1 5MBS2, 2 MBSEventsExt, 3 MBSErrorHandling, 4 MBSPatchEnh.
 * All four are implemented here: 5MBS2 (feature 1: the associated session identifier, which goes to the MB-SMF; the NR RedCap
 * UE information, which goes to the MB-SMF and to the announcement; the active periods as a repetition rule), MBSEventsExt
 * (feature 2), MBSErrorHandling (feature 3) and MBSPatchEnh (feature 4, the removal of one Distribution Session by a null
 * map entry in a patch). The mask is userdataingfeat::SUPPORTED and reflects what's actually there, not an aspiration. TS 29.571's own
 * SupportedFeatures encoding (its own copy of TS 29.500 table 5.2.2-3): each hex character
 * represents 4 features, and the last character in the string represents features 1 to 4 -- since
 * this API defines no feature above 4, only that last character is ever relevant here.
 *
 * What MBSErrorHandling rests on, functionality by functionality, since advertising it is a promise.
 *
 * TS 29.580 V18.8.0 table 6.2.8-1: "Support of the missing MBS Session related error handling procedures to enable end-to-end relaying of errors."
 *    populateAndSendError() relays the MB-SMF's own cause and status where it gave them.
 *
 * TS 29.580 V18.8.0 table 6.2.8-1: "Support MBS Data Ingest Session specific error handling."
 *    A duplicate Distribution Session is answered MBS_DIST_SESSION_ALREADY_CREATED. The other named
 *    errors of table 6.2.7.3-1 arrive by relay: MBS_SERVICE_AREA_NOT_SUPPORTED in particular is what
 *    the core network knows and the MBSF does not, so it is relayed rather than originated here.
 *
 * TS 29.580 V18.8.0 table 6.2.8-1: "Support partial MBS Distribution Session creation/update failure management."
 *    A mixed outcome is reported in failedDistSessions, and a narrowed service area in
 *    redMbsServAreaInfo on an update.
 */
static std::optional<std::string> negotiate_supp_feat(const std::optional<std::string> &requested)
{
    /* TS 29.580 V18.8.0 cl.6.2.6.2.2 (suppFeat): "This attribute shall be present in an HTTP
     * POST/PUT request and response, if feature negotiation needs to take place." -- absent
     * request means no negotiation takes place, not "negotiate to nothing". */
    return userdataingfeat::negotiate(requested);
}

/* The servType of the parent MBS User Service of @p user_data_ing_session, empty when it has none. */
/* Whether the MBSF has a radio frequency (mbsf.nrParameters) to announce a Broadcast Distribution Session with, for the MBS FSA identifier that it names.
   Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.9. */
static ingbody::NrFrequencyLookup nr_frequency_configured()
{
    return [](const std::optional<std::string> &mbs_fsa_id) { return !App::self().context()->nrFrequenciesFor(mbs_fsa_id).empty(); };
}

static std::string parent_serv_type(const std::shared_ptr<UserDataIngSession> &user_data_ing_session)
{
    const std::shared_ptr<UserService> &parent_user_service = user_data_ing_session->mbsUserService();
    return parent_user_service ? parent_user_service->getMBSUserServiceType() : std::string();
}

static bool validate_state_setting_options(const std::shared_ptr<UserDataIngSession> &user_data_ing_session,
                                           Open5GSSBIStream &stream, Open5GSSBIMessage &message,
                                           const NfServer::AppMetadata &app_meta,
                                           const std::optional<NfServer::InterfaceMetadata> &api)
{
    std::shared_ptr<MBSUserDataIngSession> mbs_user_data_ing_session = user_data_ing_session->getMBSUserIngSession();
    std::map<std::string,std::string> invalid_params;
    /* The consumer's map keys of requested MBS Distribution Sessions that duplicate one already in the
       MBS system. That has a named cause of its own rather than being an incorrect IE, and where
       MBSErrorHandling is negotiated it is a failure of that one Distribution Session, not of the
       request: see the decision after the loop. */
    std::vector<std::string> already_created_sessions;
    const bool error_handling = user_data_ing_session->mbsErrorHandlingNegotiated();
    /* MBS Session IDs already named by an earlier Distribution Session of this same request. The
       registry check below only sees sessions that exist, so two entries of one request naming the
       same ID both passed it and both went to the MB-SMF. */
    /* Whether the Distribution Session that named it is flagged as part of a multiplex: those of a multiplex name the
       same one, TS 29.580 V18.8.0 table 6.2.6.2.4-1, "multiplexed onto the same MBS Session". */
    std::map<UniqueMbsSessionId, std::optional<std::string>> seen_in_request;
    if (mbs_user_data_ing_session->getActPeriods() && mbs_user_data_ing_session->getActPeriodsRepRule()) {
        invalid_params["actPeriods"] = "actPeriods cannot be present if any mbsDistSessState or actPeriodRepRule are present";
        invalid_params["actPeriodRepRule"] = "actPeriodRepRule cannot be present if any mbsDistSessState or actPeriods are present";
    }
    /* extTgtServAreas is not accepted at Nmb10/Nmb5, see ExtTgtServAreasRule.hh; PUT and PATCH apply the same rule to their body. */
    for (const auto &[param, reason] : extservarea::invalidParams(*mbs_user_data_ing_session)) {
        invalid_params[param] = reason;
    }
    /* The active periods, the attributes the parent MBS User Service's servType permits and the packets ingest method are named in
       IngSessionBodyRules.hh, with the citations; PUT and PATCH apply the same rules to their body. */
    for (const auto &[param, reason] : ingbody::invalidParams(*mbs_user_data_ing_session, parent_serv_type(user_data_ing_session), nr_frequency_configured())) {
        invalid_params[param] = reason;
    }
    std::shared_ptr<Context> context = App::self().context();
    for (auto &[dist_sess_id, dist_sess_info] : mbs_user_data_ing_session->getMbsDisSessInfos()) {
        if (dist_sess_info.has_value())
        {
            std::shared_ptr<MBSDistributionSessionInfo> info = dist_sess_info.value();
            if (info) {
                std::optional<std::shared_ptr< DistSessionState > > dist_session_state = info->getMbsDistSessState();
                if (dist_session_state.has_value()){
                    std::shared_ptr< DistSessionState > dist_sess_state = dist_session_state.value();
                    if (dist_sess_state->getString() == "DEACTIVATING") {
                        invalid_params[std::format("mbsDisSessInfos.{}.mbsDistSessState", dist_sess_id)] = "mbsDistSessState cannot be DEACTIVATING";
                    }
                }
                if (dist_session_state.has_value() && mbs_user_data_ing_session->getActPeriods()) {
                   invalid_params["actPeriods"] = "actPeriods cannot be present if any mbsDistSessState or actPeriodRepRule are present";
                   invalid_params[std::format("mbsDisSessInfos.{}.mbsDistSessState", dist_sess_id)] = "mbsDistSessState cannot be present if actPeriods or actPeriodRepRule are present";
                }

                const auto &mbs_session_id = info->getMbsSessionId();
                const auto &mbs_service_area = info->getTgtServAreas();
                const auto &ext_mbs_service_area = info->getExtTgtServAreas();
                if (mbs_session_id) {
                    UniqueMbsSessionId unique_mbs_session_id(!!mbs_session_id.value()->getSsm(), mbs_session_id.value(),
                                    mbs_service_area?mbs_service_area.value():std::shared_ptr<MbsServiceArea>(),
                                    ext_mbs_service_area?ext_mbs_service_area.value():std::shared_ptr<ExternalMbsServiceArea>());
                    const bool flagged = multiplexed(info);
                    const auto seen = seen_in_request.emplace(unique_mbs_session_id,
                            flagged ? std::optional<std::string>(multiplex_signature(info)) : std::nullopt);
                    if (!seen.second) {
                        if (flagged && seen.first->second.has_value() && *seen.first->second != multiplex_signature(info)) {
                            /* Both are flagged, but they would make different MBS Sessions of one: see
                               multiplex_signature() for what they have to share. */
                            invalid_params[std::format("mbsDisSessInfos.{}.mbsSessionId", dist_sess_id)] =
                                std::string("an MBS Distribution Session of a multiplex that names the mbsSessionId of another has to have ") +
                                multiplex_must_share();
                        } else if (flagged && seen.first->second.has_value()) {
                            /* Both are flagged as part of a multiplex and say the same: they share the MBS Session. */
                            ogs_debug("MBS Distribution Session [%s] shares the mbsSessionId of another of this request "
                                      "(a multiplex)", dist_sess_id.c_str());
                        } else {
                            /* Refused as a malformed request rather than as an already created session:
                               the conflict is between two entries of this request, not with anything in
                               the MBS system, and no clause names a cause for it. */
                            invalid_params[std::format("mbsDisSessInfos.{}.mbsSessionId", dist_sess_id)] =
                                "mbsSessionId repeats another MBS Distribution Session of this request";
                        }
                    } else if (context->haveMbsSessionId(unique_mbs_session_id)) {
                        if (error_handling) {
                            already_created_sessions.push_back(dist_sess_id);
                        } else {
                            /* Without the feature there is no per-session answer to give, so the
                               request is refused as a whole, exactly as it was before. */
                            invalid_params[std::format("mbsDisSessInfos.{}.mbsSessionId", dist_sess_id)] = "mbsSessionId already used in another UserDataIngSession";
                        }
                    }
                }

                // tgtServAreas and extTgtServAreas are mutually exclusive (TS 29.580).
                if (mbs_service_area.has_value() && ext_mbs_service_area.has_value()) {
                    invalid_params[std::format("mbsDisSessInfos.{}.tgtServAreas", dist_sess_id)] =
                        "tgtServAreas and extTgtServAreas are mutually exclusive";
                }
            }
        }
    }
    /* The Distribution Sessions of a multiplex all name the same MBS Session Id: TS 26.502 V19.6.0 clause 4.5.2.
       Those that name none are given the one of the MBS Session that they join. */
    {
        std::vector<mbssessionid::Member> members;
        for (const auto &[dist_sess_id, dist_sess_info] : mbs_user_data_ing_session->getMbsDisSessInfos()) {
            if (!dist_sess_info.has_value() || !dist_sess_info.value() || !multiplexed(dist_sess_info.value())) continue;
            const auto &mbs_session_id = dist_sess_info.value()->getMbsSessionId();
            if (!mbs_session_id || !mbs_session_id.value()) continue;
            const auto &mbs_service_area = dist_sess_info.value()->getTgtServAreas();
            const auto &ext_mbs_service_area = dist_sess_info.value()->getExtTgtServAreas();
            mbssessionid::Member member;
            member.key = dist_sess_id;
            member.id = UniqueMbsSessionId(!!mbs_session_id.value()->getSsm(), mbs_session_id.value(),
                                           mbs_service_area ? mbs_service_area.value() : std::shared_ptr<MbsServiceArea>(),
                                           ext_mbs_service_area ? ext_mbs_service_area.value() : std::shared_ptr<ExternalMbsServiceArea>());
            member.multiplexSignature = multiplex_signature(dist_sess_info.value());
            member.changed = true;
            members.push_back(std::move(member));
        }
        for (const auto &conflict_key : mbssessionid::multiplexIdentifierConflicts(members)) {
            invalid_params[std::format("mbsDisSessInfos.{}.mbsSessionId", conflict_key)] =
                "the MBS Distribution Sessions of a multiplex have to have the same mbsSessionId";
        }
    }
    /* A request that is malformed is refused as a whole before any Distribution Session is judged on
       its own, so these are answered first. */
    if (!invalid_params.empty()) {
        ogs_assert(true == NfServer::sendError(stream, ProblemCause::OPTIONAL_IE_INCORRECT, 0, message,
                                                            app_meta, api, std::nullopt, std::nullopt, std::nullopt, invalid_params));
        return false;
    }

    /* With MBSErrorHandling negotiated, a duplicate is a failure of that Distribution Session alone.

       TS 29.580 V18.8.0 table 6.2.7.3-1, row MBS_DIST_SESSION_ALREADY_CREATED (403 Forbidden): “Indicates that the requested MBS Distribution Session has already been created.”

       TS 29.580 V18.8.0 table 6.2.6.2.2-1, failedDistSessions: “This attribute may be present only in responses from the MBSF and only when the creation/update of at least one of the requested/targeted MBS Distribution Session(s) failed and the creation/update of at least one of the requested/targeted MBS Distribution Session(s) succeeded.”

       So where others remain, each duplicate is recorded under its own key with that cause and taken
       out of the request, the rest are created, and the duplicates come back in failedDistSessions of
       the 201. Where every one is a duplicate nothing can succeed, the request fails, and because they
       share the one cause it is answered with that cause. Nothing is sent to the MB-SMF for a
       duplicate, so nothing needs rolling back. */
    if (!already_created_sessions.empty()) {
        const auto &requested = mbs_user_data_ing_session->getMbsDisSessInfos();
        if (already_created_sessions.size() >= requested.size()) {
            std::string detail = std::format("every requested MBS Distribution Session has already been created ({})",
                                             already_created_sessions.size());
            ogs_assert(true == Open5GSSBIServer::sendError(stream, OGS_SBI_HTTP_STATUS_FORBIDDEN, message,
                                                           "MBS Distribution Session already created",
                                                           detail.c_str(),
                                                           reftools::mbsf::DistSessionFailure::STR_MBS_DIST_SESSION_ALREADY_CREATED));
            return false;
        }
        for (const auto &key : already_created_sessions) {
            user_data_ing_session->recordDistSessionFailure(
                    key, reftools::mbsf::DistSessionFailure::STR_MBS_DIST_SESSION_ALREADY_CREATED);
            mbs_user_data_ing_session->removeMbsDisSessInfos(key);
            ogs_info("MBS Distribution Session [%s] duplicates one already in the MBS system; reported in "
                     "failedDistSessions and not created", key.c_str());
        }
    }

    return true;
}

/* Answers an update whose body @p body (the PUT body, or the stored session with the PATCH merged into it) breaks a rule a create is held to:
   400 with OPTIONAL_IE_INCORRECT and the attributes in invalidParams, as for the other refusals of the body. True when it did, and the request is
   finished. The rules are those of IngSessionBodyRules.hh, which the create applies in validate_state_setting_options(). */
static bool refuse_invalid_ing_session_body(const std::shared_ptr<UserDataIngSession> &user_data_ing_session,
                                            const MBSUserDataIngSession &body, Open5GSSBIStream &stream,
                                            Open5GSSBIMessage &message, const NfServer::AppMetadata &app_meta,
                                            const std::optional<NfServer::InterfaceMetadata> &api)
{
    const std::map<std::string, std::string> invalid_params(ingbody::invalidParams(body, parent_serv_type(user_data_ing_session), nr_frequency_configured()));
    if (invalid_params.empty()) return false;
    ogs_assert(true == NfServer::sendError(stream, ProblemCause::OPTIONAL_IE_INCORRECT, 3, message,
                                            app_meta, api, std::nullopt, std::nullopt, std::nullopt, invalid_params));
    return true;
}

/* The multicast session security context of an MBS Session is made from the keys that the MBSSF module has for the user service, where security protection is applied. */
static void give_mbs_security_keys(const std::shared_ptr<UserDataIngSession::ContextData> &context_data, const std::shared_ptr<MBSMFMBSSession> &mb_smf_mbs_session)
{
    if (mb_smf_mbs_session->getServiceType() != MBS_SERVICE_TYPE_MULTICAST) return;
    std::shared_ptr<UserDataIngSession> ing_sess = UserDataIngSession::locate(context_data->ingSessionId);
    if (!ing_sess || !ing_sess->mbsUserService()) return;
    const auto &method = context_data->info->getDistrMethod();
    const bool packet_method = method && method->getValue() == DistributionMethod::VAL_PACKET;
    const auto keys = MbssfService::self().securityKeys(context_data->ingSessionId, ing_sess->mbsUserService()->serviceIds(), packet_method);
    if (keys) mb_smf_mbs_session->setSecurityKeys(*keys);
}

static std::shared_ptr<MBSMFMBSSession> populate_mb_smf_mbs_session(
                const std::shared_ptr<UserDataIngSession::ContextData> &context_data,
                const std::shared_ptr<MBSMFMBSSession> &mb_smf_mbs_session) {

    auto &dist_session_state = context_data->info->getMbsDistSessState();
    if (dist_session_state.has_value()) {

        std::shared_ptr< DistSessionState > dist_sess_state = dist_session_state.value();

        mb_smf_mbs_session->setActivityStatus(mbsmfactivity::activityStatus(mb_smf_mbs_session->getServiceType(), dist_sess_state->getValue()));
    }

    const std::optional<std::shared_ptr< MbsServiceInfo > > &mbs_service_info = context_data->info->getMbsServInfo();

    if (mbs_service_info.has_value()) {
        /* The MBS Session of a multiplex has the combination of the MBS Service Information of its members, so what this Distribution Session gives is given as its own.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
        mb_smf_mbs_session->setServiceInfoFor(UserDataIngSession::UserDataIngDistSessId(context_data->ingSessionId, context_data->distSessionInfoKey), mbs_service_info.value());
    }
    /* The MBS Session of a multiplex has one FSA identifier and one restricted membership flag, which the members that join it do not decide one by one: the sentences of a
       multiplex name the target service areas only, so the members of the multiplex that exist now give them to the MBS Session together.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
    std::vector<std::shared_ptr<MBSDistributionSessionInfo>> multiplex_members{context_data->info};
    if (multiplexed(context_data->info)) {
        std::shared_ptr<UserDataIngSession> members_ing_sess = UserDataIngSession::locate(context_data->ingSessionId);
        if (members_ing_sess) {
            const std::string members_signature = multiplex_signature(context_data->info);
            members_ing_sess->forEachDistributionSessionInfo([&](const std::string &, const std::shared_ptr<UserDataIngSession::ContextData> &other) -> bool {
                if (other && other != context_data && other->info && multiplexed(other->info) && multiplex_signature(other->info) == members_signature) {
                    multiplex_members.push_back(other->info);
                }
                return true;
            });
        }
    }
    const std::optional<std::string> mbs_fsa_id = multiplex_shared_fsa_id(multiplex_members);
    if (mbs_fsa_id.has_value()) {
        mb_smf_mbs_session->setFsaId(mbs_fsa_id.value());

    }

    std::optional<bool > location_dependent = context_data->info->getLocationDependent();

    if (location_dependent.has_value() ) {
        mb_smf_mbs_session->setLocationDependent(location_dependent.value());
    }

    const std::optional<std::shared_ptr< MbsServiceArea > > &mbs_service_area = context_data->info->getTgtServAreas();
    if (mbs_service_area.has_value()) {

        mb_smf_mbs_session->setServiceArea(mbs_service_area.value());
    }

    /* The MB-SMF is given the MBS Service Area as the TAI and Cell ID lists of tgtServAreas above; an external area is not accepted at Nmb10/Nmb5.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */

    const std::optional<std::shared_ptr< AssociatedSessionId > > &associated_session_id = context_data->info->getAssociatedSessionId();
    if (associated_session_id.has_value()) {
        mb_smf_mbs_session->setAssociatedSessionId(associated_session_id.value());

    } else {
        try {
            const std::optional<std::string> assoc_string(
                UserDataIngSession::find(context_data->ingSessionId)->associatedSessionIdString(context_data->distSessionInfoKey));
            if (assoc_string.has_value()) mb_smf_mbs_session->setAssociatedSessionIdString(assoc_string.value());
        } catch (const std::out_of_range &) {
            /* the session is not registered (yet): none to give */
        }
    }

    /* An omitted restrictedFlag is false, so a Multicast session without it is open to any UE and is given to the MB-SMF as such.
       Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
    anyueind::give(*mb_smf_mbs_session, context_data->userServType, multiplex_shared_restricted_flag(multiplex_members));

    /* An absent nrRedCapUeInfo is given as none, since context_data->info is the whole Distribution Session and an update may have removed it.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */
    mb_smf_mbs_session->setNrRedCapUeInfo(context_data->info->getNrRedCapUeInfo());

    /* Where security protection is applied, the MBSF gives the MB-SMF the multicast session security context with the MSK and the MTK, in the Create and in the Update.
       Basis: 3GPP TS 23.247 V19.3.0, clause 6.13. */
    give_mbs_security_keys(context_data, mb_smf_mbs_session);

    context_data->MBSSession = mb_smf_mbs_session;
    /* A Broadcast MBS Session is subscribed to for its delivery status, which gives Session started, User Data delivery started and Session released.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.2. */
    mb_smf_mbs_session->subscribeToDeliveryStatus();
    mb_smf_mbs_session->pushChanges();

    return mb_smf_mbs_session;
}


static void send_invalid_user_data_ing_session_err(const std::out_of_range &e, Open5GSSBIStream &stream,
                                                   size_t number_of_components, const Open5GSSBIMessage &message,
                                                   const NfServer::AppMetadata &app_meta,
                                                   const std::optional<NfServer::InterfaceMetadata> &api,
                                                   const std::string &user_data_ing_session_id)
{

    std::ostringstream err;
    err << "User Data Ingest Session [" << user_data_ing_session_id << "] does not exist.";
    ogs_error("%s", err.str().c_str());

    static const std::string param("{sessionId}");
    std::ostringstream reason;
    reason << "Invalid User Data Ingest Session identifier [" << user_data_ing_session_id << "]";
    std::map<std::string, std::string> invalid_params(NfServer::makeInvalidParams(param, reason.str()));
    ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_NOT_FOUND, number_of_components, message,
                                                                    app_meta, api, "User Data Ingest Session not found",
                                                                    err.str(), std::nullopt, invalid_params));


}

static uint64_t get_next_tsi()
{
    uint64_t ret = g_next_tsi++;
    if (g_next_tsi < 2) g_next_tsi = 2;
    return ret;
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
        ogs_assert(true == NfServer::sendError(stream, cause, path_segments, message, app_meta, api, cause.reason(), error, std::nullopt,
                                               invalid_params));
    } else {
        oss << no_cause_reason << ": " << error;
        ogs_assert(true == NfServer::sendError(stream, OGS_SBI_HTTP_STATUS_BAD_REQUEST, path_segments, message, app_meta, api, no_cause_reason,
                                               error));
    }
    ogs_error("%s: %s", log_prefix.c_str(), oss.str().c_str());
}

static void log_missing_ing_session(const std::string &id) {
    std::ostringstream err;
    err << "MBS User Data Ingest Session [" << id << "] does not exist.";
    ogs_error("%s", err.str().c_str());
}


MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

