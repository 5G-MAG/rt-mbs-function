/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: MBSMF MBS Session class
 ******************************************************************************
 * Copyright: (C)2024 British Broadcasting Corporation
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

#include "ogs-app.h"
#include "ogs-sbi.h"

#include <memory>
#include <stdexcept>

#include "common.hh"
#include "App.hh"
#include "MBSProblemCause.hh"
#include "NfServer.hh"
#include "Nmb2Build.hh"
#include "ServiceInfo.hh"
#include "ServiceInfoCombination.hh"
#include "ExternalServiceArea.hh"
#include "ServiceArea.hh"
#include "AssociatedSessId.hh"
#include "MBSPlmnId.hh"
#include "UserDataIngSession.hh"
#include "utilities.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/ProblemCause.hh"
#include "openapi/model/PlmnId.h"
#include "openapi/model/Tmgi.h"
#include "openapi/model/NrRedCapUeInfo.h"

#include "MBSMFMBSSession.hh"
#include "TmgiRelease.hh"
#include "TmgiAllocationRules.hh"

using fiveg_mag_reftools::CJson;
using fiveg_mag_reftools::ProblemCause;
using reftools::mbsf::AssociatedSessionId;
using reftools::mbsf::ExternalMbsServiceArea;
using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::MbsServiceInfo;
using reftools::mbsf::NrRedCapUeInfo;
using reftools::mbsf::PlmnId;
using reftools::mbsf::Tmgi;

MBSF_NAMESPACE_START

MBSMFMBSSession::MBSMFMBSSession()
    :m_session(nullptr)
    ,m_subscription(nullptr)
    ,m_afSuppliedTmgi(nullptr)
    ,m_changesInFlight(false)
    ,m_sendUpdates(false)
    ,m_deleteRequested(false)
    ,m_id({"",""})
{
}

MBSMFMBSSession::MBSMFMBSSession(mb_smf_sc_mbs_session_t *session)
    :m_session(session)
    ,m_subscription(nullptr)
    ,m_afSuppliedTmgi(nullptr)
    ,m_changesInFlight(false)
    ,m_sendUpdates(false)
    ,m_deleteRequested(false)
    ,m_id({"",""})
{
    //createStatusSubscription(0, static_cast<mb_smf_sc_mbs_session_event_type_e>(-1), nullptr, time(NULL)+3600, (void *)session);
}

MBSMFMBSSession::~MBSMFMBSSession()
{
    deleteSession();
    if (m_session) mb_smf_sc_mbs_session_set_callback(m_session, nullptr, nullptr);
    if (m_subscription) mb_smf_sc_mbs_status_subscription_set_notification_callback(m_subscription, nullptr, nullptr);
    if (m_allocatingTmgi) {
        // The MB-SMF may still answer. The library keeps the TMGI it is to answer for, and must not call this object once it is gone.
        mb_smf_sc_tmgi_set_callback(m_allocatingTmgi, nullptr, nullptr);
        m_allocatingTmgi = nullptr;
    }
    if (m_afSuppliedTmgi) {
        // Ownership: see setTmgi()'s own comment. The library neither copies an AF-supplied
        // TMGI nor frees it when the session is torn down (mbs-session.c's own
        // _mbs_session_public_clear() only frees session->tmgi "if (session->tmgi_req &&
        // session->tmgi != NULL)", and setTmgi() clears tmgi_req for exactly this case) -- this
        // MBSF allocated m_afSuppliedTmgi and is the only owner responsible for freeing it.
        mb_smf_sc_tmgi_free(m_afSuppliedTmgi);
        m_afSuppliedTmgi = nullptr;
    }
}

MBSMFMBSSession &MBSMFMBSSession::setTmgiRequestedByMbsf(bool requested)
{
    m_tmgiRequestedByMbsf = requested;
    return *this;
}

void MBSMFMBSSession::armTmgiDeallocation(bool session_is_over)
{
    if (!m_session) return;

    /* The library de-allocates the TMGI of the session once the MB-SMF has released the session, where the session asks for it.
       Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.4. */
    m_session->deallocate_tmgi_on_delete =
        tmgirelease::deallocateAtDeletion(m_tmgiRequestedByMbsf, getLocationDependent(), session_is_over);

    if (m_session->deallocate_tmgi_on_delete && m_afSuppliedTmgi && m_session->tmgi == m_afSuppliedTmgi) {
        /* The library reads the TMGI of the session after the release, when this object may be gone, and frees what the session owns (tmgi_req) once the
           MB-SMF has answered the de-allocation: the TMGI the MBSF set on the session becomes the library's.
           Basis: 3GPP TS 23.247 V19.3.0, clause 7.3.2. */
        m_session->tmgi_req = true;
        m_afSuppliedTmgi = nullptr;
    }
}

void MBSMFMBSSession::deleteSession(bool session_is_over)
{
    /* Released at most once. The owners of this object call deleteSession() explicitly and then drop
       their reference, and the destructor calls it too, so every teardown through
       UserDataIngSession::clearDistributionSessionInfos() or removeDistributionSessionInfo() reached
       here twice. The second call sent a second DELETE for a session whose first release was still in
       flight, and its completion callback then ran against memory the first had already released, which
       ended the process: "ogs_talloc_size: Expectation `ptr' failed". */
    if (m_deleteRequested.exchange(true)) return;
    /* The MBS Application Session Context is deleted at the PCF before the MBS Session is released at the MB-SMF.
       Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.5. */
    if (releasePolicyFirst(session_is_over)) return;
    finishDelete(session_is_over);
}

void MBSMFMBSSession::finishDelete(bool session_is_over)
{
    if (m_session) {
        ogs_debug("MBSMFMBSSession::deleteSession: this=%p, m_session=%p", this, m_session);
        /* The release of an MBS Session that the MB-SMF has is what de-allocates the TMGI the MBSF allocated for it. Where the MB-SMF never had it, nothing but
           the MBSF can give the TMGI back.
           Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.4. */
        if (m_tmgiAllocatedFirst && m_afSuppliedTmgi && !m_changesInFlight && !mb_smf_sc_mbs_session_get_resource_id(m_session) &&
                tmgiallocation::deallocateUnused(true, false, getLocationDependent(), session_is_over)) {
            mb_smf_sc_tmgi_set_callback(m_afSuppliedTmgi, nullptr, nullptr);
            mb_smf_sc_tmgi_send_deallocate(m_afSuppliedTmgi);
        }
        armTmgiDeallocation(session_is_over);
        if (m_subscription) mb_smf_sc_mbs_status_subscription_delete(m_subscription);
        mb_smf_sc_mbs_session_delete(m_session);
        if (mb_smf_sc_mbs_session_push_changes(m_session)) {
            m_changesInFlight = true;
            m_sendUpdates = false;
        }
    }
}

const char *MBSMFMBSSession::tmgi() {
    return mb_smf_sc_tmgi_repr(m_session->tmgi);
};

mb_smf_sc_mbs_service_type_e MBSMFMBSSession::getServiceType() const
{
    if (!m_session) return MBS_SERVICE_TYPE_BROADCAST;
    return m_session->service_type;
}

bool MBSMFMBSSession::getTunnelRequest() const
{
    if (!m_session) return false;
    return m_session->tunnel_req;
}

bool MBSMFMBSSession::getTmgiRequest() const
{
    if (!m_session) return false;
    return m_session->tmgi_req;
}

mb_smf_sc_activity_status_e MBSMFMBSSession::getActivityStatus() const
{
    if (!m_session) return MBS_SESSION_ACTIVITY_STATUS_NONE;
    return m_session->activity_status;
}

bool MBSMFMBSSession::getAnyUeInd() const
{
    if (!m_session) return false;
    return m_session->any_ue_ind;
}

std::shared_ptr<MbsServiceArea> MBSMFMBSSession::getReducedServiceArea() const
{
    if (!m_session || !m_session->red_mbs_service_area) return nullptr;
    return ServiceArea::fromServiceArea(m_session->red_mbs_service_area);
}

std::vector<std::shared_ptr<MbsServiceArea> > MBSMFMBSSession::getRefusedAreaGroups() const
{
    std::vector<std::shared_ptr<MbsServiceArea> > result;
    /* the refusal of the allocation of the TMGI that came first, or of the creation of the MBS Session */
    const mb_smf_sc_mbs_service_area_groups_t *groups = nullptr;
    if (m_allocatingTmgi && m_allocatingTmgi->area_groups) groups = m_allocatingTmgi->area_groups;
    else if (m_session && m_session->area_groups) groups = m_session->area_groups;
    if (!groups) return result;
    for (size_t i = 0; i < groups->count; i++) {
        std::shared_ptr<MbsServiceArea> group = ServiceArea::fromServiceArea(groups->areas[i]);
        if (group) result.push_back(group);
    }
    return result;
}

bool MBSMFMBSSession::getLocationDependent() const
{
    if (!m_session) return false;
    return m_session->location_dependent;
}

MBSMFMBSSession &MBSMFMBSSession::setSession(mb_smf_sc_mbs_session_t *session)
{
    if (!m_session) {
        m_session = session;
    }
    return *this;
};

MBSMFMBSSession &MBSMFMBSSession::setSubscription(mb_smf_sc_mbs_status_subscription_t *subscription)
{
    if (!m_subscription) {
        m_subscription = subscription;
    }
    return *this;
};


MBSMFMBSSession &MBSMFMBSSession::setServiceInfo(std::shared_ptr< MbsServiceInfo > mbs_service_info)
{
    if (m_policy) {
        /* The PCF has the MBS Service Information, so the MB-SMF is not given it.
           Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
        m_policyServInfo = mbs_service_info ? mbs_service_info->toJSON(true).serialise() : std::string();
        m_policyUpdateNeeded = m_policy->flow().established() &&
                               pcfrules::updateGoesToPcf(true, m_policyServInfo != m_policySentServInfo);
        return *this;
    }
    if (m_session) {
        /* An update of the MBS Service Information that the MBSF did not give to the PCF is sent with the indication that the PCF has to be contacted.
           Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.7. */
        const std::string text(mbs_service_info ? mbs_service_info->toJSON(true).serialise() : std::string());
        if (pcfglue::contactPcfIndication(false, false, m_contactPcfIndication, !m_mbsmfServInfo.empty() && text != m_mbsmfServInfo)) {
            m_session->contact_pcf_ind = true;
        }
        m_mbsmfServInfo = text;
        ServiceInfo service_info(mbs_service_info);
        m_session->mbs_service_info = service_info.populateServiceInfo();
        ogs_assert(m_session->mbs_service_info);
    }
    return *this;

}

MBSMFMBSSession &MBSMFMBSSession::setServiceInfoFor(const UserDataIngDistSessId &ids, std::shared_ptr< MbsServiceInfo > mbs_service_info)
{
    {
        std::lock_guard<std::mutex> lock(m_servInfoMutex);
        m_memberServInfo[ids] = mbs_service_info;
    }
    if (m_members.size() <= 1) {
        /* A session of one member has what that member gives. */
        {
            std::lock_guard<std::mutex> lock(m_servInfoMutex);
            m_combinedServInfo = mbs_service_info ? mbs_service_info->toJSON(true).serialise() : std::string();
        }
        return setServiceInfo(mbs_service_info);
    }
    applyCombinedServiceInfo();
    return *this;
}

bool MBSMFMBSSession::applyCombinedServiceInfo()
{
    std::shared_ptr<MbsServiceInfo> combined;
    {
        std::lock_guard<std::mutex> lock(m_servInfoMutex);
        std::vector<std::shared_ptr<MbsServiceInfo> > infos;
        /* The members in the order in which they joined, so that the numbers of the components stay as they were as far as they can. */
        for (const auto &member : m_members.members()) {
            const auto found = m_memberServInfo.find(member);
            if (found != m_memberServInfo.end()) infos.push_back(found->second);
        }
        combined = serviceinfocombination::combine(infos);
        const std::string text = combined ? combined->toJSON(true).serialise() : std::string();
        if (!combined || text == m_combinedServInfo) return false;
        m_combinedServInfo = text;
    }
    /* The MBS Service Information of the members of a multiplex, combined, is the one of the MBS Session.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
    setServiceInfo(combined);
    return true;
}

MBSMFMBSSession &MBSMFMBSSession::setServiceArea(std::shared_ptr< MbsServiceArea > mbs_service_area)
{
    if (m_session) {
        ServiceArea service_area(mbs_service_area);
        m_session->mbs_service_area = service_area.populateServiceArea();
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setExternalServiceArea(std::shared_ptr< ExternalMbsServiceArea > ext_mbs_service_area)
{
    if (m_session) {
        ExternalServiceArea external_service_area(ext_mbs_service_area);
        m_session->ext_mbs_service_area = external_service_area.populateExternalServiceArea();
    }
    return *this;
}


MBSMFMBSSession &MBSMFMBSSession::setFsaId(const std::string &mbs_fsa_id) {
    if (m_session) {
        mb_smf_sc_mbs_fsa_id_t *fsa_id = mb_smf_sc_mbs_fsa_id_new();
        fsa_id->id = static_cast<uint32_t>(std::stoul(mbs_fsa_id, nullptr, 16));
        ogs_list_init(&m_session->mbs_fsa_ids);
        ogs_list_add(&m_session->mbs_fsa_ids, fsa_id);
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setAssociatedSessionId(std::shared_ptr< AssociatedSessionId > associated_session_id)
{
    if (m_session) {
        AssociatedSessId id(associated_session_id);
        m_session->associated_session_id = id.populateAssociatedSessionId();
    }
    return *this;
}

bool MBSMFMBSSession::setSecurityKeys(const mbssecuritycontext::KeyInfo &keys)
{
    if (!m_session || m_session->service_type != MBS_SERVICE_TYPE_MULTICAST) return false;
    if (!mbssecuritycontext::mustGive(m_securityKeys, keys)) return false;

    /* The context holds the current MSK with its MTK; the key of the keyList is the name of the MSK, so another MSK is another entry and the Update replaces the whole context.
       Basis: 3GPP TS 29.532 V19.3.0, clause 5.3.2.3.1. */
    mb_smf_sc_mbs_security_context_t *context = mb_smf_sc_mbs_security_context_new();
    ogs_time_t lifetime = 0;
    if (keys.mskLifetime) lifetime = ogs_time_from_sec(std::chrono::system_clock::to_time_t(*keys.mskLifetime));
    const std::string name = mbssecuritycontext::keyName(keys);
    if (!mb_smf_sc_mbs_security_context_add_key(context, name.c_str(), keys.keyDomainId.data(), keys.mskId.data(), keys.msk.data(),
                                                keys.mskLifetime ? &lifetime : nullptr, keys.mtkId ? keys.mtkId->data() : nullptr, keys.mtk ? keys.mtk->data() : nullptr)) {
        mb_smf_sc_mbs_security_context_delete(context);
        return false;
    }
    mb_smf_sc_mbs_security_context_delete(m_session->mbs_security_context);
    m_session->mbs_security_context = context;
    m_securityKeys = keys;
    return true;
}

MBSMFMBSSession &MBSMFMBSSession::setAssociatedSessionIdString(const std::string &associated_session_id)
{
    if (m_session) {
        mb_smf_sc_associated_session_id_t *id = mb_smf_sc_associated_session_id_new();
        id->string = ogs_strdup(associated_session_id.c_str());
        m_session->associated_session_id = id;
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setNetwork(const std::optional<std::string> &dnn, const std::optional<mbssessionnetwork::Snssai> &snssai)
{
    m_policyDnn = dnn ? *dnn : std::string();
    m_policySnssai = snssai ? mbssessionnetwork::snssaiJson(*snssai) : std::string();
    if (!m_session) return *this;

    if (m_session->dnn) ogs_free(m_session->dnn);
    m_session->dnn = dnn ? ogs_strdup(dnn->c_str()) : nullptr;
    if (snssai) {
        if (!m_session->snssai) m_session->snssai = static_cast<ogs_s_nssai_t*>(ogs_calloc(1, sizeof(*m_session->snssai)));
        m_session->snssai->sst = snssai->sst;
        m_session->snssai->sd = snssai->sd ? ogs_s_nssai_sd_from_string(snssai->sd->c_str()) : ogs_uint24_t{OGS_S_NSSAI_NO_SD_VALUE};
    } else if (m_session->snssai) {
        ogs_free(m_session->snssai);
        m_session->snssai = nullptr;
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setLocationDependent(bool location_dependent)
{
    if (m_session) {
        m_session->location_dependent = location_dependent;
    }
    return *this;
}

/* What an MB-SMF refusal becomes in the MBSF's own answer: a cause and, where the MB-SMF gave one, its
   problem detail.

   A cause matched in the propagation table, or the generic case that at least carries a problem_detail,
   is a better answer than a bare INBOUND_SERVER_ERROR with none, so the bare cause is used only with no
   problem_details at all, or when they cannot be copied.

   A cause with no Nmbsf equivalent (propagationTable maps it to nothing, or does not list it) is itself
   withheld, as the table intends, but the rest of the MB-SMF's account is kept. Discarding all of it left
   the consumer with neither the MB-SMF's status nor its detail, only a fallback text that prints internal
   pointer addresses.

   Used for a create's refusal and for an update's, so both are reported alike. */
static std::pair<fiveg_mag_reftools::ProblemCause, std::optional<CJson>> mbsmfRefusal(int result,
                                                                                      const OpenAPI_problem_details_t *problem_details)
{
    ogs_debug("MB-SMF request failed: result %i, problem_details %s, cause [%s]", result,
              problem_details ? "present" : "absent",
              (problem_details && problem_details->cause) ? problem_details->cause : "");
    if (result != OGS_ERROR || !problem_details) return {ProblemCause::INBOUND_SERVER_ERROR, std::nullopt};

    CJson problem_detail(OpenAPI_problem_details_convertToJSON(const_cast<OpenAPI_problem_details_t*>(problem_details)), true);
    if (!problem_details->cause) return {ProblemCause::INBOUND_SERVER_ERROR, problem_detail};

    std::optional<fiveg_mag_reftools::ProblemCause> cause = MBSProblemCause::lookup(std::string(problem_details->cause));
    if (cause.has_value()) return {cause.value(), problem_detail};

    OpenAPI_problem_details_t *without_cause =
        OpenAPI_problem_details_copy(nullptr, const_cast<OpenAPI_problem_details_t*>(problem_details));
    if (!without_cause) return {ProblemCause::INBOUND_SERVER_ERROR, std::nullopt};
    ogs_free(without_cause->cause);
    without_cause->cause = nullptr;
    CJson detail_only(OpenAPI_problem_details_convertToJSON(without_cause), true);
    OpenAPI_problem_details_free(without_cause);
    return {ProblemCause::INBOUND_SERVER_ERROR, detail_only};
}

bool MBSMFMBSSession::processEvent(Open5GSEvent &MBSMFEvent)
{
    ogs_event_t *event = MBSMFEvent.ogsEvent();

    switch (event->id) {
    case MBSF_LOCAL:
        {
            LocalEvent *mbsf_event = ogs_container_of(event, LocalEvent, event);

            ogs_debug("MBSMF Event: %s", MBSMFMBSSession::mbsfLocalGetName(mbsf_event));
            UserDataIngDistSessId *ids = nullptr;
            switch (mbsf_event->id) {
            case MBSF_LOCAL_EVENT_MBS_SESSION_NOTIFY:
                MBSMFMBSSession::processMbsSessionNotify(mbsf_event->notification,  event->sbi.data);
                break;
            case MBSF_LOCAL_EVENT_MBS_SESSION_CREATE_RESULT:
                {
                    ids = reinterpret_cast<UserDataIngDistSessId*>(event->sbi.data);
                    if (mbsf_event->result == OGS_OK) {
                        ogs_info("MBS Session %s [%p] created", mb_smf_sc_mbs_session_get_resource_id(mbsf_event->mbs_session),
                                 mbsf_event->mbs_session);
                        if (mbsf_event->mbs_session->tmgi_req || (s_tmgiAllocatedFirstHandler && s_tmgiAllocatedFirstHandler(*ids))) {
                            if (mbsf_event->mbs_session->tmgi) {
                                mb_smf_sc_tmgi_t *tmgi = mbsf_event->mbs_session->tmgi;

                                UserDataIngSession::tmgi(tmgi, *ids);
                            } else {
                                ogs_error("TMGI request failed");
                            }
                        }
                        if (mbsf_event->mbs_session->tunnel_req) {
                            if (mbsf_event->mbs_session->mb_upf_udp_tunnel) {
                                char buf[OGS_ADDRSTRLEN + 1];
                                ogs_sockaddr_t *sa;
                                for (sa = mbsf_event->mbs_session->mb_upf_udp_tunnel; sa; sa = sa->next) {
                                    if (sa->ogs_sa_family == AF_INET) {
                                        ogs_debug("Received IPv4 tunnel address");
                                    } else if (sa->ogs_sa_family == AF_INET6) {
                                        ogs_debug("Received IPv6 tunnel address");
                                    }

                                    OGS_ADDR(sa, buf);
                                    ogs_debug("  UDP Tunnel = %s:%u", buf, OGS_PORT(sa));
                                }
                            } else {
                                ogs_error("UDP tunnel request failed");
                            }
                        }
                        UserDataIngSession::setMBSSessionFlag(*ids);
                    } else {
                        // A cause matched in the propagation table, or the MB-SMF's detail with a cause this API
                        // does not define removed, or the generic INBOUND_SERVER_ERROR where nothing more is known;
                        // mbsmfRefusal() gives the reasoning.
                        const auto refusal = mbsmfRefusal(mbsf_event->result, mbsf_event->problem_details);
                        UserDataIngSession::setMBSSessionFailureFlag(*ids, refusal.first, refusal.second);
                    }
                }
                break;
            case MBSF_LOCAL_EVENT_MBS_SESSION_POLICY_FAILURE:
                {
                    ids = reinterpret_cast<UserDataIngDistSessId*>(event->sbi.data);
                    /* What the PCF refused is reported as the MB-SMF's refusal is: a cause that the table knows, or the generic one with the detail. */
                    const auto refusal = mbsmfRefusal(mbsf_event->result, mbsf_event->problem_details);
                    if (s_policyFailureHandler) s_policyFailureHandler(*ids, refusal.first, refusal.second);
                }
                break;
            case MBSF_LOCAL_EVENT_MBS_SESSION_DELETED:
                ids = reinterpret_cast<UserDataIngDistSessId*>(event->sbi.data);
                UserDataIngSession::setMBSSessionDeleted(*ids);
                break;
            case MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT:
                ids = reinterpret_cast<UserDataIngDistSessId*>(event->sbi.data);
                if (mbsf_event->result == OGS_OK) {
                    UserDataIngSession::setMBSSessionUpdateResult(*ids, std::nullopt, std::nullopt);
                } else {
                    const auto refusal = mbsmfRefusal(mbsf_event->result, mbsf_event->problem_details);
                    UserDataIngSession::setMBSSessionUpdateResult(*ids, refusal.first, refusal.second);
                }
                break;
            default:
                ogs_warn("Unexpected local event: %s", mbsfEventGetName(event));
                break;
            }
            if (ids) delete ids;
            if (mbsf_event && mbsf_event->problem_details) {
                OpenAPI_problem_details_free(mbsf_event->problem_details);
                mbsf_event->problem_details = nullptr;
            }
            return true;
        }
    }
    return false;
}

const char *MBSMFMBSSession::mbsfEventGetName( ogs_event_t *event)
{
    LocalEvent *mbsf_event;

    if (ogs_unlikely(!event)) return "*** No Event ***";

    if (event->id != MBSF_LOCAL) return ogs_event_get_name(event);

    mbsf_event = ogs_container_of(event, LocalEvent, event);

    return mbsfLocalGetName(mbsf_event);
}

const char *MBSMFMBSSession::mbsfLocalGetName(LocalEvent *mbsf_event)
{
    if (ogs_unlikely(!mbsf_event)) return "*** No Event ***";

    switch (mbsf_event->id) {
    case MBSF_LOCAL_EVENT_MBS_SESSION_CREATE:
        return "MBSF_LOCAL_EVENT_MBS_SESSION_CREATE";
    case MBSF_LOCAL_EVENT_MBS_SESSION_CREATE_RESULT:
        return "MBSF_LOCAL_EVENT_MBS_SESSION_CREATE_RESULT";
    case MBSF_LOCAL_EVENT_MBS_SESSION_NOTIFY:
        return "MBSF_LOCAL_EVENT_MBS_SESSION_NOTIFY";
    case MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT:
        return "MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT";
    case MBSF_LOCAL_EVENT_MBS_SESSION_DELETED:
        return "MBSF_LOCAL_EVENT_MBS_SESSION_DELETED";
    case MBSF_LOCAL_EVENT_MBS_SESSION_POLICY_FAILURE:
        return "MBSF_LOCAL_EVENT_MBS_SESSION_POLICY_FAILURE";
    default:
        break;
    }

    return "MBSF_LOCAL_EVENT Unknown";
}

MBSMFMBSSession &MBSMFMBSSession::setServiceType(mb_smf_sc_mbs_service_type_e service_type)
{
    if (m_session) {
        m_session->service_type = service_type;
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setTunnelRequest(bool request_udp_tunnel)
{
    if (m_session) {
        m_session->tunnel_req = request_udp_tunnel;
    }
    return *this;
}

bool MBSMFMBSSession::pushChanges()
{
    if (m_changesInFlight || m_policyHold) {
        m_sendUpdates = true;
        ogs_debug("Delaying pushing changes to MB-SMF");
        return true;
    }
    if (m_policyUpdateNeeded && m_policy && m_policy->flow().established() && !m_deleteRequested) {
        /* The PCF is asked first, and what it answers goes to the MB-SMF with the other changes.
           Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.7. */
        modifyPolicy();
        return true;
    }
    if (mb_smf_sc_mbs_session_push_changes(m_session)) {
        m_changesInFlight = true;
        m_sendUpdates = false;
        return true;
    }
    return false;
}

void MBSMFMBSSession::mbsSessionCallback(mb_smf_sc_mbs_session_t *session, int result, const OpenAPI_problem_details_t *problem_details, void *data)
{
    MBSMFMBSSession *mbs_session = reinterpret_cast<MBSMFMBSSession*>(data);

    /* callback for result of MBS Session create operation */
    mbs_session->m_changesInFlight = false;

    ogs_debug("MB-SMF result callback (%i)", result);

    if (result == OGS_DONE) {
        /* SMF session has gone, stop anything else using it */
        ogs_debug("MBSMFMBSSession::mbsSessionCallback: session %p deleted", mbs_session->m_session);
        mbs_session->m_session = nullptr;
        mbs_session->m_subscription = nullptr;
    }

    /* queue result event, one for each member */
    if (result != OGS_DONE) {
        mbs_session->m_members.setCreateResult(result);
    }
    mbs_session->sendToMembers((result != OGS_DONE)?MBSF_LOCAL_EVENT_MBS_SESSION_CREATE_RESULT:MBSF_LOCAL_EVENT_MBS_SESSION_DELETED,
                               session, result, problem_details);

    /* if we have pending changes, try to send them */
    if (mbs_session->m_sendUpdates) {
        mbs_session->m_sendUpdates = false;
        /* Queued changes that turn out to need no request would otherwise never be answered, and an
           update waiting on their result would wait for ever: reported as applied. */
        if (result != OGS_DONE && !mbs_session->pushChanges()) {
            mbs_session->sendToMembers(MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT, session, OGS_OK, nullptr);
        }
    }
}

void MBSMFMBSSession::mbsSessionUpdateCallback(mb_smf_sc_mbs_session_t *session, int result, const OpenAPI_problem_details_t *problem_details, void *data)
{
    MBSMFMBSSession *mbs_session = reinterpret_cast<MBSMFMBSSession*>(data);

    mbs_session->m_changesInFlight = false;

    ogs_debug("MB-SMF update result callback (%i)", result);

    mbs_session->sendToMembers(MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT, session, result, problem_details);

    if (mbs_session->m_sendUpdates) {
        mbs_session->m_sendUpdates = false;
        if (!mbs_session->pushChanges()) {
            mbs_session->sendToMembers(MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT, session, OGS_OK, nullptr);
        }
    }
}

MBSMFMBSSession &MBSMFMBSSession::setCallback(const UserDataIngDistSessId &dist_sess_id)
{
    m_id = dist_sess_id;
    m_members.reset(dist_sess_id);
    mb_smf_sc_mbs_session_set_callback(m_session, mbsSessionCallback, reinterpret_cast<void*>(this));
    /* An update's result is not a create's. Reported through the create path, a refused update marked
       the MBS Session as failed to be created, and the Distribution Session was taken down with it. */
    mb_smf_sc_mbs_session_set_update_callback(m_session, mbsSessionUpdateCallback, reinterpret_cast<void*>(this));

    return *this;
}

MBSMFMBSSession::DeliveryStatusHandler MBSMFMBSSession::s_deliveryStatusHandler = nullptr;

void MBSMFMBSSession::setDeliveryStatusHandler(DeliveryStatusHandler handler)
{
    s_deliveryStatusHandler = handler;
}

MBSMFMBSSession::PolicyFailureHandler MBSMFMBSSession::s_policyFailureHandler = nullptr;

void MBSMFMBSSession::setPolicyFailureHandler(PolicyFailureHandler handler)
{
    s_policyFailureHandler = handler;
}

MBSMFMBSSession::TmgiAllocatedFirstHandler MBSMFMBSSession::s_tmgiAllocatedFirstHandler = nullptr;

void MBSMFMBSSession::setTmgiAllocatedFirstHandler(TmgiAllocatedFirstHandler handler)
{
    s_tmgiAllocatedFirstHandler = handler;
}

MBSMFMBSSession &MBSMFMBSSession::subscribeToDeliveryStatus()
{
    /* The delivery status is that of a Broadcast MBS Session, and the subscription is made with the Create.
       Basis: 3GPP TS 26.502 V19.6.0, clause 4.6.2. */
    if (!m_session || m_subscription || m_session->service_type != MBS_SERVICE_TYPE_BROADCAST || mb_smf_sc_mbs_session_get_resource_id(m_session)) return *this;
    createStatusSubscription(0, MBS_SESSION_EVENT_BROADCAST_DELIVERY_STATUS, nullptr, 0, this);
    return *this;
}

void MBSMFMBSSession::mbsSessionNotifyCallback(const mb_smf_sc_mbs_status_notification_result_t *notification, void *data)
{
    if (notification->event_type == MBS_SESSION_EVENT_BROADCAST_DELIVERY_STATUS) {
        /* The result is only valid during this callback, so the status, the time and the members of the MBS Session are copied for the event loop. */
        MBSMFMBSSession *mbs_session = reinterpret_cast<MBSMFMBSSession*>(data);
        DeliveryStatusSnapshot *snapshot = new DeliveryStatusSnapshot();
        snapshot->started = (notification->broadcast_delivery_status == BROADCAST_DELIVERY_STARTED);
        snapshot->eventTime = notification->event_time;
        snapshot->members = mbs_session->m_members.members();
        sendLocalNotifyEvent(MBSF_LOCAL_EVENT_MBS_SESSION_NOTIFY, nullptr, snapshot);
        return;
    }
    sendLocalNotifyEvent(MBSF_LOCAL_EVENT_MBS_SESSION_NOTIFY, notification, data);
}

void MBSMFMBSSession::processDeliveryStatus(DeliveryStatusSnapshot *snapshot)
{
    ogs_info("BROADCAST_DELIVERY_STATUS notification:\n"
             "    Event time: %s\n"
             "    Status: %s",
             time_t_to_str(snapshot->eventTime).c_str(), snapshot->started ? "started" : "terminated");
    if (s_deliveryStatusHandler) {
        for (const auto &ids : snapshot->members) s_deliveryStatusHandler(ids, snapshot->started);
    }
    delete snapshot;
}

void MBSMFMBSSession::processMbsSessionNotify(const mb_smf_sc_mbs_status_notification_result_t *notification, void *data)
{
    /* callback for  mb-smf service consumer library receiving an MBS Session notification */
    if (!notification) {
        /* the delivery status, which mbsSessionNotifyCallback() has copied */
        processDeliveryStatus(reinterpret_cast<DeliveryStatusSnapshot*>(data));
        return;
    }
    std::string event_time = time_t_to_str(notification->event_time);
    switch (notification->event_type) {
    case MBS_SESSION_EVENT_MBS_REL_TMGI_EXPIRY:
        ogs_info("MBS_REL_TMGI_EXPIRY notification:\n"
                 "    Event time: %s",
                 event_time.c_str());
        break;
    case MBS_SESSION_EVENT_BROADCAST_DELIVERY_STATUS:
        ogs_info("BROADCAST_DELIVERY_STATUS notification:\n"
                 "    Event time: %s\n"
                 "    Status: %s",
                 event_time.c_str(),
                 (notification->broadcast_delivery_status==BROADCAST_DELIVERY_STARTED)?"started":"terminated");
        break;
    case MBS_SESSION_EVENT_INGRESS_TUNNEL_ADD_CHANGE:
    {
        char *tunnels = NULL;
        mb_smf_sc_mbs_status_notification_ingress_tunnel_addr_t *node;
        ogs_list_for_each(&notification->ingress_tunnel_add_change, node) {
            const char *sep = "";
            tunnels = ogs_mstrcatf(tunnels, "\n      ");
            if (node->ipv4) {
                char buf[INET_ADDRSTRLEN];
                tunnels = ogs_mstrcatf(tunnels, "%s:%u", inet_ntop(AF_INET, node->ipv4, buf, sizeof(buf)), node->port);
                sep = ", ";
            }
            if (node->ipv6) {
                char buf[INET6_ADDRSTRLEN];
                tunnels = ogs_mstrcatf(tunnels, "%s[%s]:%u", sep, inet_ntop(AF_INET6, node->ipv6, buf, sizeof(buf)), node->port);
            }
        }
        ogs_info("INGRESS_TUNNEL_ADD_CHANGE notification:\n"
                 "    Event time: %s\n"
                 "    Tunnels:"
                 "%s",
                 event_time.c_str(),
                 tunnels);
        ogs_free(tunnels);
    }
        break;
    default:
        ogs_warn("Unknown MBS notification '%s' received", notification->event_type_name);
        break;
    }
}

MBSMFMBSSession &MBSMFMBSSession::createStatusSubscription(uint16_t area_session_id, mb_smf_sc_mbs_session_event_type_e event_type, const char *correlation_id, time_t expiry_time, void *callback_data)
{
    m_subscription = mb_smf_sc_mbs_status_subscription_new( area_session_id /* area_session_id */, event_type /* event_type_flags */,
                    correlation_id /* correlation_id */, expiry_time /* expiry_time */, mbsSessionNotifyCallback /* notify_cb */, callback_data /* cb_data */);

    mb_smf_sc_mbs_session_add_subscription(m_session, m_subscription);
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setTmgiRequest(bool tmgi_req)
{
    if (m_session) {
        //mb_smf_sc_mbs_session_set_tmgi_request(m_session, req_tmgi);
        m_session->tmgi_req = tmgi_req;
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::expectTmgiFirst()
{
    /* What is pushed meanwhile is queued by pushChanges(), as it is behind a request in flight. */
    m_tmgiAllocationPending = true;
    m_tmgiRequestSent = false;
    m_changesInFlight = true;
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::requestTmgiFirst()
{
    if (!m_tmgiAllocationPending || m_tmgiRequestSent.exchange(true)) return *this;

    /* The TMGI is made and kept before the request goes, as the answer can come as soon as it is sent. A TMGI that was not allocated yet is a request for a
       new one. */
    mb_smf_sc_tmgi_t *tmgi = mb_smf_sc_tmgi_new();
    mb_smf_sc_tmgi_set_callback(tmgi, tmgiAllocationAnswer, this);
    m_allocatingTmgi = tmgi;
    /* The MB-SMF of the allocation is the one that covers the MBS Service Area of the MBS Session, which the allocation request has no attribute for.
       Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.2. */
    if (m_session) mb_smf_sc_tmgi_set_mbs_service_area(tmgi, m_session->mbs_service_area);
    m_tmgiRequestedAt = std::chrono::steady_clock::now();
    mb_smf_sc_tmgi_send_allocate(tmgi);
    return *this;
}

void MBSMFMBSSession::checkTmgiAllocation()
{
    if (!m_tmgiAllocationPending || !m_tmgiRequestSent) return;

    const std::chrono::microseconds limit(tmgiallocation::answerLimit(std::chrono::microseconds(ogs_local_conf()->time.message.sbi.client_wait_duration)));
    if (!tmgiallocation::overdue(m_tmgiRequestedAt, std::chrono::steady_clock::now(), limit)) return;

    if (m_tmgiAllocationPending.exchange(false)) {
        ogs_error("The MB-SMF did not answer the Nmbsmf_TMGI_Allocate request in time");
        tmgiAllocationFailed(OGS_ETIMEDOUT, nullptr);
    }
}

MBSMFMBSSession &MBSMFMBSSession::expectPolicy(const std::shared_ptr<PcfClient> &client, const std::string &provisioned_mbs_session_id,
                                              bool lookup_binding)
{
    /* What is pushed meanwhile is queued by pushChanges(), as it is behind a request in flight. */
    m_policy = client;
    m_policyProvisionedId = provisioned_mbs_session_id;
    m_policyLookupBinding = lookup_binding;
    m_policyHold = true;
    m_policyStarted = false;
    return *this;
}

void MBSMFMBSSession::startPolicy()
{
    /* Where the TMGI is allocated first, the answer starts the context. */
    if (!m_policy || m_policyStarted || m_tmgiAllocationPending || m_deleteRequested) return;
    m_policyStarted = true;

    std::optional<pcfglue::Tmgi> allocated;
    if (m_afSuppliedTmgi && m_afSuppliedTmgi->mbs_service_id) {
        char *mcc = ogs_plmn_id_mcc_string(&m_afSuppliedTmgi->plmn);
        char *mnc = ogs_plmn_id_mnc_string(&m_afSuppliedTmgi->plmn);
        allocated = pcfglue::Tmgi{m_afSuppliedTmgi->mbs_service_id, mcc ? mcc : "", mnc ? mnc : ""};
        if (mcc) ogs_free(mcc);
        if (mnc) ogs_free(mnc);
    }
    m_policySentServInfo = m_policyServInfo;
    const pcfflow::CreateInput input(pcfglue::createInput(m_policyProvisionedId, allocated, m_policyServInfo, getLocationDependent(), m_policyLookupBinding,
                                                                  m_policyDnn, m_policySnssai));

    std::weak_ptr<int> alive(m_alive);
    m_policy->flow().create(input, [this, alive](const pcfflow::CreateResult &result) {
        if (alive.expired()) return;
        policyCreated(result);
    });
}

OpenAPI_problem_details_t *MBSMFMBSSession::refusalProblemDetails(int status, const std::optional<std::string> &cause) const
{
    const std::optional<std::string> details(pcfglue::refusalDetails(status, cause));
    if (!details) return nullptr;
    cJSON *json = cJSON_Parse(details->c_str());
    OpenAPI_problem_details_t *problem = json ? OpenAPI_problem_details_parseFromJSON(json) : nullptr;
    if (json) cJSON_Delete(json);
    return problem;
}

void MBSMFMBSSession::policyCreated(const pcfflow::CreateResult &result)
{
    if (m_policyReleasing) {
        /* The session was dropped while the context was being created: the context goes with it. */
        m_policyHold = false;
        continuePolicyRelease();
        return;
    }
    if (m_deleteRequested) {
        m_policyHold = false;
        if (result.ok) m_policy->flow().release([](bool) {});
        return;
    }
    if (!result.ok) {
        policyRefused(result.status, result.cause);
        return;
    }
    /* A location dependent MBS service has the MB-SMF given the Area Session Policy ID that the PCF assigned; the MB-SMF uses its own Area Session ID
       where the PCF assigned none.
       Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
    const std::optional<uint16_t> area_policy(pcfglue::areaSessionPolicyForMbsmf(getLocationDependent(), result.areaSessionPolicyId));
    if (m_session && area_policy) {
        if (!m_session->area_session_policy_id) m_session->area_session_policy_id = static_cast<uint16_t*>(ogs_calloc(1, sizeof(uint16_t)));
        *m_session->area_session_policy_id = *area_policy;
    }
    /* An update that came while the context was being made is the first modification of it. */
    m_policyUpdateNeeded = pcfrules::updateGoesToPcf(true, m_policyServInfo != m_policySentServInfo);
    policyStepDone(true);
}

void MBSMFMBSSession::policyRefused(int status, const std::optional<std::string> &cause)
{
    m_policyHold = false;
    m_sendUpdates = false;
    ogs_error("The PCF refused the MBS Application Session Context (status %d, cause %s)", status, cause ? cause->c_str() : "none");
    OpenAPI_problem_details_t *problem = refusalProblemDetails(status, cause);
    /* The MBS Session cannot be created without the context, and what the Distribution Session is told is the result of its creation. */
    m_members.setCreateResult(OGS_ERROR);
    sendToMembers(MBSF_LOCAL_EVENT_MBS_SESSION_POLICY_FAILURE, m_session, OGS_ERROR, problem);
    if (problem) OpenAPI_problem_details_free(problem);
}

void MBSMFMBSSession::policyStepDone(bool created)
{
    m_policyHold = false;
    if (!m_sendUpdates) return;
    m_sendUpdates = false;
    /* What waited for the context goes to the MB-SMF now. A push that needs no request is the result of its changes, as it is for the other answers. */
    if (!pushChanges()) {
        if (created) {
            tmgiAllocationFailed(OGS_ERROR, nullptr);
        } else {
            sendToMembers(MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT, m_session, OGS_OK, nullptr);
        }
    }
}

void MBSMFMBSSession::modifyPolicy()
{
    m_policyUpdateNeeded = false;
    m_policyHold = true;
    /* The changes that go to the MB-SMF follow the answer of the PCF. */
    m_sendUpdates = true;
    const std::string sent(m_policyServInfo);
    std::weak_ptr<int> alive(m_alive);
    m_policy->flow().update(sent, [this, alive, sent](const pcfflow::UpdateResult &result) {
        if (alive.expired()) return;
        policyModified(result, sent);
    });
}

void MBSMFMBSSession::policyModified(const pcfflow::UpdateResult &result, const std::string &sent)
{
    if (m_policyReleasing) {
        m_policyHold = false;
        continuePolicyRelease();
        return;
    }
    if (!result.ok) {
        /* The update is refused with what the PCF refused it for. */
        m_policyHold = false;
        m_sendUpdates = false;
        ogs_error("The PCF refused the update of the MBS Application Session Context (status %d, cause %s)", result.status,
                  result.cause ? result.cause->c_str() : "none");
        OpenAPI_problem_details_t *problem = refusalProblemDetails(result.status, result.cause);
        sendToMembers(MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT, m_session, OGS_ERROR, problem);
        if (problem) OpenAPI_problem_details_free(problem);
        return;
    }
    m_policySentServInfo = sent;
    /* The MB-SMF is told to contact the PCF when the PCF says that its policy has changed.
       Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.7. */
    if (m_session) m_session->contact_pcf_ind = pcfglue::contactPcfIndication(true, result.contactPcfInd, m_contactPcfIndication, true);
    policyStepDone(false);
}

bool MBSMFMBSSession::releasePolicyFirst(bool session_is_over)
{
    if (!m_policy) return false;
    const bool busy = m_policyHold || m_policy->flow().busy();
    if (!busy && !m_policy->flow().established()) return false;

    std::shared_ptr<MBSMFMBSSession> self(weak_from_this().lock());
    if (!self) {
        /* There is no owner to wait for the answer (the object is going away): the context is released and the MB-SMF is asked at once. */
        if (busy) {
            ogs_warn("The MBS Session is released while its context at the PCF is being made, the context is left to the PCF");
        } else {
            m_policy->flow().release([](bool) {});
        }
        return false;
    }
    m_policyReleasing = true;
    m_policyReleaseIsOver = session_is_over;
    m_policyKeepAlive = self;
    if (!busy) continuePolicyRelease();
    return true;
}

void MBSMFMBSSession::continuePolicyRelease()
{
    if (!m_policy->flow().established()) {
        /* Nothing was created, or it is gone: the MB-SMF is asked now. */
        const bool over = m_policyReleaseIsOver;
        m_policyReleasing = false;
        std::shared_ptr<MBSMFMBSSession> keep(std::move(m_policyKeepAlive));
        finishDelete(over);
        return;
    }
    std::weak_ptr<int> alive(m_alive);
    m_policy->flow().release([this, alive](bool deleted) {
        if (alive.expired()) return;
        if (!deleted) ogs_warn("The PCF did not confirm the deletion of the MBS Application Session Context");
        const bool over = m_policyReleaseIsOver;
        m_policyReleasing = false;
        std::shared_ptr<MBSMFMBSSession> keep(std::move(m_policyKeepAlive));
        finishDelete(over);
    });
}

void MBSMFMBSSession::tmgiAllocationFailed(int result, const OpenAPI_problem_details_t *problem_details)
{
    m_changesInFlight = false;
    m_policyHold = false;
    m_sendUpdates = false;
    /* The MBS Session cannot be created without the TMGI, and what the Distribution Session is told is the result of its creation. */
    m_members.setCreateResult(result);
    sendToMembers(MBSF_LOCAL_EVENT_MBS_SESSION_CREATE_RESULT, m_session, result, problem_details);
}

void MBSMFMBSSession::tmgiAllocationAnswer(mb_smf_sc_tmgi_t *tmgi, int result, const OpenAPI_problem_details_t *problem_details, void *data)
{
    MBSMFMBSSession *session = reinterpret_cast<MBSMFMBSSession*>(data);
    if (!session || !tmgi) return;

    /* Only the one that ends the wait acts on the outcome: this answer, or the check that the MB-SMF is overdue. */
    const bool awaited = session->m_tmgiAllocationPending.exchange(false);

    if (result != OGS_OK) {
        ogs_error("Nmbsmf_TMGI_Allocate failed (%i)", result);
        if (awaited) session->tmgiAllocationFailed(result, problem_details);
        return;
    }

    /* The TMGI is the MBSF's from here, and the library is not to call this object about it again: the object may be gone when it has more to report. */
    mb_smf_sc_tmgi_set_callback(tmgi, nullptr, nullptr);
    session->m_allocatingTmgi = nullptr;
    session->m_afSuppliedTmgi = tmgi;
    session->m_tmgiAllocatedFirst = true;
    ogs_info("TMGI allocated before the MBS Session: %s", mb_smf_sc_tmgi_repr(tmgi));

    if (!awaited || session->m_deleteRequested || !session->m_session) {
        /* The MBS Session was dropped, or the wait for the answer ended, before the answer came. */
        ogs_warn("The TMGI was allocated after the MBS Session was given up, it is given back to the MB-SMF");
        mb_smf_sc_tmgi_send_deallocate(tmgi);
        return;
    }

    /* The MBS Session is created with the TMGI as the one in step 7 of the provisioning, which the library sends to the MB-SMF that allocated it.
       Basis: 3GPP TS 26.502 V19.6.0, clause 5.3. */
    mb_smf_sc_mbs_session_set_tmgi(session->m_session, tmgi);
    session->m_changesInFlight = false;
    if (session->m_sendUpdates) {
        session->m_sendUpdates = false;
        if (!session->pushChanges()) session->tmgiAllocationFailed(OGS_ERROR, nullptr);
    }
    /* The context at the PCF is made for the MBS Session identified by the TMGI, which is there now. */
    session->startPolicy();
}

MBSMFMBSSession &MBSMFMBSSession::setTmgi(std::shared_ptr<Tmgi> tmgi)
{
    if (m_session && tmgi) {
        if (m_afSuppliedTmgi) {
            // Replacing an AF-supplied TMGI this object already built and attached, before it
            // was ever pushed to the MB-SMF. mb_smf_sc_mbs_session_set_tmgi() below only
            // overwrites the session's own tmgi pointer, it does not free what it replaces
            // (mbs-session.c's own _mbs_session_set_tmgi(), code-derived) -- free the stale one
            // now rather than leak it.
            mb_smf_sc_tmgi_free(m_afSuppliedTmgi);
            m_afSuppliedTmgi = nullptr;
        }

        m_afSuppliedTmgi = mb_smf_sc_tmgi_new();
        mb_smf_sc_tmgi_set_mbs_service_id(m_afSuppliedTmgi, tmgi->getMbsServiceId().c_str());
        const std::shared_ptr<PlmnId> &plmn_id = tmgi->getPlmnId();
        if (plmn_id) {
            MBSPlmnId mbs_plmn_id(plmn_id);
            mb_smf_sc_tmgi_set_plmn(m_afSuppliedTmgi, mbs_plmn_id.mcc(), mbs_plmn_id.mnc());
        }

        // Ownership, resolved by reading mb-smf-service-consumer's own code rather than
        // assuming it (code-derived, mbs-session.c): mb_smf_sc_mbs_session_set_tmgi() stores
        // the pointer given to it directly ("session->session.tmgi =
        // _priv_tmgi_to_public(tmgi);" in _mbs_session_set_tmgi()) -- it does not copy the
        // mb_smf_sc_tmgi_t. It also clears the session's own tmgi_req flag as a side effect
        // (mbs-session.h's own documented contract for this function: "the ... TMGI request
        // flag and setting a TMGI are mutually exclusive"), and _mbs_session_public_clear()
        // -- run when the session is eventually torn down -- only calls _tmgi_free() "if
        // (session->tmgi_req && session->tmgi != NULL)", i.e. only for a TMGI the library
        // itself allocated via the TMGI-request path. An AF-supplied TMGI set here is
        // therefore never freed by the library at any point; m_afSuppliedTmgi tracks it so
        // this class's own destructor can free it instead.
        mb_smf_sc_mbs_session_set_tmgi(m_session, m_afSuppliedTmgi);
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setActivityStatus(mb_smf_sc_activity_status_e activity_status)
{
    if (m_session) {
        m_session->activity_status = activity_status;
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setNrRedCapUeInfo(const std::optional<std::shared_ptr<NrRedCapUeInfo> > &nr_red_cap_ue_info)
{
    if (m_session) {
        mb_smf_sc_nr_red_cap_ue_info_e info = MBS_SESSION_NR_RED_CAP_UE_INFO_NONE;
        if (nr_red_cap_ue_info.has_value() && nr_red_cap_ue_info.value()) {
            switch (nr_red_cap_ue_info.value()->getValue()) {
            case NrRedCapUeInfo::VAL_NR_REDCAP_UE_ONLY:
                info = MBS_SESSION_NR_RED_CAP_UE_INFO_REDCAP_ONLY;
                break;
            case NrRedCapUeInfo::VAL_BOTH_NR_REDCAP_UE_AND_NON_REDCAP_UE:
                info = MBS_SESSION_NR_RED_CAP_UE_INFO_BOTH;
                break;
            case NrRedCapUeInfo::VAL_NON_REDCAP_UE_ONLY:
                info = MBS_SESSION_NR_RED_CAP_UE_INFO_NON_REDCAP_ONLY;
                break;
            default:
                break;
            }
        }
        /* The target UE classes of the Distribution Session are the NR RedCap UE Information of its MBS Session Context at the MB-SMF.
         * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */
        m_session->nr_red_cap_ue_info = info;
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setActiveTimeRange(const std::optional<std::chrono::system_clock::time_point> &start,
                                                     const std::optional<std::chrono::system_clock::time_point> &end)
{
    if (m_session) {
        /* The library frees each time with the session and sends them in the Create; an instant is given in microseconds since the epoch, as ogs_time_now().
         * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */
        auto set_time = [](ogs_time_t *&field, const std::optional<std::chrono::system_clock::time_point> &value) {
            if (!value.has_value()) {
                if (field) {
                    ogs_free(field);
                    field = nullptr;
                }
                return;
            }
            if (!field) field = static_cast<ogs_time_t*>(ogs_calloc(1, sizeof(ogs_time_t)));
            ogs_assert(field);
            *field = std::chrono::duration_cast<std::chrono::microseconds>(value->time_since_epoch()).count();
        };
        set_time(m_session->start_time, start);
        set_time(m_session->termination_time, end);
    }
    return *this;
}

MBSMFMBSSession &MBSMFMBSSession::setAnyUeInd(bool any_ue_ind)
{
    if (m_session) {
        m_session->any_ue_ind = !any_ue_ind;
        ogs_info("ANY UE ID: IN PARAM: %d, IN MBS SESSION STRUCT: %d", any_ue_ind, m_session->any_ue_ind);
    }
    return *this;

}

void MBSMFMBSSession::sendToMembers(LocalEventId event_id, mb_smf_sc_mbs_session_t *session, int result,
                                    const OpenAPI_problem_details_t *problem_details)
{
    for (const auto &ids : m_members.members()) {
        sendLocalEvent(event_id, session, result, problem_details, ids);
    }
}

void MBSMFMBSSession::addMember(const UserDataIngDistSessId &ids, std::shared_ptr< MbsServiceInfo > mbs_service_info)
{
    std::optional<int> create_result;
    if (!m_members.add(ids, create_result)) return;
    if (mbs_service_info) {
        {
            std::lock_guard<std::mutex> lock(m_servInfoMutex);
            m_memberServInfo[ids] = mbs_service_info;
        }
        /* The member brings its own information: the session now has the combination of it and of the others'.
           Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
        if (applyCombinedServiceInfo()) pushChanges();
    }
    /* The MB-SMF may have answered before this member joined; it is told the same answer. */
    if (create_result) {
        sendLocalEvent(MBSF_LOCAL_EVENT_MBS_SESSION_CREATE_RESULT, m_session, *create_result, nullptr, ids);
    }
}

std::size_t MBSMFMBSSession::memberCount() const
{
    return m_members.size();
}

void MBSMFMBSSession::deleteSessionFor(const UserDataIngDistSessId &ids, bool session_is_over)
{
    switch (m_members.leave(ids)) {
    case MultiplexMembers::Leave::Detached:
        /* The MB-SMF session stays for the other members, with the combination of what they give; this one is told it is gone. */
        {
            std::lock_guard<std::mutex> lock(m_servInfoMutex);
            m_memberServInfo.erase(ids);
        }
        sendLocalEvent(MBSF_LOCAL_EVENT_MBS_SESSION_DELETED, m_session, OGS_DONE, nullptr, ids);
        if (applyCombinedServiceInfo()) pushChanges();
        return;
    case MultiplexMembers::Leave::AlreadyGone:
        /* This member has left already (the teardown paths call this more than once for the same member) and the
           others still hold the session. */
        return;
    case MultiplexMembers::Leave::DeleteSession:
        break;
    }
    deleteSession(session_is_over);
}

void MBSMFMBSSession::setActivityStatusFor(const UserDataIngDistSessId &ids, mb_smf_sc_activity_status_e activity_status)
{
    const bool active = m_members.setActive(ids, activity_status == MBS_SESSION_ACTIVITY_STATUS_ACTIVE);
    setActivityStatus(active ? MBS_SESSION_ACTIVITY_STATUS_ACTIVE : MBS_SESSION_ACTIVITY_STATUS_INACTIVE);
}

void MBSMFMBSSession::sendLocalNotifyEvent(LocalEventId event_id, const mb_smf_sc_mbs_status_notification_result_t *notification, void *data)
{
    int rv;

    LocalEvent* event = static_cast<LocalEvent*>(ogs_calloc(1, sizeof(*event)));

    ogs_assert(event);

    event->id = event_id;
    event->event.id = MBSF_LOCAL;
    event->event.sbi.data = data;

    event->mbs_session = nullptr;
    event->problem_details = nullptr;
    event->notification = notification;

    rv = ogs_queue_push(ogs_app()->queue, &event->event);
    if (rv != OGS_OK) {
        ogs_error("Failed to push MBSF local event onto the evet queue");
        return;
    }
    /* process the event queue */
    ogs_pollset_notify(ogs_app()->pollset);
}

void MBSMFMBSSession::sendLocalEvent(LocalEventId event_id, mb_smf_sc_mbs_session_t *session, int result, const OpenAPI_problem_details_t *problem_details, const UserDataIngDistSessId &ids)
{
    int rv;

    LocalEvent* event = static_cast<LocalEvent*>(ogs_calloc(1, sizeof(*event)));

    ogs_assert(event);

    event->id = event_id;
    event->event.id = MBSF_LOCAL;
    event->event.sbi.data = new UserDataIngDistSessId(ids);

    event->mbs_session = session;
    if (problem_details) {
        event->problem_details = OpenAPI_problem_details_copy(nullptr, const_cast<OpenAPI_problem_details_t*>(problem_details));
    }
    event->result = result;

    rv = ogs_queue_push(ogs_app()->queue, &event->event);
    if (rv != OGS_OK) {
        ogs_error("Failed to push MBSF local event onto the evet queue");
        return;
    }
    /* process the event queue */
    ogs_pollset_notify(ogs_app()->pollset);
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

