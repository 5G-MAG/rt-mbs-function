#ifndef _MBSF_CONTEXT_HH_
#define _MBSF_CONTEXT_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: MBSF Context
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

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "ogs-sbi.h"
#include "ogs-app.h"

#include <HTTPServer.hh>
#include <SockAddr.hh>

#include "RefCountedSet.hh"
#include "common.hh"
#include "UserDataIngSession.hh"
#include "TimeSyncParameters.hh"
#include "IntendedServiceAreaRules.hh"
#include "RedirectRules.hh"
#include "MbsSessionNetworkRules.hh"
#include "UpdateResponseRules.hh"
#include "TmgiAllocationRules.hh"
#include "RequestedStateRules.hh"
#include "openapi/model/MbsSessionId.h"

namespace reftools::mbsf {
    class MbsServiceArea;
    class ExternalMbsServiceArea;
}

namespace reftools::common::httpxpp {
    class HTTPServer;
    class HTTPRequestHandler;
}

MBSF_NAMESPACE_START

class Open5GSSBIServer;
class Open5GSSBIClient;
class Open5GSSockAddr;
class Open5GSYamlIter;
class UserService;
class UserServiceAnnChannel;
class UserDataIngStatSubsc;
class UniqueMbsSessionId;
struct ContextTestAccess;

class Context {
    friend struct ContextTestAccess; /* lets tests/test_user_serv_ann_locator.cc put started servers in, in place of a whole configuration */
public:
    Context();
    Context(Context &&other) = delete;
    Context(const Context &other) = delete;
    Context &operator=(Context &&other) = delete;
    Context &operator=(const Context &other) = delete;
    virtual ~Context();

    bool parseConfig();

    std::vector <std::shared_ptr<Open5GSSockAddr> > MBSFUserServicesAddresses();
    std::vector <std::shared_ptr<Open5GSSockAddr> > MBSFUserDataIngestSessionAddresses();
    std::vector <std::shared_ptr<Open5GSSBIServer> > MBSFNotificationServers();

    void addUserService(const std::shared_ptr<UserService> &userService);
    void deleteUserService(const std::string &userServiceId);
    const std::shared_ptr<UserService> &findUserService(const std::string &id) const;

    void addUserDataIngSession(const std::shared_ptr<UserDataIngSession> &userIngSession);
    void deleteUserDataIngSession(const std::string &userIngSessionId);
    const std::shared_ptr<UserDataIngSession> &findUserDataIngSession(const std::string &id) const;

    /** Every MBS User Data Ingest Session this MBSF holds.
     *
     * The sessions are owned by their MBS User Services, so enumerating them means walking the
     * index and resolving each owner. Done here so the index mutex is taken in one place.
     */
    std::vector<std::shared_ptr<UserDataIngSession> > allUserDataIngSessions() const;

    void addMbsSessionId(const UniqueMbsSessionId &mbs_session_id);
    void addMbsSessionId(bool request_tmgi, const std::shared_ptr<reftools::mbsf::MbsSessionId> &mbs_session_id,
                         const std::shared_ptr<reftools::mbsf::MbsServiceArea> &mbs_service_area,
                         const std::shared_ptr<reftools::mbsf::ExternalMbsServiceArea> &ext_mbs_service_area);
    void deleteMbsSessionId(const UniqueMbsSessionId &mbs_session_id);
    void deleteMbsSessionId(bool request_tmgi, const std::shared_ptr<reftools::mbsf::MbsSessionId> &mbs_session_id,
                            const std::shared_ptr<reftools::mbsf::MbsServiceArea> &mbs_service_area,
                            const std::shared_ptr<reftools::mbsf::ExternalMbsServiceArea> &ext_mbs_service_area);
    bool haveMbsSessionId(const UniqueMbsSessionId &mbs_session_id) const;
    /** A copy of the MBS Session Identifiers that the Distribution Sessions of all Ingest Sessions hold, with the target service areas they hold them for. */
    RefCountedSet<UniqueMbsSessionId> mbsSessionIds() const;
    bool haveMbsSessionId(bool request_tmgi, const std::shared_ptr<reftools::mbsf::MbsSessionId> &mbs_session_id,
                          const std::shared_ptr<reftools::mbsf::MbsServiceArea> &mbs_service_area,
                          const std::shared_ptr<reftools::mbsf::ExternalMbsServiceArea> &ext_mbs_service_area) const;

    void addUserDataIngStatSubsc(const std::shared_ptr<UserDataIngStatSubsc> &userIngStatSubsc);
    void deleteUserDataIngStatSubsc(const std::string &userIngStatSubscId);

    int load();

    std::string assignNotificationServer(const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &id);
    void freeNotificationServer(const std::string &notif_url);
    const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &findDistSessIdFromUrl(const std::string &notif_url) const;
    std::shared_ptr<Open5GSSBIServer> newSbiServer(const ogs_sockaddr_t *address);

    /** The one notification listener that takes an ephemeral port, shared by every Distribution Session. */
    std::shared_ptr<Open5GSSBIServer> ephemeralNotificationServer(const ogs_sockaddr_t *address);

    bool userServiceAnnouncementConfigured();
    bool broadcastDistributionConfigured() const {
        return !broadcastDistribution.sourceAddress.empty() && !broadcastDistribution.destinationAddress.empty();
    }
    int32_t incAnnChannelCounter();
    int32_t decAnnChannelCounter();
    int32_t updateAnnChannelCounter(bool new_user_service_ann_channel, bool old_user_service_ann_channel);
    int32_t annChannelCount();
    void setUserServiceAnnouncementChannel();

    std::map<std::string, std::shared_ptr<UserDataIngStatSubsc> > &userDataIngStatSubscs() { return m_userDataIngStatSubscs;};

    const std::string &userServiceAnnSsmSourceAddress() const { return userServiceAnnouncement.ssmSourceAddress;};
    const std::string &userServiceAnnSsmDestinationAddress() const { return userServiceAnnouncement.ssmDestinationAddress;};
    const std::string &userServiceAnnMbr() const { return userServiceAnnouncement.mbr;};
    unsigned int userServiceAnnSsmPort() const { return userServiceAnnouncement.ssmPort;};
    const std::string &userServiceAnnDocRoot() const { return userServiceAnnouncement.docRoot;};
    const std::string &broadcastDistributionSourceAddress() const { return broadcastDistribution.sourceAddress;};
    const std::string &broadcastDistributionDestinationAddress() const { return broadcastDistribution.destinationAddress;};
    std::optional<int32_t > repetitionInterval() const { return userServiceAnnouncement.announcementRepetitionTime;};
    std::optional<int32_t > keepUpdated() const { return userServiceAnnouncement.keepUpdatedInterval;};
    const std::shared_ptr<UserServiceAnnChannel> &userServiceAnnouncementChannel() const;
    /* The server of the co-located MBS AF that a receiver at remote_addr can reach (the first one whose address is on the network
       interface that the route to remote_addr leaves by). Throws std::out_of_range when there is none. */
    const std::shared_ptr<reftools::common::httpxpp::HTTPServer> &findUserServAnnServerForRemote(const reftools::common::httpxpp::SockAddr &remote_addr) const;
    /* The MBS-11 object locator of an Ingest Session's announcement bundle for a receiver at remote_addr. The scheme, the address and
       the port are all those of the one server that findUserServAnnServerForRemote() gives: a server that serves HTTP is never named
       by an https URL, nor one that serves HTTPS by an http URL. Throws std::out_of_range when no server can be reached. */
    std::string userServAnnObjectLocatorForRemote(const reftools::common::httpxpp::SockAddr &remote_addr, const std::string &ingest_session_id) const;
    /* The address and port of the first co-located MBS AF server (the one that serves the MBS-5 User Service Description
       retrieval API), as they are written in a URL, or an empty string when there is none. */
    std::string userServAnnServerAuthority() const;
    /* Whether that first server serves HTTPS, so that the MBS-1 and MBS-5 URLs the MBSF announces for it are https URLs (TS 26.517 V19.3.0
       clause 8.2.1.1). */
    bool userServAnnServerTls() const;
    /* The locator that the announcement gives the Session Description of the Distribution Session with the key dist_session_key of an Ingest Session: the absolute URL under
       which the first co-located server serves the document (see bundleurl::sessionDescriptionLocator()), which is also the Content-Location of its body part in the bundle. */
    std::string sessionDescriptionLocator(const std::string &ingest_session_id, const std::string &dist_session_key) const;

    enum ServerType {
        OPEN5GS_SBI_SERVER,
        MBS_USER_SERVICES,
        MBS_USER_DATA_INGEST_SESSION,
        MBS_NOTIFICATION_LISTENER,
        SERVER_MAX_NUM
    };

    bool serverIsType(const Open5GSSBIServer &server, ServerType typ) const;

    std::map<std::string, std::shared_ptr<UserService> > UserServices;

    std::vector<std::shared_ptr<Open5GSSBIServer> > servers[SERVER_MAX_NUM];

    /* The max-age of the Cache-Control header of the answers. A resource's own value applies when the
       configuration gives one; otherwise defaultMaxAge does, see parseCacheControl(). */
    struct {
        unsigned int defaultMaxAge;
        unsigned int MBSUserServiceMaxAge;
        unsigned int MBSUserDataIngestSessionMaxAge;
        unsigned int UserServiceDescriptionMaxAge; // MBS5, TS 26.517 clause 9.2
    } cacheControl;

    struct {
        int activeDistributionSessionsSoftLimit;
        int activeUserServicesSoftLimit;
    } capacity;

    struct {
        int32_t backOffParametersOffsetTime;
        int32_t backOffParametersRandomTimePeriod;
        std::optional<std::string > objectRepairBaseLocator;
        bool hostedByMbstf = false; /**< mbsf.objectRepairParameters.hostedBy: mbstf, the MBS AS is the one co-located with the MBSTF */
        /** mbsf.objectRepairParameters.mbsAsIngestBaseUrl: the endpoint of the MBS AS to which the MBSTF pushes the objects it ingested, which the MBSF writes into the
         * objRepairIngestBaseUrl of the Nmb2 requests of the Distribution Sessions that object repair is provisioned for. Not given: none is written. */
        std::optional<std::string > mbsAsIngestBaseUrl;
        /* The parameters of the in-session repair (inSessionOffsetTime, inSessionRandomTimePeriod, inSessionRepairLimitPercentage of
           mbsf.objectRepairParameters), which are announced when at least one of them is given. */
        std::optional<int32_t> inSessionOffsetTime;
        std::optional<int32_t> inSessionRandomTimePeriod;
        std::optional<double> inSessionRepairLimitPercentage;
    } objectRepairParameters;

    struct {
        std::string mbr;
        std::optional<int32_t > announcementRepetitionTime;
        std::optional<int32_t > keepUpdatedInterval;
        std::string ssmSourceAddress;
        std::string ssmDestinationAddress;
        unsigned int ssmPort;
        std::string docRoot;
    } userServiceAnnouncement;

    // TS 26.502 V18.6.0 cl.4.5.6 (MBS Distribution Session parameters), Annex B.3.1: "The MBSF
    // nominates the MBS-4-MC multicast group destination IP address and UDP ports to be used
    // inside the Nmb9 unicast tunnel in the User plane traffic flow information." Used when a
    // Distribution Session's own MBS Session ID carries a TMGI but no AF-supplied SSM (a genuine
    // Broadcast session, per TS29571_CommonData.yaml's MbsSessionId anyOf[tmgi, ssm] and TS 29.580
    // cl.5.3.2.2.2) -- there is then no AF-nominated address to derive an Nmb9 label from, and per
    // the clause above this MBSF must nominate its own instead of leaving the label unset. Mirrors
    // userServiceAnnouncement's own ssmSourceAddress/ssmDestinationAddress config pattern, a
    // different, single, MBSF-internal distribution session with the same "MBSF nominates its own"
    // shape. Port is not configured here: mirrors userServiceAnnouncement's approach of one static
    // config value where only one such session exists, but per-Broadcast-session ContextData
    // already draws its own port at random (see ContextData::ssm_port) for exactly the
    // multiple-concurrent-sessions uniqueness this fixed address alone cannot provide.
    struct {
        std::string sourceAddress;
        std::string destinationAddress;
    } broadcastDistribution;

    std::int64_t actPeriodEstablishedStateDuration = 60;
    int32_t userServicesWithViaMbsDistSession = 0;

    std::optional<std::string> allowedMulticastRange;

    // TS 29.500 V19.7.1 cl.5.2.7.2/table 5.2.7.1-1: 413 (Content Too Large) is mandatory for
    // PATCH and POST. Unset, the 16 million octets that TS 29.501 V19.5.0 cl.6.2 allows a JSON
    // body apply (RequestLimitRules.hh). Only partially closes the requirement: the shared
    // open5gs SBI server silently truncates bodies past its own OGS_MAX_SDU_LEN before this
    // check (or any NF's) ever runs -- see rt-mbs-transport-function.md's own M8 entry for the
    // full account of that residual gap.
    std::optional<size_t> maxRequestBodySize;

    // The link MTU, in bytes, that the MBS Distribution Session's packets are sent over. Used only to
    // work out the transport overhead the SDP bandwidth line has to account for.
    //
    // TS 26.346 V18.2.0 clause 7.3.2.10 makes the bandwidth value the largest one-second sum of packet
    // sizes, and fixes what a packet size means:
    // “The size of the packet shall be the complete packet, i.e. IP, UDP and FLUTE headers, and the data payload.”
    // The rate the MBSF holds (maxContBitRate) does not say whether it already counts those transport
    // headers, and neither TS 29.580 nor TS 26.502 settles it, so the adjustment cannot be derived and
    // no default is invented for it (RULES.md rule 12). Unset means the rate is written through
    // unadjusted, which is what happened before this option existed, and a warning names the clause.
    std::optional<size_t> sdpBandwidthMtu;

    // The share, in percent of the object data, that the in-band metadata units (the FDT Instances) of an Object Distribution Session add to its bit rate
    // at the MBSTF. No clause gives a size for them, so none is invented (RULES.md rule 12): unset means that nothing is added, and a warning says so.
    // Basis: 3GPP TS 26.517 V19.3.0, clause 6.1.1.
    std::optional<size_t> inBandMetadataOverheadPercent;

    // Where the MBSF asks the MBSTF to notify the events of a Distribution Session: false (mbsf.mbstfStatusSubscription "create", the default) puts the
    // subscription in the creation of the Distribution Session, true ("separate") makes the Nmbstf_MBSDistributionSession_StatusSubscribe request after it
    // and the StatusUnsubscribe request when the Distribution Session is released. Both are provided for by the specifications.
    // Basis: 3GPP TS 26.502 V19.6.0, clause 5.3 step 12; 3GPP TS 29.581 V19.3.0, clause 6.1.6.2.10.
    bool mbstfStatusSubscriptionSeparate = false;

    /** The success response to a PUT or PATCH of an MBS User Service or an MBS User Data Ingest Session when the request asks for none in particular
     * (mbsf.updateResponse): 200 with the updated representation, the default, or 204 with no content. Both are provided for by the specification, see
     * UpdateResponseRules.hh.
     * Basis: 3GPP TS 29.580 V19.6.0, clause 5.3.2.4.2. */
    updateresponse::Style updateResponseStyle = updateresponse::Style::REPRESENTATION;

    /** Where the MBSF has the TMGI of a Distribution Session without an MBS Session ID allocated (mbsf.tmgiAllocation): withSession, the default, asks the
     * MB-SMF for it in the creation of the MBS Session, first allocates it with Nmbsmf_TMGI_Allocate and creates the MBS Session with it. The two clauses are
     * followed in turn, see TmgiAllocationRules.hh.
     * Basis: 3GPP TS 26.502 V19.6.0, clause 5.3. */
    tmgiallocation::Mode tmgiAllocationMode = tmgiallocation::Mode::WITH_SESSION;

    /** Whether the MBSF interacts with the PCF for the MBS Sessions it creates at the MB-SMF (mbsf.mbsPolicyAuthorization): false, the default, leaves the PCF
     * to the MB-SMF and gives the MB-SMF the MBS Service Information; true creates, modifies and deletes the MBS Application Session Context at the PCF, and
     * the MB-SMF is not given the MBS Service Information. The decision is taken from the local configuration and applies to the whole life of an MBS Session.
     * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
    bool mbsPolicyAuthorization = false;

    /** The Data Network Name and the S-NSSAI that the MBSF selects for the MBS Sessions it creates at the MB-SMF (mbsf.mbsSessionDnn, mbsf.mbsSessionSnssai). The
     * Application Provider gives neither at Nmb10, and both are "Selected by MBSF based on MBS Application Provider authorisation"; the authorisation is a matter of
     * the MBSF's configuration here, one value for all Application Providers. Neither is set by default, and the MB-SMF then selects them.
     * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.9. */
    std::optional<std::string> mbsSessionDnn;
    std::optional<mbssessionnetwork::Snssai> mbsSessionSnssai;

    /** Whether the MBSF tells the MB-SMF that the PCF has to be contacted when it updates the MBS Service Information of an MBS Session and does not interact
     * with the PCF itself (mbsf.mbsContactPcfIndication): false, the default, leaves the MB-SMF to decide, as for a deployment without dynamic PCC.
     * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.7. */
    bool mbsContactPcfIndication = false;

    /** Whether the MBSF asks the BSF for the PCF that serves a location dependent MBS Session before it creates the context there
     * (mbsf.pcfBindingLookup): true, the default; false for a deployment with a single PCF, where the BSF is not needed.
     * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
    bool pcfBindingLookup = true;

    /** The conformance profiles that every Distribution Session Description of the MBSF lists (mbsf.conformanceProfiles), as term identifiers: URNs or URLs that are
     * valid encodedv values, see ConformanceProfileRules.hh. Empty by default, and the Distribution Session Descriptions then state none, which makes them conform to the Baseline
     * profile. The Application Provider cannot give them per Distribution Session: Table 6.2.6.2.3-1 of TS 29.580 has no attribute for the Conformance profiles of Table 4.5.6-1 of TS 26.502.
     * Basis: 3GPP TS 26.517 V19.3.0, clause 12.2. */
    std::vector<std::string> conformanceProfiles;

    /** What the MBSF does with the mbsDistSessState of the Distribution Sessions in the body of a POST, a PUT or a PATCH (mbsf.requestedDistSessState): ignore, the
     * default, leaves it out, as the specification gives the attribute to the response only, accept takes it as the MBSF did before. See RequestedStateRules.hh.
     * Basis: 3GPP TS 29.580 V19.6.0, clause 6.2.6.2.3. */
    requestedstate::Mode requestedDistSessStateMode = requestedstate::defaultMode();

    /** The redirections the operator has configured (mbsf.redirects), which answer the requests they name with a 307 or 308 to the same resource at another
     * service instance, see RedirectRules.hh. None is configured by default, and then no request is redirected.
     * Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1. */
    const std::vector<redirect::Entry> &redirects() const { return m_redirects; }

    /* The NR frequencies a Broadcast MBS Distribution Session is transmitted on. TS 26.517 V19.3.0 table 5.2.9-1 gives
     * nrParameters of AvailabilityInformation presence M, so the announcement of a Broadcast session always carries them.
     * TS 26.517 V19.3.0 clause 5.2.9, NOTE 2: “The radio frequencies may be obtained by interrogating the OAM using the value of the mbsFSAId property as a lookup key.”
     * No OAM interface is defined for the MBSF, so the operator lists them in mbsf.nrParameters, which is this
     * implementation's own configuration and not a specified interface. An entry without an mbsFSAId is the default
     * for a session that names none, or none that is listed. A Broadcast session with no frequency is refused where it is
     * provisioned (IngSessionBodyRules.hh). */
    struct NrFrequency {
        std::optional<std::string> mbsFSAId;
        int32_t freqBandIndicator;
        int32_t aRFCNValue;
    };
    const std::vector<NrFrequency> &nrFrequencies() const { return m_nrFrequencies; }
    std::vector<NrFrequency> nrFrequenciesFor(const std::optional<std::string> &mbs_fsa_id) const;

    /** The Intended Service Areas the operator has configured (mbsf.intendedServiceAreas), as the geographic areas that the announcement of a Broadcast
     * MBS Distribution Session states for its MBS FSA id, see IntendedServiceAreaRules.hh. None is configured by default, and then none is announced.
     * Basis: 3GPP TS 38.300 V19.5.0, clause 16.14.12. */
    const std::vector<intendedservicearea::Area> &intendedServiceAreas() const { return m_intendedServiceAreas; }
    std::vector<intendedservicearea::Area> intendedServiceAreasFor(const std::optional<std::string> &mbs_fsa_id) const
    { return intendedservicearea::select(m_intendedServiceAreas, mbs_fsa_id); }

    /** The time synchronisation the operator has configured for the announced Distribution Sessions (mbsf.timeSynchronization), as a model of its own for the
     * description of each one, or nullptr when none is configured.
     *
     * TS 26.517 V19.3.0 clause 5.2.11 gives the parameters, and the endpoints are those of the time service the MBS AS hosts. Nothing in the specifications
     * says how the MBSF learns them or whether the NR SIB9 is transmitted, which is a property of the radio network, so the operator lists them in
     * mbsf.timeSynchronization, which is this implementation's own configuration and not a specified interface. Where the operator lists no endpoint and does
     * not say that SIB9 is transmitted, the time service of the MBS AS co-located with the MBSTF is the endpoint when the MBSF knows its address
     * (mbsf.objectRepairParameters with hostedBy: mbstf). Without any of this the description has none, which clause 5.2.4 reads as the use of SIB9. */
    std::shared_ptr<reftools::mbsf::TimeSynchronizationParameters> timeSynchronizationParameters() const;

    ogs_sockaddr_t *notificationBindAddress;

private:
    void parseCacheControl(Open5GSYamlIter &iter);
    void parseConfiguration(const std::string &pc_key, Open5GSYamlIter &iter);
    void parseUserServAnnSvrConfiguration(const std::string &pc_key, Open5GSYamlIter &iter);
    void parseObjectRepairParameters(Open5GSYamlIter &iter);
    int parseNotificationConfig(const std::string &pc_key, Open5GSYamlIter &iter);
    void parseUserServiceAnnouncement(const std::string &pc_key, Open5GSYamlIter &iter);
    void parseBroadcastDistribution(Open5GSYamlIter &iter);
    void parseNrParameters(Open5GSYamlIter &iter);
    void parseIntendedServiceAreas(Open5GSYamlIter &iter);
    void parseRedirects(Open5GSYamlIter &iter);
    void parseMbsSessionSnssai(Open5GSYamlIter &iter);
    void parseTimeSynchronization(Open5GSYamlIter &iter);
    void checkTimeSynchronization() const;
    std::optional<timesync::Endpoint> mbsAsTimeService() const;
    void parseTimeServiceEndpoint(Open5GSYamlIter &iter, timesync::Parameters &parameters);
    std::vector<NrFrequency> m_nrFrequencies;
    std::vector<intendedservicearea::Area> m_intendedServiceAreas;
    std::vector<redirect::Entry> m_redirects;
    std::optional<timesync::Parameters> m_timeSynchronization;
    void configureMBSAF(const std::string &pc_key, Open5GSYamlIter &iter);
    std::shared_ptr<Open5GSSBIServer> getServerForAddr(const ogs_sockaddr_t *addr, int add_to_server_type);
    const std::shared_ptr<Open5GSSBIServer> &findServerForAddr(const ogs_sockaddr_t *addr) const;
    const std::shared_ptr<Open5GSSBIServer> &findServerForAddr(const ogs_socknode_t *node) const;
    /** Check the files of every tls block of mbsaf.server before any server is started, throwing std::runtime_error for the first that cannot be
     * used. The MBSF is then refused at start whether or not another server could run; a password for a key that is not encrypted is warned about. */
    void checkUserServAnnTls() const;
    void startUserServAnnServers();
    void createUserServAnnRequestHandler();

    std::shared_ptr<std::recursive_mutex> m_userDataIngSessMutex;
    std::map<std::string, std::weak_ptr<UserService> > m_userDataIngSessIndex;

    std::shared_ptr<std::recursive_mutex> m_mbsSessionIdsMutex;
    RefCountedSet<UniqueMbsSessionId> m_mbsSessionIds;

    std::shared_ptr<std::recursive_mutex> m_userDataIngStatSubscMutex;
    std::map<std::string, std::shared_ptr<UserDataIngStatSubsc> > m_userDataIngStatSubscs;

    std::shared_ptr<std::recursive_mutex> m_notifServerMapMutex;
    std::map<std::string, std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> > m_notifServerMap;
    std::shared_ptr<Open5GSSBIServer> m_ephemeralNotificationServer;
    std::mutex m_ephemeralNotificationServerMutex;

    std::shared_ptr<std::recursive_mutex> m_userServiceAnnChannelMutex;
    std::shared_ptr<UserServiceAnnChannel> m_userServiceAnnChannel;

    std::shared_ptr<reftools::common::httpxpp::HTTPRequestHandler> m_userServAnnRequestHandler;
    std::unordered_set<reftools::common::httpxpp::SockAddr> m_userServAnnAddresses;
    /* The tls block and the advertised host name of the mbsf.mbsAF.server entry that each address came from. */
    std::unordered_map<reftools::common::httpxpp::SockAddr, reftools::common::httpxpp::HTTPServer::TlsConfig> m_userServAnnTls;
    std::unordered_map<reftools::common::httpxpp::SockAddr, std::string> m_userServAnnAdvertise;
    std::list<std::shared_ptr<reftools::common::httpxpp::HTTPServer> > m_userServAnnServers;
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_CONTEXT_HH_ */
