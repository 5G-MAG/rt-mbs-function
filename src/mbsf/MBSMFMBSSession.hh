#ifndef _MBSF_MBSMF_MBS_SESSION_HH_
#define _MBSF_MBSMF_MBS_SESSION_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS: MBSMF MBS Session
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
#include "MultiplexMembers.hh"
#include "ogs-sbi.h"
#include "mb-smf-service-consumer.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <map>
#include <vector>
#include <optional>
#include <memory>
#include <optional>
#include <any>

#include "common.hh"
#include "PcfClient.hh"
#include "MbsSessionNetworkRules.hh"
#include "PcfGlueRules.hh"
#include "MbsSecurityContextRules.hh"
#include "UserDataIngSession.hh"

namespace reftools::mbsf {
    class AssociatedSessionId;
    class ExternalMbsServiceArea;
    class MbsServiceArea;
    class MbsServiceInfo;
    class NrRedCapUeInfo;
    class Tmgi;
}

MBSF_NAMESPACE_START

class Open5GSEvent;

class MBSMFMBSSession : public std::enable_shared_from_this<MBSMFMBSSession> {
public:
    using UserDataIngDistSessId = UserDataIngSession::UserDataIngDistSessId;

    MBSMFMBSSession();
    MBSMFMBSSession(mb_smf_sc_mbs_session_t *session);
    MBSMFMBSSession(MBSMFMBSSession &&other) = delete;
    MBSMFMBSSession(const MBSMFMBSSession &other) = delete;
    MBSMFMBSSession &operator=(MBSMFMBSSession &&other) = delete;
    MBSMFMBSSession &operator=(const MBSMFMBSSession &other) = delete;
    virtual ~MBSMFMBSSession();

    enum OgsExtendedEventId : int {
        MBSF_LOCAL = OGS_MAX_NUM_OF_PROTO_EVENT + 1500
    };

    enum LocalEventId : int {
        MBSF_LOCAL_EVENT_NONE = 0,
        MBSF_LOCAL_EVENT_MBS_SESSION_CREATE,
        MBSF_LOCAL_EVENT_MBS_SESSION_CREATE_RESULT,
        MBSF_LOCAL_EVENT_MBS_SESSION_DELETED,
        MBSF_LOCAL_EVENT_MBS_SESSION_NOTIFY,
        MBSF_LOCAL_EVENT_MBS_SESSION_UPDATE_RESULT,
        MBSF_LOCAL_EVENT_MBS_SESSION_POLICY_FAILURE,
        MBSF_LOCAL_EVENT_MAX
    };

    struct LocalEvent {
        ogs_event_t event;
        LocalEventId id;
        mb_smf_sc_mbs_session_t *mbs_session;
        OpenAPI_problem_details_s *problem_details;
        const mb_smf_sc_mbs_status_notification_result_t *notification;
        int result;
    };

    static bool processEvent(Open5GSEvent &event);

    mb_smf_sc_mbs_service_type_e getServiceType() const;
    bool getTunnelRequest() const;
    bool getTmgiRequest() const;
    mb_smf_sc_activity_status_e getActivityStatus() const;
    bool getAnyUeInd() const;
    bool getLocationDependent() const;

    // The reduced MBS Service Area the MB-SMF created this session over, or nullptr unless it
    // trimmed the area that was requested. TS 29.532 V18.6.0 clause 5.3.2.2.1 obliges the MB-SMF
    // to report the reduction in redMbsServArea; this is where it becomes visible to the rest of
    // this component. The requested area is left as it was set, so the two can be compared.
    std::shared_ptr<reftools::mbsf::MbsServiceArea> getReducedServiceArea() const;
    /** The groups of the MBS Service Area, one per MB-SMF, that the library made when the TMGI allocation or the creation was refused because no single MB-SMF covers
     * the area; empty otherwise. Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.2. */
    std::vector<std::shared_ptr<reftools::mbsf::MbsServiceArea> > getRefusedAreaGroups() const;


    MBSMFMBSSession &setAssociatedSessionId(std::shared_ptr<reftools::mbsf::AssociatedSessionId> associated_session_id);
    MBSMFMBSSession &setAssociatedSessionIdString(const std::string &associated_session_id);
    /** Give the MB-SMF the multicast session security context of the MSK and the MTK @p keys, in the Create request or in an Update. Nothing is changed (false) when the MB-SMF
     * has been given those keys already, and a session of another service type than multicast takes none.
     * Basis: 3GPP TS 23.247 V19.3.0, clause 6.13. */
    bool setSecurityKeys(const mbssecuritycontext::KeyInfo &keys);
    /** The keys that the session has been given, nothing before the first. */
    const std::optional<mbssecuritycontext::KeyInfo> &securityKeys() const { return m_securityKeys; }
    MBSMFMBSSession &setSession(mb_smf_sc_mbs_session_t *session);
    MBSMFMBSSession &setSubscription(mb_smf_sc_mbs_status_subscription_t *subscription);
    MBSMFMBSSession &createStatusSubscription(uint16_t area_session_id, mb_smf_sc_mbs_session_event_type_e event_type,
                const char *correlation_id, time_t expiry_time, void *callback_data);
    /** Subscribes to the delivery status of a Broadcast MBS Session at the MB-SMF, which the subscription made with the Create reports as Session started, User Data
     * delivery started and Session released (see MbsSessionStatusRules.hh). Nothing is subscribed for a Multicast MBS Session, which has no such status.
     * Called before the Create is pushed. */
    MBSMFMBSSession &subscribeToDeliveryStatus();
    /** What is done with the delivery status the MB-SMF reported for the MBS Session that @p ids is a member of: started, or terminated. */
    using DeliveryStatusHandler = void (*)(const UserDataIngDistSessId &ids, bool started);
    static void setDeliveryStatusHandler(DeliveryStatusHandler handler);
    /** Tells whether the TMGI of the MBS Session that @p ids is a member of is the one the MBSF allocated before it, with Nmbsmf_TMGI_Allocate (mbsf.tmgiAllocation first).
     * Set by MBSFEventHandler as the Ingest Session knows it; without a handler the answer is no. */
    using TmgiAllocatedFirstHandler = bool (*)(const UserDataIngDistSessId &ids);
    static void setTmgiAllocatedFirstHandler(TmgiAllocatedFirstHandler handler);
    MBSMFMBSSession &setServiceType(mb_smf_sc_mbs_service_type_e service_type);
    MBSMFMBSSession &setTunnelRequest(bool request_udp_tunnel);
    MBSMFMBSSession &setCallback(const UserDataIngDistSessId &ids);
    MBSMFMBSSession &setTmgiRequest(bool req_tmgi);
    MBSMFMBSSession &setTmgi(std::shared_ptr<reftools::mbsf::Tmgi> tmgi);
    MBSMFMBSSession &setActivityStatus(mb_smf_sc_activity_status_e activity_status);
    MBSMFMBSSession &setAnyUeInd(bool any_ue_ind);
    MBSMFMBSSession &setNrRedCapUeInfo(const std::optional<std::shared_ptr<reftools::mbsf::NrRedCapUeInfo> > &nr_red_cap_ue_info);
    /** The MBS activation time and the MBS termination time of the MBS Session: the first start and the last end of the active periods of its Ingest Session,
     *  an absent one for an Ingest Session that is active until further notice. The library sends them in the Create request only. */
    MBSMFMBSSession &setActiveTimeRange(const std::optional<std::chrono::system_clock::time_point> &start,
                                        const std::optional<std::chrono::system_clock::time_point> &end);
    MBSMFMBSSession &setServiceInfo(std::shared_ptr<reftools::mbsf::MbsServiceInfo> mbs_service_info);
    /** The MBS Service Information that the member \p ids of the multiplex gives. The MBS Session has the combination of what its members give (ServiceInfoCombination.hh);
     *  for a session of one member that is what it gives, as setServiceInfo() does. The changes are pushed by the caller, as they are for the other setters. */
    MBSMFMBSSession &setServiceInfoFor(const UserDataIngDistSessId &ids, std::shared_ptr<reftools::mbsf::MbsServiceInfo> mbs_service_info);
    MBSMFMBSSession &setExternalServiceArea(std::shared_ptr<reftools::mbsf::ExternalMbsServiceArea> ext_mbs_service_area);
    MBSMFMBSSession &setServiceArea(std::shared_ptr<reftools::mbsf::MbsServiceArea> mbs_service_area);
    MBSMFMBSSession &setFsaId(const std::string &mbs_fsa_id);
    MBSMFMBSSession &setLocationDependent(bool location_dependent);
    /** The Data Network Name and the S-NSSAI of the MBS Session, which the MBSF selects (mbsf.mbsSessionDnn, mbsf.mbsSessionSnssai). The library sends them in the Create
     * request only, and the context at the PCF has them where there is one.
     * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */
    MBSMFMBSSession &setNetwork(const std::optional<std::string> &dnn, const std::optional<mbssessionnetwork::Snssai> &snssai);

    void deleteSession(bool session_is_over = false);

    /** The TMGI of the MBS Session is allocated with the Nmbsmf_TMGI_Allocate service operation before the MBS Session is created (mbsf.tmgiAllocation first).
     *
     * expectTmgiFirst() is called before the changes of the MBS Session are put together: what is pushed from then on waits for the TMGI. requestTmgiFirst() is
     * called once they are, and sends the request to the MB-SMF. The answer sets the TMGI on the session, and the creation of the MBS Session follows with it. An
     * error answer, or none within the time the MBSF waits (checkTmgiAllocation()), is the result of the creation of the MBS Session.
     * Basis: 3GPP TS 26.502 V19.6.0, clause 5.3. */
    MBSMFMBSSession &expectTmgiFirst();
    MBSMFMBSSession &requestTmgiFirst();
    void checkTmgiAllocation();
    /** The TMGI of this session is the one that the MBSF allocated before it, and the MBS Application Provider and the MB-SMF had no part in it. */
    bool tmgiAllocatedFirst() const { return m_tmgiAllocatedFirst; }
    /** The result of the allocation, as the library reports it. Public for the test, the library is the one that calls it. */
    static void tmgiAllocationAnswer(mb_smf_sc_tmgi_t *tmgi, int result, const OpenAPI_problem_details_t *problem_details, void *data);

    /** The MBSF interacts with the PCF for this MBS Session (mbsf.mbsPolicyAuthorization): the MBS Application Session Context is created at the PCF before the
     * MBS Session is created at the MB-SMF, and the MB-SMF is not given the MBS Service Information (setServiceInfo() keeps it for the PCF).
     *
     * expectPolicy() is called before the changes of the MBS Session are put together, as expectTmgiFirst() is: what is pushed from then on waits for the
     * context. startPolicy() is called once they are, and creates the context, once the TMGI is there where it is to be allocated first. The context created,
     * the MBS Session is created at the MB-SMF, with the Area Session Policy ID of the PCF for a location dependent MBS service. A refusal of the PCF, or no
     * answer from it, is the result of the creation of the MBS Session, and is the policy control failure of the Distribution Session.
     * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
    MBSMFMBSSession &expectPolicy(const std::shared_ptr<PcfClient> &client, const std::string &provisioned_mbs_session_id, bool lookup_binding);
    void startPolicy();
    /** The MBSF tells the MB-SMF that the PCF has to be contacted with an update that changes the MBS Service Information, where it does not interact with the
     * PCF (mbsf.mbsContactPcfIndication).
     * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.7. */
    MBSMFMBSSession &setContactPcfIndication(bool configured) { m_contactPcfIndication = configured; return *this; }
    /** The MBSF interacts with the PCF for this MBS Session. */
    bool interactsWithPcf() const { return !!m_policy; }
    /** What is done with the refusal of the PCF to create the context of the MBS Session that @p ids is a member of. Set by MBSFEventHandler as the Ingest Session
     * records it; without a handler the refusal is dropped. */
    using PolicyFailureHandler = void (*)(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                                          const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json);
    static void setPolicyFailureHandler(PolicyFailureHandler handler);

    /* Whether the MB-SMF is asked to de-allocate the TMGI of the session once it has released it (TmgiRelease.hh); the TMGI the MBSF asked the MB-SMF
       for is told here, as the library does not keep who asked. */
    MBSMFMBSSession &setTmgiRequestedByMbsf(bool requested);
    void armTmgiDeallocation(bool session_is_over);

    /* One MB-SMF MBS Session can carry several MBS Distribution Sessions of an MBS User Data Ingest Session
       that are flagged as a multiplex, TS 29.580 V18.8.0 table 6.2.6.2.4-1 multiplexedServFlag: "forms part of
       a set of MBS Distribution Sessions under the same parent MBS User Data Ingest Session with identical or
       empty set(s) of target service areas and multiplexed onto the same MBS Session". The session is created
       by the first of them, the member it was made for. Every other member is added here, hears the results
       of the MB-SMF as the first does, and leaves it through deleteSessionFor(): the MB-SMF is asked to release
       the session only when the last member leaves. A session with one member behaves as it always did. */
    void addMember(const UserDataIngDistSessId &ids, std::shared_ptr<reftools::mbsf::MbsServiceInfo> mbs_service_info = nullptr);
    void deleteSessionFor(const UserDataIngDistSessId &ids, bool session_is_over);
    /* The activity status the MB-SMF is told is ACTIVE while any member is, INACTIVE otherwise. */
    void setActivityStatusFor(const UserDataIngDistSessId &ids, mb_smf_sc_activity_status_e activity_status);
    std::size_t memberCount() const;

    /* True when a result for these changes will be reported: a request was sent, or one is queued
       behind the request in flight. */
    bool pushChanges();
    bool resultPending() const { return m_changesInFlight || m_sendUpdates || m_policyHold; };

    mb_smf_sc_mbs_session_t *mbsmfMBSSession() const { return m_session; };
    ogs_sockaddr_t *tunnelAddr() const { return m_session?m_session->mb_upf_udp_tunnel:nullptr; };
    mb_smf_sc_ssm_addr_t *ssm() const { return m_session?m_session->ssm:nullptr; };
    const char *tmgi();

    operator bool() const { return !!m_session; };
    static const char *mbsfEventGetName(ogs_event_t *event);
    static const char *mbsfLocalGetName(LocalEvent *mbsf_event);

private:
    static void mbsSessionCallback(mb_smf_sc_mbs_session_t *session, int result, const OpenAPI_problem_details_s*  problem_details, void *data);
    static void mbsSessionUpdateCallback(mb_smf_sc_mbs_session_t *session, int result, const OpenAPI_problem_details_s*  problem_details, void *data);
    static void mbsSessionNotifyCallback(const mb_smf_sc_mbs_status_notification_result_t *notification, void *data);
    static void sendLocalEvent(LocalEventId event_id, mb_smf_sc_mbs_session_t *session, int result, const OpenAPI_problem_details_t *problem_details, const UserDataIngDistSessId &ids);
    static void sendLocalNotifyEvent(LocalEventId event_id, const mb_smf_sc_mbs_status_notification_result_t *notification, void *data);
    static void processMbsSessionNotify(const mb_smf_sc_mbs_status_notification_result_t *notification, void *data);

    /* What a delivery status notification has to carry to the event loop: the library's result is only valid during its callback. */
    struct DeliveryStatusSnapshot {
        bool started;
        time_t eventTime;
        std::vector<UserDataIngDistSessId> members;
    };
    static void processDeliveryStatus(DeliveryStatusSnapshot *snapshot);
    static DeliveryStatusHandler s_deliveryStatusHandler;
    static TmgiAllocatedFirstHandler s_tmgiAllocatedFirstHandler;
    static PolicyFailureHandler s_policyFailureHandler;

    mb_smf_sc_mbs_session_t *m_session;
    std::optional<mbssecuritycontext::KeyInfo> m_securityKeys;
    mb_smf_sc_mbs_status_subscription_t *m_subscription;
    // Owned by this class, not by m_session: see setTmgi()'s own comment for the ownership
    // contract this rests on (mb-smf-service-consumer's mbs-session.c, code-derived).
    mb_smf_sc_tmgi_t *m_afSuppliedTmgi;
    bool m_tmgiRequestedByMbsf = false;
    // The TMGI that the MBSF asks the MB-SMF for before the MBS Session (expectTmgiFirst()). It is the library's until the answer, and then this object's, as
    // m_afSuppliedTmgi is (m_tmgiAllocatedFirst).
    mb_smf_sc_tmgi_t *m_allocatingTmgi = nullptr;
    // Set between expectTmgiFirst() and the answer, or the end of the wait for it, whichever comes first, and only the one that clears it acts on the outcome.
    std::atomic<bool> m_tmgiAllocationPending{false};
    std::atomic<bool> m_tmgiRequestSent{false};
    bool m_tmgiAllocatedFirst = false;
    std::chrono::steady_clock::time_point m_tmgiRequestedAt;
    void tmgiAllocationFailed(int result, const OpenAPI_problem_details_t *problem_details);
    // The MBS Application Session Context of this session at the PCF, where the MBSF interacts with the PCF (expectPolicy()).
    std::shared_ptr<PcfClient> m_policy;
    std::string m_policyProvisionedId;
    std::string m_policyDnn;
    std::string m_policySnssai;
    bool m_policyLookupBinding = true;
    // Set from expectPolicy() until the context is created, and while it is modified: what is pushed meanwhile waits for it.
    bool m_policyHold = false;
    bool m_policyStarted = false;
    // The MBS Service Information as the Distribution Session has it, and as the PCF has it.
    std::string m_policyServInfo;
    std::string m_policySentServInfo;
    bool m_policyUpdateNeeded = false;
    // Without the PCF: the MBS Service Information as the MB-SMF was last given it, and whether a change of it is given with the indication to contact the PCF.
    std::string m_mbsmfServInfo;
    bool m_contactPcfIndication = false;
    // The release of the context before the release of the MBS Session (deleteSession()): the session is kept alive until the PCF has answered.
    bool m_policyReleasing = false;
    bool m_policyReleaseIsOver = false;
    std::shared_ptr<MBSMFMBSSession> m_policyKeepAlive;
    // The callbacks of the PCF client are given to this token: they are not called for an object that is gone.
    std::shared_ptr<int> m_alive = std::make_shared<int>(0);
    void policyCreated(const pcfflow::CreateResult &result);
    void policyRefused(int status, const std::optional<std::string> &cause);
    void policyModified(const pcfflow::UpdateResult &result, const std::string &sent);
    void policyStepDone(bool created);
    void modifyPolicy();
    bool releasePolicyFirst(bool session_is_over);
    void continuePolicyRelease();
    void finishDelete(bool session_is_over);
    OpenAPI_problem_details_t *refusalProblemDetails(int status, const std::optional<std::string> &cause) const;

    std::atomic<bool> m_changesInFlight;
    std::atomic<bool> m_sendUpdates;
    // Set once deleteSession() has asked the MB-SMF to release this session, so a second call is a
    // no-op. See deleteSession() for why a second call happens at all.
    std::atomic<bool> m_deleteRequested;
    UserDataIngDistSessId m_id;

    /* Sends the event to every member. */
    void sendToMembers(LocalEventId event_id, mb_smf_sc_mbs_session_t *session, int result,
                       const OpenAPI_problem_details_t *problem_details);

    MultiplexMembers m_members;

    /* The MBS Service Information that each member gave, and the text of the combination that the session has; a change of the members or of what they gave that changes the
       combination is pushed to the MB-SMF (or to the PCF). Guarded by m_servInfoMutex, as the members come and go on other threads. */
    mutable std::mutex m_servInfoMutex;
    std::map<UserDataIngDistSessId, std::shared_ptr<reftools::mbsf::MbsServiceInfo> > m_memberServInfo;
    std::string m_combinedServInfo;
    /** Gives the session the combination of the members' information when it is not the one it has; true when it did. */
    bool applyCombinedServiceInfo();
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_MBSMF_MBS_SESSION_HH_ */

