# ifndef _MBSF_USER_DATA_ING_SESSION_HH_
#define _MBSF_USER_DATA_ING_SESSION_HH_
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

#include "ogs-app.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include "mb-smf-service-consumer.h"

#include <any>
#include <chrono>
#include <functional>
#include <atomic>
#include <memory>
#include <tuple>
#include <mutex>
#include <set>

#include <rtsdp/SDP.hh>

#include "openapi/model/DistSessionState.h"
#include "openapi/model/MBSUserDataIngSession.h"
#include "openapi/model/MbsDistSessFailure.h"
#include "openapi/model/MbsDistSessFailureSets.h"
#include "openapi/model/DistSessionFailure.h"
#include "openapi/model/ReducedMbsServArea.h"
#include "openapi/model/MBSDistributionSessionInfo.h"
#include "common.hh"
#include "AlwaysActive.hh"
#include "ActivePeriods.hh"
#include "ActivePeriodsRepRule.hh"
#include "DistributionSessionInfo.hh"
#include "SessionRelease.hh"
#include "SubscribedEvents.hh"

namespace fiveg_mag_reftools {
    class CJson;
}

namespace reftools::mbsf {
    class DistSession;
    class PacketDistrMethInfo;
    class Ssm;
    class Tmgi;
}

MBSF_NAMESPACE_START

class ActivePeriods;
class AlwaysActive;
class CarouselObject;
class MBSMFMBSSession;
class ObjManifest;
class Open5GSEvent;
class Open5GSSBINFInstance;
class Open5GSSBIRequest;
class Open5GSSBIObject;
class Open5GSTimer;
class ServiceScheduleDesc;
class UserService;
class UserServiceAnnBundle;
class UserServiceDesc;

class UserDataIngSession : public std::enable_shared_from_this<UserDataIngSession> {
public:
    using SysTimeMS = std::chrono::system_clock::time_point;
    using DateTime = std::chrono::system_clock::time_point;
    using ActPeriodsType = reftools::mbsf::MBSUserDataIngSession::ActPeriodsType;
    using ActPeriodsRepRuleType = reftools::mbsf::MBSUserDataIngSession::ActPeriodsRepRuleType;

    //Pair containing User Data Ing Session Id and key for the Dist Session Info
    using UserDataIngDistSessId = std::pair<std::string, std::string>;

    //Pair containing Distribution Session ID sent to the MBSTF and the above UserDataIngDistSessId
    using SessionIdContainer = std::pair<std::string, std::shared_ptr< UserDataIngDistSessId >>;
    struct StateRequest {
        std::string ingSessionId;
        reftools::mbsf::DistSessionState::Enum state;
    };
    /** A file that the MBSTF is to send in-band in the FLUTE session of a Distribution Session (see InBandMetadataRules.hh). */
    struct InBandRequest {
        std::string ingSessionId;
        std::string distSessionKey;
        std::string contentType;
        std::string contentLocation;
        std::string content;
    };

    enum class MBSSessionState {
        NO = 0,       // no session
        CREATED,      // session successfully created
        DELETED,      // session successfully deleted
        FAILED        // session creation failed
    };

    struct ContextData {
        std::string ingSessionId;
        std::string distSessionInfoKey;
        std::shared_ptr<DistributionSessionInfo> distributionSessionInfo;
        std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> info;
        std::shared_ptr<reftools::mbsf::Ssm> ssm;
        in_port_t ssm_port;
        std::shared_ptr<Open5GSSBIRequest> request;
        ogs_pool_id_t streamId;
        std::shared_ptr<MBSMFMBSSession> MBSSession = nullptr;
        MBSSessionState MBSSessionStatus = MBSSessionState::NO;
        std::optional<fiveg_mag_reftools::ProblemCause> mbsmfProblemCause = std::nullopt;
        std::optional<fiveg_mag_reftools::CJson> mbsmfProblemDetailJson = std::nullopt;
        // The Distribution Session as stored before the update now in flight changed it, restored if the
        // MB-SMF refuses that update. Null when no content update is outstanding.
        std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> preUpdateInfo = nullptr;
        bool receivedMBSTFResponse = false;
        // The MBSTF refused or failed the creation of this Distribution Session (receivedMBSTFResponse is then also set,
        // as the answer is in).
        bool mbstfCreateFailed = false;
        bool receivedMBSTFPatchResponse = false;
        bool patchUpdateSucceded = false;
        bool stateUpdate = false;
        bool needsUpdate = false;
        // The MBSTF reported an error while this Distribution Session was ACTIVE and the MBSF stopped it (see SevereErrorHold.hh). Kept until the schedule
        // is no longer ACTIVE, so that the schedule does not put the Distribution Session back to ACTIVE in the same active period. Guarded by m_distSessInfosMutex.
        bool severeErrorHold = false;
        // Where the Distribution Session is in the release after a severe error and the establishment at the next active period (see SessionRelease.hh).
        // Guarded by m_distSessInfosMutex.
        sessionrelease::ReleaseCycle release;
        /** Whether the Distribution Session is left out of the announcement: it was stopped by a severe error, or it is being released or established. */
        bool advertisementWithheld() const { return severeErrorHold || release.active(); }
        /** The Distribution Session has been ESTABLISHED or ACTIVE and not withheld at some time, so the announcement describes it from then on (SessionAnnouncementRules.hh).
         * Guarded by m_distSessInfosMutex. */
        bool announcedBefore = false;
        /** Whether the announcement describes the Distribution Session now; it records that the Distribution Session is announced once it is advertised.
         * The caller holds m_distSessInfosMutex. */
        bool describedInAnnouncement();
        bool markForDeletion = false;
        /** The entity of the Distribution Session is held INACTIVE: it was provisioned by the Application Provider and the MBSTF has not created its replica yet, so
         * the answer to the provisioning says INACTIVE, and the entity moves to the state of the schedule when the replica is created (see EntityState.hh).
         * Guarded by m_distSessInfosMutex. */
        bool entityHeld = false;
        /** The Associated Delivery Procedure Description (the XML text) that the clients of the Distribution Session were last given, by the announcement of the parameters
         * of the object repair or by an ADPD sent in-band; empty before the replica is created. Guarded by m_distSessInfosMutex. */
        std::string adpdSent;
        /** The keys (MSK ID and MTK ID) of the MIKEY message that was last sent in-band for the Distribution Session; empty when none was. Guarded by m_distSessInfosMutex. */
        std::string mikeySent;
        /** The state that the Application Provider gave with the Distribution Session when it provisioned it, where the MBSF takes one (mbsf.requestedDistSessState), which
         * the schedule is asked with while the entity is held. Guarded by m_distSessInfosMutex. */
        std::optional<std::shared_ptr<reftools::mbsf::DistSessionState>> askedState;
        std::string distSessionId = std::string{};
        bool MBSTFDistSessionDeleted = false;
        std::string mbstfNFInstanceId = std::string{};
        std::string mbstfDistSessionId = std::string{};
        bool distSessionState = false;
        mb_smf_sc_tmgi_t *tmgi = nullptr;
        // AF-supplied TMGI for a Broadcast Distribution Session identified by an
        // mbsSessionId.tmgi, as distinct from the field above (the TMGI *returned* by MB-SMF
        // after a TMGI-allocation request). TS 23.247 V18.8.0 cl.7.1.1.2 step 8 lists
        // "[MBS Session ID]" and "[TMGI allocation request]" as separate, coexisting Create
        // parameters; TS 29.580 V18.8.0 cl.5.3.2.2.2 confirms the same at this northbound API.
        // Carried from parse time (UserDataIngSession.cc's mbsSessionId branch) to
        // createMbsSession(), which calls MBSMFMBSSession::setTmgi() with it instead of
        // setTmgiRequest(true) -- the two are mutually exclusive by the vendored
        // mb-smf-service-consumer library's own contract (mbs-session.h's own documented
        // contract for mb_smf_sc_mbs_session_set_tmgi()).
        std::shared_ptr<reftools::mbsf::Tmgi> afSuppliedTmgi = nullptr;
        // The TMGI of this Distribution Session is one that the MB-SMF allocated at the request of the MBSF, with the MBS Session (TS 29.580 V19.6.0
        // clause 5.3.2.2.2). It stays set when the MBS Session is created again under that TMGI, and tells the MBSF the TMGI is its own to de-allocate.
        bool tmgiRequestedFromMbsmf = false;
        std::string mbstfNotificationUrl = std::string{};
        // The subscription that the MBSF made at the MBSTF with a StatusSubscribe request of its own (mbsf.mbstfStatusSubscription "separate"), as the MBSTF
        // identified it, for the StatusUnsubscribe. Empty when there is none. Guarded by m_distSessInfosMutex.
        std::string mbstfSubscriptionId = std::string{};
        // When the MBSTF gave the subscription an expiry time: the time after which the subscription becomes invalid, the lifetime that the MBSTF granted, when the
        // MBSF renews it and whether a renewal is in flight. Guarded by m_distSessInfosMutex.
        std::optional<std::chrono::system_clock::time_point> mbstfSubscriptionExpiry = std::nullopt;
        std::chrono::seconds mbstfSubscriptionLifetime = std::chrono::seconds(0);
        std::chrono::system_clock::time_point mbstfSubscriptionRenewAt = std::chrono::system_clock::time_point{};
        bool mbstfSubscriptionRenewing = false;
        uint64_t tsi;
        reftools::mbsf::DistSessionState last_requested_state;
        reftools::mbsf::DistSessionState last_reported_state;
        std::shared_ptr<reftools::mbsf::DistSession> distSession = nullptr;
        std::shared_ptr<LIBRTSDP_NAMESPACE_NAME(SDP)> sdp = nullptr;
        // Captured here, at construction time, rather than looked up later inside the static
        // createMbsSession() through locate(ingSessionId). This is an instance method of the owning
        // UserDataIngSession, so it can call mbsUserService() directly; the later lookup would race
        // against this object's own registration into the id->instance map and lose, since the
        // ContextData is built and createMbsSession() invoked on it before the constructing
        // UserDataIngSession finishes registering itself, leaving the value silently defaulted to
        // MULTICAST. See createMbsSession().
        std::string userServType = std::string{};
    };

    UserDataIngSession(fiveg_mag_reftools::CJson &json, bool as_request);
    UserDataIngSession(const std::shared_ptr<reftools::mbsf::MBSUserDataIngSession> &mbs_user_service);
    UserDataIngSession() = delete;
    UserDataIngSession(UserDataIngSession &&other) = delete;
    UserDataIngSession(const UserDataIngSession &other) = delete;
    UserDataIngSession &operator=(UserDataIngSession &&other) = delete;
    UserDataIngSession &operator=(const UserDataIngSession &other) = delete;

    UserDataIngSession(const std::string &user_data_ing_session_id, const std::string &mbs_user_service_id,
                    const std::map<std::string, std::shared_ptr< DistributionSessionInfo > > &distribution_session_infos);

    virtual ~UserDataIngSession();

    fiveg_mag_reftools::CJson json(bool as_request) const;

    enum OgsExtendedEventId : int {
        MBSF_LOCAL_SEND_MBSTF_REQ_BUILD = OGS_MAX_NUM_OF_PROTO_EVENT + 1600,
        MBSF_LOCAL_SEND_MBSTF_DELETE_SESSION,
        MBSF_LOCAL_SEND_MBSTF_PATCH_ROLLBACK,
        MBSF_LOCAL_SEND_MBSTF_PATCH_BUILD,
        MBSF_LOCAL_SEND_MBSTF_CAROUSE_OBJECT_MANIFEST_BUILD,
        MBSF_LOCAL_SET_DIST_SESSION_STATE,
        MBSF_LOCAL_PROGRESS_RELEASE,
        MBSF_LOCAL_SEND_IN_BAND_METADATA
    };

    const std::string &userDataIngSessionId() const { return m_UserDataIngSessionId; };
    const std::shared_ptr<reftools::mbsf::MBSUserDataIngSession> &getMBSUserIngSession() const {return m_MBSUserDataIngSession;};
    const SysTimeMS &generated() const {return m_generated;};
    const std::string &hash() const {return m_hash;};
    const int32_t serviceScheduleDescVersion() {return m_serviceScheduleDescriptionVersion++;};
    //const std::shared_ptr<ObjManifest> carouselObjectManifest() const {return m_carouselObjectManifest;};
    const std::unique_ptr<Open5GSSBIObject> &getSbiObject() const {return m_sbiObject;};
    const std::shared_ptr<UserServiceAnnBundle> getUserServiceAnnBundler() const { return m_userServiceAnnBundle;};
    const bool isUserServiceAnnBundleAvailable() const { return m_userServiceAnnBundleAvailable;};
    const bool isIncludedInCarouselObjectManifest() const { return m_includedInCarouselObjectManifest;};
    ogs_sbi_xact_t *nmbstfDiscoverOnly(const std::shared_ptr<ContextData> &data);
    ogs_sbi_xact_t *nmbstfDiscoverAndSend(const std::shared_ptr<UserDataIngDistSessId> &ids, ogs_sbi_build_f build, void *context, void *data);

    /** The requests that the MBSF makes at the MBSTF next to the creation, update and release of the Distribution Session. None of them is what a step of the
     *  Ingest Session waits for: what they ask is not tracked with the requests that are (see hasMbstfRequestInFlight()), and a failure of one is reported in
     *  the log and nowhere else. */
    enum class AsideRequest {
        SUBSCRIBE,   ///< Nmbstf_MBSDistributionSession_StatusSubscribe, a POST to the subscriptions of the Distribution Session
        UPDATE,      ///< Nmbstf_MBSDistributionSession_StatusSubscribe to update the subscription, a PATCH of it
        UNSUBSCRIBE, ///< Nmbstf_MBSDistributionSession_StatusUnsubscribe, a DELETE of the subscription
        RETRIEVE,    ///< Nmbstf_MBSDistributionSession_Retrieve, a GET of the Distribution Session
        IN_BAND_METADATA ///< a POST of a file to send in-band in the FLUTE session, the new version of the Session Description of a download session
    };
    /** Subscribe to the events of the Distribution Session at the MBSTF with a request of its own, once the MBSTF has created it. Done only when the MBSF is
     *  configured for it (mbsf.mbstfStatusSubscription "separate"), otherwise the subscription is in the creation of the Distribution Session.
     *  Basis: 3GPP TS 26.502 V19.6.0, clause 5.3 step 12; 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
    bool subscribeToMbstfStatus(const std::shared_ptr<ContextData> &context_data);
    /** Extend the subscriptions whose expiry time is near, before they become invalid, by the lifetime that the MBSTF granted to them: the timer of the Ingest
     *  Session calls it. The subscription that the MBSTF no longer holds is made again.
     *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.3. */
    void renewMbstfSubscriptions();
    /** Remove the subscription that subscribeToMbstfStatus() made, as the Distribution Session is released.
     *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.7.1. */
    void unsubscribeFromMbstfStatus(const std::shared_ptr<ContextData> &context_data);
    /** Read the Distribution Session at the MBSTF, to learn the state it holds after an update that the MBSTF did not answer or refused.
     *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.5.1. */
    bool retrieveFromMbstf(const std::shared_ptr<ContextData> &context_data);
    /** What an MBSTF transaction is, when it is one of the requests above. */
    static std::optional<AsideRequest> asideRequest(ogs_sbi_xact_t *xact);
    /** The MBSTF answered a request of the kind above: @p status, the Location header and the content of the answer. */
    static void handleMbstfAsideResponse(ogs_sbi_xact_t *xact, int status, const char *location, const std::string &content);
    /** The MBSTF answered a request of the transaction with a 308 that names another MBSTF instance (3gpp-Sbi-Target-Nf-Id): the requests that follow for the
     * Distribution Session are made to that instance, when the MBSF knows it.
     *  Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1. */
    static void mbstfMovedPermanently(ogs_sbi_xact_t *xact, const std::string &nf_instance_id);
    UserDataIngSession &setNFInstance(OpenAPI_service_name_e service_type, ogs_sbi_nf_instance_t *nf_instance);

    UserDataIngSession &alwaysActive() {m_activePeriods.reset(new AlwaysActive(m_UserDataIngSessionId)); return *this;};
    UserDataIngSession &activePeriods(const ActPeriodsType &act_periods) {m_activePeriods.reset(new ActivePeriods(act_periods, m_activePeriods, *this)); return *this;};
    UserDataIngSession &activePeriodsRepRule(const ActPeriodsRepRuleType &act_periods_rep_rule) {m_activePeriods.reset(new ActivePeriodsRepRule(act_periods_rep_rule, m_activePeriods, *this)); return *this;};
    UserDataIngSession &userServiceAnnBundleAvailable(bool available) { m_userServiceAnnBundleAvailable = available; return *this;};
    UserDataIngSession &includedInCarouselObjectManifest(bool in_manifest) { m_includedInCarouselObjectManifest = in_manifest; return *this;};
    UserDataIngSession &userServiceAnnouncement(const std::shared_ptr<reftools::mbsf::UserServiceDescription> &user_service_description);
    /* mbsUserServiceAnmtUrl: where the announcement of the VIA_MBS_5 service is retrieved, or none */
    UserDataIngSession &userServiceAnnouncementUrl(const std::optional<std::string> &url);
    /* the MBS-5 URL of this session's service announcement when it is a VIA_MBS_5 service whose Distribution Sessions are all
       ESTABLISHED or ACTIVE, none otherwise (TS 29.580 V18.8.0 table 6.2.6.2.2-1, mbsUserServiceAnmtUrl) */
    std::optional<std::string> viaMbs5AnnouncementUrl();

    UserDataIngSession &createTimer();
    UserDataIngSession &createCurrentStateTimer();
    bool startTimer();
    /** The end of the last active period of actPeriods has passed: release the Ingest Session and delete it, as when the Application Provider deletes it,
     * once its Distribution Sessions are created and nothing is outstanding for them, or try again shortly.
     * Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.2.2. */
    void expire();
    const reftools::mbsf::DistSessionState &getDistSessionState(const std::optional<std::shared_ptr<reftools::mbsf::DistSessionState> > &user_state) const;
    /** The state to apply to a Distribution Session: the one the schedule gives, except that a Distribution Session held back by a severe error is not
     *  ACTIVE. Every place that wants the state from the schedule asks here, so that the schedule alone never puts such a session back to ACTIVE.
     *  @p context_data may be null, for a Distribution Session with no context yet. */
    reftools::mbsf::DistSessionState wantedDistSessionState(const std::shared_ptr<ContextData> &context_data,
                                                            const std::optional<std::shared_ptr<reftools::mbsf::DistSessionState> > &user_state) const;
    /** The state that the replica of a Distribution Session has in the body of its creation in the MBSTF: INACTIVE for one that an Application Provider provisioned,
     *  which the MBSF moves to the state of the schedule once the MBSTF has answered (moveReplicasToSchedule()), and the state of the schedule for the Distribution
     *  Session of the announcement channel (see ReplicaState.hh). */
    reftools::mbsf::DistSessionState stateAtMbstfCreate(const std::shared_ptr<ContextData> &context_data);
    /** The entity of a Distribution Session that was held INACTIVE moves to the state of the schedule when the MBSTF has created its replica (the MB-SMF is given its activity
     *  status and the subscribers are told), and the MBSF moves the replica of a Distribution Session to the state of the schedule, with an update to the MBSTF, when it was
     *  created in another state. See EntityState.hh. */
    void moveReplicasToSchedule();
    /** The state that the entity of the Distribution Session is to hold when the schedule wants @p user_state: INACTIVE while the entity is held (see EntityState.hh). */
    reftools::mbsf::DistSessionState storedDistSessionState(const std::shared_ptr<ContextData> &context_data,
                                                            const std::optional<std::shared_ptr<reftools::mbsf::DistSessionState> > &user_state) const;
    /** The MBSTF reported an error severe enough that the Distribution Session cannot continue: DEACTIVATING, stop advertising it, tell the MB-SMF and the
     *  MBSTF (steps 4a and 4b), release it in the MBSTF and at the MB-SMF (steps 4c and 4d), after which it is INACTIVE, still provisioned and established
     *  again at the next active period (see SessionRelease.hh). */
    void deactivateOnSevereError(const std::shared_ptr<ContextData> &context_data);

    void processUserDataIngSessionUpdate(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request, fiveg_mag_reftools::CJson &json,
                                          const std::list<std::string> &nulled_dist_sess_keys = {});
    void processDistributionSessionInfo(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request);
    void handleUserDataIngSessionUpdate(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request);
    void updateMbstfRemovedDistSession();
    /** Whether the Distribution Session of @p context_data, marked for deletion or not as @p marked says, is deactivated before it is removed. */
    bool needsDeactivationBeforeRemoval(const std::shared_ptr<ContextData> &context_data, bool marked);
    const std::shared_ptr<ServiceScheduleDesc> &findServiceScheduleDesc(const std::string &id) const;
    void addToDistributionSessionInfos(const std::string &key, const std::shared_ptr<ContextData> &context);
    std::shared_ptr< UserDataIngSession::ContextData > getDistributionSessionInfoData(const std::string &key) const;
    void removeDistributionSessionInfo(const std::string &key);
    void deleteDistributionSessionInfo(const std::string &key);
    void clearDistributionSessionInfos();
    const reftools::mbsf::DistSessionState &getDistributionSessionInfoState(const std::string &key) const;

    void removeContextData(const std::shared_ptr<ContextData> &context_data);

    void sendMbstfRequests();
    /** Ask the MBSTF to delete this session's Distribution Sessions.
     *
     * \return how many delete requests were issued. Zero means there was nothing left registered
     *         to tear down, so a caller waiting for completion would wait for ever.
     */
    std::size_t sendMbstfDelRequests(const std::optional<std::string>& key = std::nullopt);

    /** Whether a Distribution Session of this Ingest Session is ACTIVE and has to be deactivated before it is released, because the Application Provider destroys
     * the Ingest Session or the Distribution Session earlier than the provisioned end date-time, see expiry::deactivatesBeforeRemoval(). */
    bool needsDeactivationBeforeRemoval();

    /** As sendMbstfDelRequests() for the whole Ingest Session, except that the Distribution Sessions that need it are deactivated first (steps 4a and 4b of the
     * life-cycle), and released at the MBSTF and at the MB-SMF (steps 4c and 4d) once the MBSTF has answered; call requestRemoval() or queue the response of the
     * DELETE before, as the teardown is what ends the release.
     *
     * \return how many Distribution Sessions will report that they are removed. Zero means there was nothing left registered to tear down. */
    std::size_t sendMbstfDelRequestsAfterDeactivation();

    /** Mark the whole Ingest Session as being removed on behalf of its parent MBS User Service. */
    void requestRemoval() { m_removalRequested = true; }

    void sendMbstfPatchRollbackRequests();

    void sendLocalEvent(OgsExtendedEventId event_id, void *data);
    /** Ask for the file to be given to the MBSTF for the Distribution Session @p dist_session_key, from the event loop: the new version of its Session Description, which the
     *  generation of the announcement makes on its own thread. Nothing is sent when the Distribution Session is not a download session that is ACTIVE by then.
     *  Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
    void postInBandMetadata(const std::string &dist_session_key, const std::string &content_type, const std::string &content_location, const std::string &content);
    /** The Associated Delivery Procedure Description of the Distribution Session, made from the parameters of its object repair: the first one, made when the replica is created,
     *  is what the clients were announced; a later one that differs is sent in-band of the download session while the replica is ACTIVE, as the parameters of the
     *  session changed.
     *  Basis: 3GPP TS 26.346 V19.3.0, clause 9.2. */
    void refreshAssociatedProcedureDescription(const std::shared_ptr<ContextData> &context_data);
    /** The MIKEY message that carries the current MTK is sent in-band of a download session that is protected, when its replica is ACTIVE and each time the MTK or the MSK changes.
     *  Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.3.2.1. */
    void refreshMikeyInBand(const std::shared_ptr<ContextData> &context_data);
    void sendLocalEventPatch(const std::optional<std::string>& key);
    void sendLocalEventCarouselObjectManifest(const std::optional<std::string>& key);
    bool sendNmbsfMbsUserDataIngestResponse(const std::shared_ptr<UserDataIngDistSessId> &ids);

    bool checkIfAllMBSTFDistSessionDeleted();
    bool checkIfAllMBSSessionCreated();
    bool checkIfAllMBSSessionDeletionsReceived();
    bool checkIfAllMBSTFResponsesReceived();
    /* Whether a Distribution Session this request added is still waiting for its MB-SMF or MBSTF
       outcome, in which case the request is answered from that outcome rather than now. */
    bool awaitsDownstreamOutcome(const std::shared_ptr<Open5GSSBIRequest> &request) const;
    /* Whether this request changed existing Distribution Sessions whose MB-SMF or MBSTF outcome is still
       to come, in which case it is answered from those outcomes rather than now. */
    bool awaitsUpdateOutcome(const std::shared_ptr<Open5GSSBIRequest> &request);
    /* One outcome of a change to an existing Distribution Session: from the MB-SMF or from the MBSTF, a
       refusal when cause is given. */
    void noteUpdateOutcome(const std::string &key, bool from_mbsmf, const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                           const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json);
    static void mbstfRequestTimedOut(ogs_sbi_xact_t *xact);
    bool resetReceivedMBSTFResponseFlags();
    bool checkIfAllMBSTFPatchResponsesReceived();

    bool checkIfAllMBSDistributionSessionsEstablished();
    bool checkIfAllMBSDistributionSessionsTerminated();
    void resetMBSDistributionSessionsTerminatedFlag();
    void resetMBSDistributionSessionsEstablishedFlag();

    bool isMBSSessionCreated(const std::string &key);
    bool hasMbstfResponded(const std::string &key);
    const reftools::mbsf::DistSessionState &lastReportedState(const std::string &key) const;
    std::optional<std::string> objectIngestBaseUrl(const std::string &key);
    std::optional<std::string> objectAcquisitionIdPush(const std::string &key);
    std::optional<std::string> getObjectAcquisitionIdPush(const std::shared_ptr<reftools::mbsf::DistSession> &session);
    bool inDesiredState(const std::string &key);

    std::list<std::shared_ptr<DistributionSessionDesc>> distributionSessionDescs();
    std::optional<std::list<std::shared_ptr<ServiceScheduleDesc>>> serviceScheduleDescs();
    std::shared_ptr<UserServiceDesc> userServiceDesc();

    std::optional<SubscribedEvents::DateTime> timeOfLatestDistributionSessionEvent(SubscribedEvents::EventTypeBitMask event_type) const;
    void forEachDistributionSessionInfo(
                        const std::function<bool(const std::string&, const std::shared_ptr<ContextData>&)> &fn);
    void forEachDistributionSessionInfo(
                        const std::function<bool(const std::string&, const std::shared_ptr<const ContextData>&)> &fn) const;

    void forEachServiceScheduleDesc(
                        const std::function<bool(const std::string&, const std::shared_ptr<ServiceScheduleDesc>&)> &fn);
    void forEachServiceScheduleDesc(
                        const std::function<bool(const std::string&, const std::shared_ptr<const ServiceScheduleDesc>&)> &fn) const;

    void serviceScheduleDescsUpdate(const std::shared_ptr<reftools::mbsf::MBSUserDataIngSession> &mbs_user_data_ing_session);

    static const char *localEventGetName( ogs_event_t *event);

    /** Find AP defined UserDataIngSession by Id
     *
     * @param id The UserDataIngSession id to find
     * @throw std::out_of_range if id does not exist
     */
    /* The string form of an Associated Session Id (TS 29.571 AssociatedSessionId, anyOf an Ssm and a string) of each
       Distribution Session, by its key in mbsDisSessInfos. The generated model carries the Ssm form only, so a request's
       string is taken out of the body before the model is built, kept here, sent to the MB-SMF when its MBS Session is
       created and put back into the body of every response. */
    void associatedSessionIdStrings(std::map<std::string, std::string> strings);
    std::optional<std::string> associatedSessionIdString(const std::string &key) const;
    // The Associated Session Id is given when the MBS Session is created and is not updated with it: reports a string of an
    // update that differs from the stored one
    void reportIgnoredAssociatedSessionIdStrings(const std::map<std::string, std::string> &strings) const;

    static const std::shared_ptr<UserDataIngSession> &find(const std::string &id);

    /** Find UserDataIngSession by Id
     *
     * This includes the internal User Service Announcement Channel UserDataIngSession alongside the AP defined UserDataIngSessions.
     *
     * @param id The UserDataIngSession id to find
     * @throw std::out_of_range if id does not exist
     */
    static const std::shared_ptr<UserDataIngSession> &locate(const std::string &id);

    static std::shared_ptr<ContextData> setDistSessionId(const std::shared_ptr<ContextData> &context_data,
                                                         const std::string &dist_session_id);
    static void setMBSSessionFlag(const UserDataIngDistSessId &ids);
    static void setMBSSessionDeleted(const UserDataIngDistSessId &ids);
    /** The MB-SMF reported the delivery status of the Broadcast MBS Session of this Distribution Session: raises the events it gives rise to. */
    static void setMBSSessionDeliveryStatus(const UserDataIngDistSessId &ids, bool started);
    static void setMBSTFDistSessionDeletedFlag(const std::string &dist_session_id);
    static bool processEvent(Open5GSEvent &event);
    static bool handleMbstfDiscover(ogs_sbi_nf_instance_t *nf_instance, ogs_sbi_xact_t *xact, bool &xact_consumed);
    static bool createMbsSession(const std::shared_ptr<ContextData> &context_data);

    static bool processDistSession(const std::shared_ptr<reftools::mbsf::DistSession> &dist_session);
    static std::shared_ptr<reftools::mbsf::ObjDistributionOperatingMode> getOperatingMode(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info);
    static std::shared_ptr<reftools::mbsf::ObjAcquisitionMethod> getAcquisitionMethod(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info);
    static std::optional<std::string> getObjectIngestUrl(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info);
    static std::optional<std::string> getObjectDistributionUrl(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info);
    static std::list<std::optional<std::string>, fiveg_mag_reftools::OgsAllocator<std::optional<std::string>>> getObjectAcquisitionIds(const std::shared_ptr<reftools::mbsf::MBSDistributionSessionInfo> &info);
    static bool tmgi(mb_smf_sc_tmgi_t *tmgi, const UserDataIngDistSessId &ids);
    /** The TMGI of the MBS Session of the Distribution Session is the one that the MBSF allocated before it, with Nmbsmf_TMGI_Allocate (mbsf.tmgiAllocation first). */
    static bool tmgiAllocatedBeforeSession(const UserDataIngDistSessId &ids);
    static std::optional<std::string> getObjectIngestBaseUrl(const std::shared_ptr<reftools::mbsf::DistSession> &session);

    static void removeDistributionSessionInfos(const UserDataIngDistSessId &ids);

    static std::shared_ptr<ContextData> getContextData(const std::shared_ptr<UserDataIngDistSessId> &ids);

    bool checkIfAllMBSSessionResponsesReceived();
    /** Decide the answer once every MB-SMF response for a request is in and at least one failed.
     *  Returns true when the whole MBS User Data Ingest Session is to be rolled back by deleting it,
     *  which the caller does, since it holds a reference that keeps this object alive meanwhile. */
    bool handleFailedMBSSession();

    /** Whether the MBSErrorHandling feature was negotiated for this MBS User Data Ingest Session.
     *
     * TS 29.580 V18.8.0 table 6.2.8-1 gives it feature number 3, so bit 3 of the negotiated bitmask.
     * Only the last hex character can matter: the API defines no feature above 4.
     */
    bool mbsErrorHandlingNegotiated() const;

    /** Whether the MBSEventsExt feature was negotiated for this MBS User Data Ingest Session.
     *
     * TS 29.580 V18.8.0 table 6.2.8-1 gives it feature number 2, so bit 2 of the negotiated bitmask.
     * The events table 6.2.6.3.4-1 marks with that applicability may only be reported where it was.
     */
    bool mbsEventsExtNegotiated() const;
    bool mbsPatchEnhNegotiated() const;

    /** Record a Distribution Session the MB-SMF rejected, for reporting alongside the ones that
     *  succeeded. Keyed by the map key the consumer used in "mbsDisSessInfos". */
    void recordDistSessionFailure(const std::string &dist_session_info_key,
                                  const std::shared_ptr<ContextData> &context_data);

    /** Record a Distribution Session this MBSF refused itself, before anything was sent to the MB-SMF,
     *  with the DistSessionFailure cause it is refused for. Keyed as the overload above. */
    void recordDistSessionFailure(const std::string &dist_session_info_key, const std::string &cause);

    /** Attach the recorded failures to the representation about to be returned, if any. */
    void attachFailedDistSessions();

    /** Answer a request whose requested Distribution Sessions all failed with differing causes, as MBS
     *  problem details carrying each session's cause instead of a single one. */
    void sendDistSessionFailures(const std::shared_ptr<ContextData> &context_data);
    static void sendDownstreamRefusal(ogs_pool_id_t stream_id, bool negotiated, const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                                      const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json, const std::string &error);
    void restoreFromSnapshot(const std::string &key, const std::shared_ptr<ContextData> &context_data, bool resync_mbsmf);
    void finishPendingUpdate();

    /** Attach the MBS Service Areas the MB-SMF reduced, for an update response.
     *
     * A no-op where no session had its area reduced, which is every session the MB-SMF accepted whole.
     */
    void attachReducedServiceAreas();
    void setMbstfsInDesiredState();
    void checkDesiredState();
    void pendingDeleteResponse(ogs_pool_id_t stream_id);

    /** Answer, with an error, every consumer DELETE parked on a failed transaction.
     *
     * The stream a DELETE is waiting on is not the transaction's assoc_stream_id. That field
     * carries the stream the Distribution Session was created on, which has been closed since,
     * so a generic failure path looking there finds nothing and answers nobody. The streams
     * actually waiting are the ones pendingDeleteResponse() parked.
     *
     * @return true if any consumer was answered.
     */
    static bool failPendingDeleteRequests(ogs_sbi_xact_t *xact, const fiveg_mag_reftools::ProblemCause &cause,
                                          const char *reason);
    void pushNotificationsEvent() const;

    bool checkIfAllMBSDistributionSessionsEstablishedOrActive();
    /** Whether at least one Distribution Session is ESTABLISHED or ACTIVE and not withheld, so that the announcement is made or made again. */
    bool checkIfAnyMBSDistributionSessionAdvertised();
    const std::shared_ptr<UserService> &mbsUserService();

    bool distributionSessionInfoHasMbstfandMbsSession(const std::string &key);
    bool userDataIngSessionForServiceAnnChannel(const std::shared_ptr<UserDataIngDistSessId> &ids);
    bool isUserServiceAnnouncementChannel(const std::string &distribution_session_info_key);
    void userServiceAnnChannelDistributionSessionInfo();
    std::list<std::string> getUserServiceAnnBundleFilesList() const;
    void setDistSessionState(const std::shared_ptr<reftools::mbsf::DistSessionState> &state);
    /** Ask for setDistSessionState() to be run on the event loop thread. setDistSessionState() sends the MB-SMF and
     *  MBSTF updates through the Open5GS SBI clients, which only that thread may use, so a worker thread requests
     *  the change with this instead of making it. Only the latest request waits: while one is pending another is
     *  not queued, and a caller that still needs a different state asks again. */
    void requestDistSessionState(const std::shared_ptr<reftools::mbsf::DistSessionState> &state);
    void configureUserServiceAnnouncementBundler();
    void userServiceAnnBundled();
    const reftools::mbsf::DistSessionState &stateOfDistSession(const std::string &key);
    void setCarouselObject(const std::shared_ptr<CarouselObject> &carousel_object);
    std::shared_ptr<CarouselObject> getCarouselObject() const;
    void resetCarouselObject();
    /** The MBS-1 URL of the announcement bundle, when there is one to announce (TS 26.517 V19.2.0 clause 8A.2). */
    void forEachMbs1AnnouncementUrl(std::function<void(const std::string &)> fn) const;
    /** The URLs of the announcement bundle that the USER_SER_AD notification gives: the MBS-1 URL (option 4a) and the MBS-5 URL of a VIA_MBS_5 service (option 4b),
     * each when there is one to announce, in that order.
     *  Basis: 3GPP TS 26.502 V19.6.0, clause 5.2. */
    void forEachAnnouncementUrl(std::function<void(const std::string &)> fn) const;
    /** Have every status subscription on this session report the User Service Announcement again.
     *
     * Called where the announcement is (re)configured. The state itself lives on each subscription,
     * because each consumer that subscribed to USER_SER_AD is owed the announcement.
     */
    void resetUserSerAdReported() const;

    ActivePeriodsBase::TimeRange activeTimeRange() const { return m_activePeriods?m_activePeriods->activeTimeRange():ActivePeriodsBase::TimeRange{std::nullopt, std::nullopt}; };

    void requiresUserServiceAnnouncement();

    static void changeDistSessionState(void *data);
    static void renewMbstfSubscriptionsTimer(void *data);
    static void securityKeysTimer(void *data);
    static void currentDistSessionState(const UserDataIngDistSessId &ids);

    static void setMBSSessionFailureFlag(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause = std::nullopt, const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json = std::nullopt);
    /** The PCF refused the MBS Application Session Context of the MBS Session of the Distribution Session, or did not answer: as setMBSSessionFailureFlag(), with
     * the policy control failure of the Distribution Session as the event that is registered. */
    static void setMBSSessionPolicyFailure(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause = std::nullopt, const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json = std::nullopt);
    /* The MB-SMF's answer to an update of an existing MBS Session: no cause for success, otherwise the
       cause and detail its refusal is reported with. */
    static void setMBSSessionUpdateResult(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause, const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json);
    static void populateAndSendError(UserDataIngDistSessId *ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause = std::nullopt,
                    const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json = std::nullopt);
    static void deleteMBSTFSession(ogs_sbi_xact_t *xact);

    /** Record that establishing the MBS Distribution Session at the MBSTF failed, for the
     *  Distribution Session the given Nmb2 transaction belongs to.
     *
     *  TS 26.502 V18.6.0 table 4.6.2-1 leaves this event's stimulating reference point column empty,
     *  so it is the MBSF's own; the reason is carried in the notification's statusAddInfo.
     */
    static void registerDistSessionEstFailure(ogs_sbi_xact_t *xact, const std::string &reason);
    static void registerDistSessionEstFailure(const std::shared_ptr<UserDataIngDistSessId> &ids, const std::string &reason);
    /** As handleMbstfCreateFailure(xact, reason) for a transaction that is already gone: it is used only as
     *  the key of the registry. */
    static bool handleMbstfCreateFailure(const std::shared_ptr<UserDataIngDistSessId> &ids, ogs_sbi_xact_t *xact,
                                         const std::string &reason);

    /** The MBSTF did not create a Distribution Session. Where MBSErrorHandling was negotiated, the failure
     *  is held until the MBSTF has answered for every session of the request, and a mixed outcome is then
     *  answered with the failedDistSessions of the Ingest Session; otherwise, or when every session failed,
     *  the Ingest Session's MBSTF sessions are deleted.
     *  @return true if the caller must now answer the request with one error, false if the request is
     *          still waiting for other sessions or has already been answered. */
    static bool handleMbstfCreateFailure(ogs_sbi_xact_t *xact, const std::string &reason);

    /** The request a transaction holds cannot be sent: discovering the MBSTF failed, or the MBSTF offers no
     *  client for it. The Nmb2 create of a Distribution Session is handled as a refusal by the MBSTF is, see
     *  handleMbstfCreateFailure(), so a request for several sessions is answered once, with the failed ones
     *  reported where MBSErrorHandling was negotiated; any other request is answered with an error. The
     *  transaction is left for the caller to remove. */
    static void failParkedMbstfRequest(ogs_sbi_xact_t *xact, const std::string &reason);

    /** Every MBSTF creation answer is in: answer the request, reporting the sessions the MBSTF failed. */
    void finishMbstfCreate(const std::shared_ptr<UserDataIngDistSessId> &ids);
    static bool handlePatchUpdateResponse(ogs_sbi_xact_t *xact, const std::shared_ptr<reftools::mbsf::DistSession> &dist_session);
    static void rollbackMBSTFDistSessionState(ogs_sbi_xact_t *xact, int status = 0);

    static void sendNotificationsEvent(const std::shared_ptr<UserDataIngDistSessId> &user_data_ing_dist_sess_ids);
    static void sendMbsmfActivityStatus(const std::shared_ptr<UserDataIngDistSessId> &user_data_ing_dist_sess_ids);

    /** True while a transaction for the given Distribution Session is waiting for an answer or for the
     *  discovery that precedes it. */
    static bool hasMbstfRequestInFlight(const std::string &ing_session_id, const std::string &dist_session_key);
    static void addToRegistry(ogs_sbi_xact_t* xact, const std::shared_ptr<UserDataIngDistSessId> &ids);
    static void removeFromRegistry(ogs_sbi_xact_t* xact);
    static std::shared_ptr<UserDataIngDistSessId> getFromRegistry(ogs_sbi_xact_t* xact);

    static void addToRegistry(const std::string &dist_session_id, const std::shared_ptr<UserDataIngDistSessId> &ids);
    static void removeFromRegistry(const std::string &dist_session_id);
    static std::shared_ptr<UserDataIngDistSessId> getFromRegistry(const std::string &dist_session_id);

    static void removeXact(ogs_sbi_xact_t* xact);
    // For a transaction whose response may already have been sent on the stream it is attached to:
    // closing that stream removes the transaction, so it is looked up again by id before removal.
    static void removeXact(ogs_sbi_xact_t* xact, ogs_pool_id_t xact_id);
    static int numberOfDistributionSessions();

    static void clearRegistries() { std::lock_guard<std::recursive_mutex> lock(s_registry_mutex); s_xactRegistry.clear(); s_asideXacts.clear(); s_distSessionIdRegistry.clear(); };

private:
    static void recordMbsSessionFailure(const UserDataIngDistSessId &ids, const std::optional<fiveg_mag_reftools::ProblemCause> &cause,
                                        const std::optional<fiveg_mag_reftools::CJson> &problem_detail_json,
                                        SubscribedEvents::EventTypeBitMask failure_event, const std::string &failure_info);
    void updateContexts(ogs_pool_id_t stream_id, const std::shared_ptr<Open5GSSBIRequest> &request);
    void _changeDistSessionState();
    void stopAdvertisingAfterSevereError();
    /** The peers of the release cycle of a Distribution Session: the MBSTF and the MB-SMF as this MBSF reaches them. */
    std::unique_ptr<sessionrelease::Peers> releasePeers(const std::shared_ptr<ContextData> &context_data);
    /** A request to the MBSTF for the Distribution Session has ended: go on with the release if it was waiting for that. Queued as an event so that the
     *  request is gone from the registry when it is looked at. */
    void queueReleaseProgress(const std::shared_ptr<ContextData> &context_data);
    void releaseMbstfEnded(const std::shared_ptr<ContextData> &context_data);
    void mbsSessionReleased(const std::shared_ptr<ContextData> &context_data);
    /** Whether this Ingest Session is being removed, by its Application Provider or with its MBS User Service: then the whole teardown has the Distribution
     *  Sessions, and a release in progress gives way to it. */
    bool teardownRequested();
    /** The MB-SMF answered the creation of the MBS Session of a Distribution Session that is being established again. */
    void reestablishMbsSessionResult(const std::shared_ptr<ContextData> &context_data, bool created);
    void reestablishMbstfResult(const std::shared_ptr<ContextData> &context_data, bool created);
    UserDataIngSession &setUserServiceAnnBundler();
    bool sendAside(const std::shared_ptr<ContextData> &context_data, AsideRequest kind, ogs_sbi_build_f build, const std::string &subscription_id,
                   const std::string &expiry_time = std::string(), const std::string &content_type = std::string(), const std::string &content_location = std::string(),
                   const std::string &content = std::string());
    /** Give the MBSTF the file of @p request to send in-band in the FLUTE session of the Distribution Session, where that is one of download that is ACTIVE.
     *  Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
    bool sendInBandMetadata(const std::shared_ptr<ContextData> &context_data, const InBandRequest &request);
    /** Takes the expiry time that the MBSTF gave to the subscription of @p context_data (nothing when it gave none), and arms the renewal. */
    void noteMbstfSubscriptionExpiry(const std::shared_ptr<ContextData> &context_data, const std::optional<std::string> &expiry_time);
    /** Starts the timer of the renewals at the earliest of the times at which a subscription is renewed, and stops it when there is none. */
    void armMbstfSubscriptionRenewal();
    /** Give the MB-SMF the multicast session security context of the keys that the MBSSF module has in use now, in an Update of each multicast MBS Session that has not
     *  been given them, and arm the timer for the next change of the keys.
     *  Basis: 3GPP TS 23.247 V19.3.0, clause 6.13. */
    void refreshSecurityKeys();
    /** Starts the timer that looks for new keys a little after the keys of the Ingest Session are due to change, and stops it for keys that do not expire. */
    void armSecurityKeysRefresh();
    void populateCarouselObject(const std::shared_ptr<Open5GSSBINFInstance> &nf_instance);
    void populateObjectCarousel(const std::string &object_locator);

    static std::recursive_mutex s_registry_mutex;
    static std::map<ogs_sbi_xact_t*, std::shared_ptr<UserDataIngDistSessId>> s_xactRegistry;
    // The transactions of s_xactRegistry that are an AsideRequest, and which one. Guarded by s_registry_mutex.
    static std::map<ogs_sbi_xact_t*, AsideRequest> s_asideXacts;
    static std::map<std::string, std::shared_ptr<UserDataIngDistSessId>> s_distSessionIdRegistry;

    std::shared_ptr<reftools::mbsf::MBSUserDataIngSession> m_MBSUserDataIngSession;
    std::map<std::string, std::string> m_assocIdStrings; // guarded by m_distSessInfosMutex
    std::unique_ptr<std::recursive_mutex> m_distSessInfosMutex;
    std::unique_ptr<std::recursive_mutex> m_deleteRequestsMutex;
    std::shared_ptr<std::recursive_mutex> m_serviceScheduleDescMutex;
    std::unique_ptr<Open5GSSBIObject> m_sbiObject;
    SysTimeMS m_generated;
    SysTimeMS m_lastUsed;
    std::string m_hash;
    std::string m_UserDataIngSessionId;
    std::shared_ptr<ActivePeriodsBase> m_activePeriods;
    std::unique_ptr<Open5GSTimer> m_activePeriodsTimer;
    // The timer of the renewals of the subscriptions at the MBSTF. Guarded by the event loop, as the timer is.
    std::unique_ptr<Open5GSTimer> m_subscriptionRenewalTimer;
    // The timer of the refresh of the multicast session security context at the MB-SMF. Guarded by the event loop, as the timer is.
    std::unique_ptr<Open5GSTimer> m_securityKeysTimer;
    bool m_startTimer;
    // The timer is waiting to release the Ingest Session at the end of its schedule, not to move its Distribution Sessions to another state. Guarded by the event loop, as the timer is.
    bool m_expiryArmed = false;
    int32_t m_serviceScheduleDescriptionVersion; // next ver no.
    std::shared_ptr<UserServiceAnnBundle> m_userServiceAnnBundle;
    std::shared_ptr<std::recursive_mutex> m_carouselObjectMutex;
    std::shared_ptr<CarouselObject> m_carouselObject;
    // The MBS-1 URL of the bundle of a PASSED_BACK service, which needs no carousel object. Guarded by m_carouselObjectMutex.
    std::optional<std::string> m_passedBackMbs1Url;
    // The MBS-5 URL of the announcement of a VIA_MBS_5 service once its bundle is available, which the USER_SER_AD notification gives. Guarded by m_carouselObjectMutex.
    std::optional<std::string> m_viaMbs5Url;
    bool m_userServiceAnnBundleAvailable;
    bool m_includedInCarouselObjectManifest;
    //std::shared_ptr<ObjManifest> m_carouselObjectManifest;

    //key: Dist Session Infos present in this User Data Ingest Session
    std::map<std::string, std::shared_ptr< ContextData >> m_distributionSessionInfos;

    /* Distribution Sessions the MB-SMF rejected while others succeeded, held until the response that
       reports them is built. Keyed by the map key the consumer used in "mbsDisSessInfos", which is
       what TS 29.580 requires the failure map to be keyed by. Empty whenever the outcome was not
       mixed, since the all-failed case is still answered as an error. */
    std::map<std::string, std::shared_ptr< reftools::mbsf::MbsDistSessFailure > > m_failedDistSessions;

    /* A PUT or PATCH that changed existing Distribution Sessions and is answered once the MB-SMF and the
       MBSTF have answered for them. One at a time: an update arriving while one waits is answered at once,
       as before. */
    struct UpdateFailure {
        std::optional<fiveg_mag_reftools::ProblemCause> cause;
        std::optional<fiveg_mag_reftools::CJson> problemDetailJson;
    };
    struct PendingUpdate {
        std::shared_ptr<Open5GSSBIRequest> request;
        ogs_pool_id_t streamId;
        bool armed = false;
        std::set<std::string> keys;
        std::set<std::string> awaitingMbsmf;
        std::set<std::string> awaitingMbstf;
        std::map<std::string, UpdateFailure> failures;
    };
    std::optional<PendingUpdate> m_pendingUpdate;
    // Whether this session's create has been answered. Until it has, a failed MB-SMF outcome belongs
    // to the create, which is undone by deleting the session; afterwards it belongs to an update.
    bool m_createAnswered = false;

    // Whether the whole Ingest Session is being removed by its parent MBS User Service, as opposed to a consumer's
    // DELETE of it (which queues its stream in m_deleteRequests) or one of its Distribution Sessions being torn
    // down and rebuilt by an update. The removal of the last session is what releases the parent's pending
    // response, so it has to be recognised when no stream is waiting.
    bool m_removalRequested = false;

    // A requestDistSessionState() event is queued and has not been run yet.
    std::atomic_bool m_stateRequestPending{false};

    std::list<ogs_pool_id_t> m_deleteRequests;

    std::map<std::string, std::shared_ptr<ServiceScheduleDesc> > m_serviceScheduleDescs;

};

MBSF_NAMESPACE_STOP


/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_USER_DATA_ING_SESSION_HH_ */
