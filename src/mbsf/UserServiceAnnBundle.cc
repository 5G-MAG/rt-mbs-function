/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: User Service Announcement class
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * Author(s): Dev Audsin <dev.audsin@bbc.co.uk>
 *            David Waring <david.waring2@bbc.co.uk>
 * License: 5G-MAG Public License v1
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://drive.google.com/file/d/1cinCiA778IErENZ3JN52VFW-1ffHpx7Z/view
 */

// Open5GS includes
#include "ogs-app.h"
#include "ogs-sbi.h"

// C library includes
#include <stdio.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>

// standard template library includes
#include <atomic>
#include <chrono>
#include <exception>
#include <fstream>
#include <filesystem>
#include <memory>
#include <random>
#include <stdexcept>
#include <algorithm>
#include <string>
#include <system_error>
#include <cstdint>
#include <iostream>
#include <optional>
#include <uuid/uuid.h>
#include <netinet/in.h>
#include <list>

// SDP Library includes
#include <rtsdp/SDP.hh>

// App header includes
#include "common.hh"
#include "ServiceAnnouncementMediaTypes.hh"
#include "App.hh"
#include "Context.hh"
#include "DistributionSessionInfo.hh"
#include "MBSFNetworkFunction.hh"
#include "MBSMFMBSSession.hh"
#include "MBSProblemCause.hh"
#include "NfServer.hh"
#include "Nmb2Build.hh"
#include "Open5GSEvent.hh"
#include "QoSReq.hh"
#include "InBandMetadataRules.hh"
#include "SdpConnectionRules.hh"
#include "LocatorName.hh"
#include "ServiceNameDescRules.hh"
#include "UserDataIngSession.hh"
#include "UserService.hh"
#include "UserServiceDesc.hh"

#include "openapi/model/MBSDistributionSessionInfo.h"
#include "openapi/model/DistributionMethod.h"
#include "openapi/model/MbsSessionId.h"
#include "openapi/model/ObjDistributionOperatingMode.h"
#include "openapi/model/ObjAcquisitionMethod.h"

#include "utilities.hh"
#include "AnnouncementTmgiRules.hh"
#include "openapi/model/Tmgi.h"
#include "openapi/model/PlmnId.h"

#include "UserServiceAnnBundle.hh"

using reftools::mbsf::DistributionMethod;
using reftools::mbsf::DistSessionState;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::MbsSessionId;
using reftools::mbsf::ObjDistributionOperatingMode;
using reftools::mbsf::ObjAcquisitionMethod;

LIBRTSDP_NAMESPACE_USING(SDP);
LIBRTSDP_NAMESPACE_USING(ConnectionInformation);
LIBRTSDP_NAMESPACE_USING(MediaDescription);
LIBRTSDP_NAMESPACE_USING(Originator);
LIBRTSDP_NAMESPACE_USING(TimingInformation);

MBSF_NAMESPACE_START

UserServiceAnnBundle::UserServiceAnnBundle(const std::shared_ptr<UserDataIngSession> &user_data_ing_session)
        :m_userDataIngSession(user_data_ing_session)
        ,m_nameOfFilesToServe()
        ,m_userServiceAnnChange()
        ,m_userServiceAnnMutex(new std::recursive_mutex)
        ,m_userServiceAnnThreadCancel(false)
        ,m_userServiceAnnThreadRunning(false)
        ,m_rebuild(false)
        ,m_done(false)

{
    startWorker();
};

void UserServiceAnnBundle::wait() {
    std::unique_lock<std::recursive_mutex> lock(*m_userServiceAnnMutex);
    m_userServiceAnnChange.wait(lock, [this] { return m_done.load(); });
}

/* Drops a reference to the Ingest Session on a thread of its own.

   The session owns this bundle, and the bundle's destructor joins the worker thread. If the Ingest
   Session was deleted while the worker held the only remaining reference, releasing it on the worker
   would run the bundle's destructor on the thread it is meant to join: the join is skipped for the
   current thread, and the std::thread member is then destroyed while still joinable, which calls
   std::terminate. The mutex the worker still holds would also be freed under it. Released here
   instead, the destructor waits for the worker to return. code-derived, no spec claim. */
static void release_ingest_session(std::shared_ptr<UserDataIngSession> &&session)
{
    std::thread([held = std::move(session)]() mutable { held.reset(); }).detach();
}

void UserServiceAnnBundle::worker()
{
    while (m_rebuild) {
        m_rebuild = false;
        std::lock_guard<decltype(m_userServiceAnnMutex)::element_type> lock(*m_userServiceAnnMutex);

        if (m_userServiceAnnThreadCancel) {
            finish();
            return;
        }

        m_userServiceAnnThreadRunning = true;

        /* Held for the whole pass, so that no other lock() of the weak pointer below can be the one
           that drops the last reference. */
        auto user_data_ing_session = m_userDataIngSession.lock();
        if (!user_data_ing_session) {
            finish();
            return;
        }

        clearServingFiles();

        if(!writeAnnouncement()) {
            ogs_error("Unable to write announcement.json to local file system");
        }

        user_data_ing_session->forEachDistributionSessionInfo([this](const auto &id, const auto &ctx) -> bool {
            /* Only the Distribution Sessions that the announcement describes have a Session Description in the bundle: not one that has yet to be ESTABLISHED,
               nor one that the MBSF stopped after a severe error.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6. */
            if (!ctx->describedInAnnouncement()) return true;
            if (!writeServiceDescriptionProtocolDoc(ctx)) {
                ogs_error("Unable to write SDP file");
            }
            return true;
        });
        user_data_ing_session->userServiceAnnBundled();
        release_ingest_session(std::move(user_data_ing_session));
    }

    finish();
}

void UserServiceAnnBundle::finish() {
    m_done = true;
    notify();
    m_userServiceAnnThreadRunning = false;
}

void UserServiceAnnBundle::startWorker()
{
    m_rebuild = true;
    if (!m_userServiceAnnThreadRunning) {
        if (m_userServiceAnnThread.joinable()) m_userServiceAnnThread.detach();
        m_userServiceAnnThread = std::thread([this] () {worker();});
    }
}

bool UserServiceAnnBundle::writeAnnouncement()
{
    auto user_data_ing_session = m_userDataIngSession.lock();
    if (!user_data_ing_session) return false;
    std::shared_ptr<UserServiceDesc> user_service_desc = user_data_ing_session->userServiceDesc();
    //const std::shared_ptr<reftools::mbsf::UserServiceDescription> &user_service_description = user_service_desc->userServiceDescription();
    std::string json_str(announcementDocument(user_service_desc));

    std::filesystem::path abs_directory_path{App::self().context()->userServiceAnnDocRoot()};
    try {
        abs_directory_path = std::filesystem::absolute(abs_directory_path);
    } catch (std::filesystem::filesystem_error &ex) {
        ogs_error("Failed to write announcement.json, Error: %s", ex.what());
        return false;
    }
    abs_directory_path /= user_data_ing_session->userDataIngSessionId();
    std::filesystem::path metadata_dir = abs_directory_path / ".metadata" / "";
    abs_directory_path /= "";
    std::string user_service_announcement_file_name = "announcement.json";
    std::string err;
    bool rv = writeToFile(abs_directory_path.string(), user_service_announcement_file_name, json_str, err);
    if (rv) {
        rv = writeToFile(metadata_dir.string(), user_service_announcement_file_name, "Content-Type: " USER_SERVICE_DESCRIPTIONS_MIME_TYPE "\r\n", err);
        if (rv) {
            addToServingFiles(user_service_announcement_file_name);
        } else {
            ogs_error("Failed to write metadata for %s, Error: %s", user_service_announcement_file_name.c_str(), err.c_str());
        }
    } else {
        ogs_error("Failed to write %s, Error: %s", user_service_announcement_file_name.c_str(), err.c_str());
    }
    return rv;

}

bool UserServiceAnnBundle::writeServiceDescriptionProtocolDoc(const std::shared_ptr<UserDataIngSession::ContextData> &dist_session_ctx)
{
    auto user_data_ing_session = m_userDataIngSession.lock();
    if (!user_data_ing_session) return false;
    std::string err;

    std::filesystem::path root_dir{App::self().context()->userServiceAnnDocRoot()};
    root_dir /= user_data_ing_session->userDataIngSessionId();
    auto metadata_dir = root_dir / ".metadata";

    /* The file is the one that the locator of the Distribution Session names, which has the key as one segment of a URL (TS 29.580 V19.6.0, Table 6.2.6.2.2-1, mbsDisSessInfos). */
    std::filesystem::path sdp_filename{locatorname::segment(dist_session_ctx->distSessionInfoKey) + ".sdp"};

    // servNameDescs is required with minItems:1 (TS29580_Nmbsf_MBSUserService.yaml), so front() itself
    // is schema-safe. Each list entry is still individually optional in the generated model, wrapped in
    // std::optional<std::shared_ptr<...>>, and front() being present says nothing about whether
    // front()'s own optional is empty; hence the check below.
    const auto &serv_name_descs = user_data_ing_session->mbsUserService()->getMBSUserService()->getServNameDescs();
    // The session name is the name of the first entry, or its description where the entry gives no name.
    // Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.7.
    std::string session_name = (!serv_name_descs.empty() && serv_name_descs.front().has_value())
        ? servicenamedesc::announcedName(servicenamedesc::Entry{serv_name_descs.front().value()->getServName(), serv_name_descs.front().value()->getServDescrip()}).value_or(std::string("-"))
        : std::string("-");

    auto [start_time, end_time] = user_data_ing_session->activeTimeRange();
    auto timings = TimingInformation::makeTimingInformation(start_time.value_or(TimingInformation::NO_TIMESTAMP),
                                                            end_time.value_or(TimingInformation::NO_TIMESTAMP));

    int family = AF_UNSPEC;
    std::string ssm_source;
    std::string ssm_dest;
    std::string ssm_proto;

    if (dist_session_ctx->ssm) {
        auto &ssm_source_ipv4 = dist_session_ctx->ssm->getSourceIpAddr()->getIpv4Addr();
        auto &ssm_source_ipv6 = dist_session_ctx->ssm->getSourceIpAddr()->getIpv6Addr();
        if (ssm_source_ipv6) {
            ssm_source = *ssm_source_ipv6.value();
            ssm_dest = *dist_session_ctx->ssm->getDestIpAddr()->getIpv6Addr().value();
            ssm_proto = "IN IP6";
            family = AF_INET6;
        } else if (ssm_source_ipv4) {
            ssm_source = ssm_source_ipv4.value();
            ssm_dest = dist_session_ctx->ssm->getDestIpAddr()->getIpv4Addr().value();
            ssm_proto = "IN IP4";
            family = AF_INET;
        } else {
            ogs_error("Unknown SSM address type while building SDP file %s", sdp_filename.string().c_str());
            return false;
        }
    }

    /* Without a source address there is no conformant session description to write, so refuse here
       with the reason rather than a few lines further on as an out_of_range from the serialiser.

       TS 26.346 V18.2.0 clause 7.3.2.1: “There shall be exactly one IP sender address per MBMS download session, and thus there shall be exactly one IP source address per complete MBMS download session SDP description.”

       This is reachable for a Broadcast MBS Session, which carries no SSM and so reaches this point
       with nothing to put in the source-filter. Which address such a session should declare is not
       decided here: it is not the SSM source, and no clause or configuration option supplies it, so
       inventing one would be a bound resting on nothing (RULES.md rule 12). Recorded against
       5G-MAG/rt-mbs-function#53 and raised with the maintainers; until it is answered a Broadcast
       session with no SSM has no announcement, and now says so. */
    if (ssm_source.empty()) {
        /* A Broadcast MBS Session carries no SSM, so the addresses come from the same place the MBSF
           already takes them when it tells the MBSTF what to send: the broadcastDistribution
           configuration, used for the Nmb9 flow addresses at Nmb2Build.cc:347-354. Those are the
           addresses the FLUTE packets will actually carry, so they are what the session description
           has to describe; taking them from anywhere else would announce one thing and send another.

           TS 26.346 V18.2.0, clause 7.3.2.1: “There shall be exactly one IP sender address per MBMS download session, and thus there shall be exactly one IP source address per complete MBMS download session SDP description.”

           IPv4 only, matching what the configuration documents and what the Nmb9 path above builds. */
        const auto &bcast_source = App::self().context()->broadcastDistributionSourceAddress();
        const auto &bcast_dest = App::self().context()->broadcastDistributionDestinationAddress();
        if (!bcast_source.empty() && !bcast_dest.empty()) {
            ssm_source = bcast_source;
            ssm_dest = bcast_dest;
            ssm_proto = "IN IP4";
            family = AF_INET;
        } else {
            ogs_error("No source address for the session description of %s: a Broadcast MBS Session "
                      "carries no SSM, and TS 26.346 clause 7.3.2.1 requires exactly one IP source "
                      "address. Set mbsf.broadcastDistribution's sourceAddress and destinationAddress, "
                      "the same pair the Nmb9 flow uses. No announcement is written for this "
                      "Distribution Session.", sdp_filename.string().c_str());
            return false;
        }
    }

    /* The attribute states which kind of MBS Session delivers this Distribution Session, not how
       its content is addressed. TS 26.517 V18.6.0 clause 6.2.2.2, table 6.2.2.2-1, row broadcast:
       "The MBS Distribution Session is delivered using a Broadcast MBS Session."

       Deriving it from the presence of an SSM address pair, as this did, is a different question:
       a Broadcast MBS Session carries SSM-addressed content perfectly well, and every Broadcast
       session provisioned with an SSM was therefore announced to receivers as multicast. The
       service's own type is already carried per Distribution Session for exactly this kind of
       decision (see UserDataIngSession.cc's own BROADCAST test), so use it, and fall back to the
       address-shape guess only where the type is unknown. */
    announcementtmgi::ServiceType service_type = dist_session_ctx->ssm ? announcementtmgi::ServiceType::MULTICAST
                                                                       : announcementtmgi::ServiceType::BROADCAST;
    if (!dist_session_ctx->userServType.empty()) {
        service_type = (ogs_strcasecmp(dist_session_ctx->userServType.c_str(), "BROADCAST") == 0)
                           ? announcementtmgi::ServiceType::BROADCAST : announcementtmgi::ServiceType::MULTICAST;
    }

    /* The TMGI is the one of the MBS Session where the MB-SMF has allocated it, and the one in the mbsSessionId of the Distribution Session where the
       Application Provider nominated it, or the MBSF allocated it before the MBS Session. A TMGI object can exist before the MB-SMF has assigned an MBS
       Service ID to it (the library documents mb_smf_sc_tmgi_new() as creating a TMGI that "has no mbs_service_id", and the field is then NULL), which is no
       TMGI to announce yet.
       Basis: 3GPP TS 26.517 V19.3.0, clause 6.2.2.2. */
    std::optional<uint64_t> tmgi_number;
    if (dist_session_ctx->tmgi && dist_session_ctx->tmgi->mbs_service_id && *dist_session_ctx->tmgi->mbs_service_id) {
        char *mcc = ogs_plmn_id_mcc_string(&dist_session_ctx->tmgi->plmn);
        char *mnc = ogs_plmn_id_mnc_string(&dist_session_ctx->tmgi->plmn);
        tmgi_number = announcementtmgi::tmgiDecimal(dist_session_ctx->tmgi->mbs_service_id, mcc ? mcc : "", mnc ? mnc : "");
        if (mcc) ogs_free(mcc);
        if (mnc) ogs_free(mnc);
    } else if (dist_session_ctx->info) {
        const std::optional<std::shared_ptr<MbsSessionId> > &session_id = dist_session_ctx->info->getMbsSessionId();
        if (session_id.has_value() && session_id.value() && session_id.value()->getTmgi().has_value() && session_id.value()->getTmgi().value() &&
                session_id.value()->getTmgi().value()->getPlmnId()) {
            const auto &tmgi = session_id.value()->getTmgi().value();
            tmgi_number = announcementtmgi::tmgiDecimal(tmgi->getMbsServiceId(), tmgi->getPlmnId()->getMcc(), tmgi->getPlmnId()->getMnc());
        }
    }
    if (!tmgi_number) {
        const bool tmgi_known = (dist_session_ctx->tmgi && dist_session_ctx->tmgi->mbs_service_id) ||
                                (dist_session_ctx->info && dist_session_ctx->info->getMbsSessionId().has_value() &&
                                 dist_session_ctx->info->getMbsSessionId().value() && dist_session_ctx->info->getMbsSessionId().value()->getTmgi().has_value());
        if (tmgi_known) ogs_error("The TMGI of %s is not an MBS Service ID and a PLMN, omitting the MBS service type from the announcement",
                                  dist_session_ctx->distSessionInfoKey.c_str());
    }

    /* A Multicast MBS Session that is identified by an SSM address has no TMGI and no attribute, as the attribute has no form without a TMGI.
       Basis: 3GPP TS 26.517 V19.3.0, clause 6.2.2.1. */
    std::optional<std::string> service_type_value;
    if (announcementtmgi::attributeRequired(service_type, tmgi_number.has_value())) {
        service_type_value = announcementtmgi::attributeValue(service_type, tmgi_number);
        if (!service_type_value) {
            ogs_warn("The Broadcast MBS Session of %s has no TMGI yet, the MBS service type is not in the announcement until it has",
                     dist_session_ctx->distSessionInfoKey.c_str());
        }
    }


    /* The main service language is deliberately not carried in the Session Description. TS 26.517
       V18.6.0 clause 6.2.2.1, Restrictions: "The Service-language(s) per media (clause 7.3.2.9 of
       [7]) shall not be used. It is assumed that the service languages are described within an
       application manifest." Clause 7.3.2.9 of TS 26.346 is the "a=lang" attribute. */
    /* FLUTE/UDP is what identifies the Object Distribution Method, so it is declared only for a
       session using it. TS 26.517 V18.6.0 clause 6.2.1: "The usage of this distribution method is
       identified in the MBS Session Description metadata unit as defined in clause 6.2.3, in
       particular by the indication of the protocol FLUTE/UDP in combination with the MBS service
       type." Declaring it for a Packet Distribution Session announces a method that session does not
       use.

       A Packet Distribution Session is described by what the Application Provider provisioned: each
       media component of mbsServInfo whose codecs give an "m" line is announced with that line's media,
       protocol and formats (TS 26.517 V18.6.0 clause 7.2.3.1 bases its Session Description on TS 26.346
       clauses 8.3 and 8B.3, where RTP/AVP and the payload types identify an RTP stream). PacketDistrMethInfo
       itself carries no transport protocol, so a session with nothing described falls back to the plain
       transport instead of a guessed RTP profile.

       That transport is "udp" (RFC 8866 section 8.2.3: “"udp" indicates direct use of UDP.”), and its
       format must then be a media subtype: RFC 8866 section 8.2.3, “For the "udp" protocol, the allowed <fmt> values are media subtypes from the IANA Media Types registry.” With nothing provisioned to
       say what the packets carry, application/octet-stream is the one that claims nothing about them. */
    const bool object_distribution = dist_session_ctx->info && dist_session_ctx->info->getDistrMethod() &&
                                     dist_session_ctx->info->getDistrMethod()->getValue() == DistributionMethod::VAL_OBJECT;
    // “"a=FEC-declaration:" fec-ref SP fec-enc-id”, with “a=FEC-declaration:0 encoding-id=1”.
    //
    // The encoding ID is not free to choose. TS 29.580 V18.8.0 clause 6.2.6.2.14, table
    // 6.2.6.2.14-1, row fecScheme: “It shall be identified using a term from the IANA: "Reliable
    // Multicast Transport (RMT) FEC Encoding IDs and FEC Instance IDs" [20] expressed as a URN,
    // e.g.: urn:ietf:rmt:fec:encoding:0”, so the trailing integer of that URN is the encoding ID
    // itself and is read from the session rather than assumed. A session with no FEC
    // configuration is Compact No-Code, encoding ID 0, which is what this announced
    // unconditionally before: that was right only when no FEC was provisioned, and announced
    // "no FEC" for a Raptor session, which is a statement the receiver would act on.
    unsigned fec_encoding_id = 0;
    bool has_fec = false;
    if (dist_session_ctx->info) {
        const auto &fc = dist_session_ctx->info->getFecConfig();
        if (fc.has_value() && fc.value()) {
            has_fec = true;
            static const std::string urn_prefix{"urn:ietf:rmt:fec:encoding:"};
            const std::string &scheme = fc.value()->getFecScheme();
            if (scheme.compare(0, urn_prefix.size(), urn_prefix) == 0) {
                const std::string id_part = scheme.substr(urn_prefix.size());
                if (!id_part.empty() &&
                    id_part.find_first_not_of("0123456789") == std::string::npos) {
                    fec_encoding_id = static_cast<unsigned>(std::stoul(id_part));
                } else {
                    ogs_warn("fecScheme \"%s\" is not a %s<id> URN; announcing no FEC instead of "
                             "guessing an encoding ID", scheme.c_str(), urn_prefix.c_str());
                }
            } else {
                ogs_warn("fecScheme \"%s\" is not a %s<id> URN; announcing no FEC instead of "
                         "guessing an encoding ID", scheme.c_str(), urn_prefix.c_str());
            }
        }
    }

    const auto announced = announcedAttributes(object_distribution, has_fec);

    /* Builds one media line of the session: the transport and content description, the connection
       address, the bandwidth and the FEC reference. A Packet Distribution Session announces one per
       media component the Application Provider described, an Object Distribution Session or a packet
       one with nothing described announces one. */
    using MediaAttributes = std::vector<std::pair<std::string, std::optional<std::string>>>;
    auto build_media = [&](const std::string &media_type, const std::string &proto, const std::string &fmt,
                           const MediaAttributes &extra_attributes) {
        auto media = MediaDescription::makeMediaDescription(media_type, dist_session_ctx->ssm_port, proto, fmt);
        /* A packet session has its "c=" line at session level (see sdpconnection::place below), so only an object one has it here. */
        if (!ssm_dest.empty() && object_distribution) {
            auto conn_info = ConnectionInformation::makeConnectionInformation(ssm_dest, family);
            media->connectionInformationAdd(conn_info);
        }
        auto *bitrate = QoSReq::bitrate(dist_session_ctx->info->getMaxContBitRate());
        if (bitrate) {
            /* The bandwidth line has to describe whole packets on the wire, not the content inside them.

               TS 26.346 V18.2.0 clause 7.3.2.10: “The size of the packet shall be the complete packet, i.e. IP, UDP and FLUTE headers, and the data payload.”

               maxContBitRate does not say whether it already counts the IP and UDP headers. TS 26.502
               V18.6.0 clause 4.5.6 calls it a bit rate "for content", while clause 4.3.3.2 has the packet
               scheduling subfunction pace the outgoing packet stream by it, and TS 29.571 gives the type a
               format and no semantics. Nothing decides it, and neither Nmb10 nor Nmb9 carries the MTU the
               conversion needs, so the adjustment rests on an operator-set option rather than on a number
               invented here (RULES.md rule 12).

               With the MTU known, a packet carries mtu - transport_header bytes of ALC, so the rate that
               paces ALC bytes corresponds to a wire rate of rate * mtu / (mtu - transport_header). This
               assumes packets are filled to the MTU, which understates the overhead for the smaller
               packets (a short final symbol, a small FDT), so it is a floor on the adjustment rather than
               the exact largest second. */
            uint64_t as_bitrate = sdpBandwidthBitRate(*bitrate, App::self().context()->sdpBandwidthMtu,
                                                      family == AF_INET6);
            if (!App::self().context()->sdpBandwidthMtu) {
                ogs_warn("mbsf.sdpBandwidthMtu is not configured, so the SDP bandwidth omits the IP and UDP "
                         "headers that TS 26.346 clause 7.3.2.10 requires it to count");
            } else if (as_bitrate == *bitrate) {
                ogs_error("mbsf.sdpBandwidthMtu is not larger than the transport header; bandwidth written "
                          "without the adjustment clause 7.3.2.10 requires");
            }
            /* "AS", not a bare figure. TS 26.346 V18.2.0 clause 7.3.2.10: “The maximum bit rate
               required by this FLUTE session shall be specified using the "AS" bandwidth modifier [14]
               on media level.”

               Without the modifier the library emits "b=<value>", which is not a bandwidth line at all:
               RFC 4566 section 5.8 gives the field as "b=<bwtype>:<bandwidth>", so a receiver either
               rejects it or ignores it, and the session's rate goes undeclared. */
            media->bandwidthInformationAdd(as_bitrate/1000, "AS"); // SDP bit rates are in kilobits/s
            delete bitrate;
        }

        /* a=FEC is a reference to a FEC-declaration, so it cannot stand without one. TS 26.346 V18.2.0
           clause 7.3.2.8: "This is a media-level only attribute, used as a short hand to reference one
           of one or more FEC-declarations." Emitting it for a session with no declaration left a
           dangling reference. */
        if (announced.fec) media->mediaAttributeAdd("FEC", "0");
        for (const auto &attribute : extra_attributes) media->mediaAttributeAdd(attribute.first, attribute.second);
        return media;
    };

    std::vector<std::shared_ptr<MediaDescription>> medias;
    if (!object_distribution && dist_session_ctx->info) {
        /* TS 29.580 V18.8.0 table 6.2.6.2.3-1 mbsServInfo carries the media components the Application
           Provider describes; each one's codecs say what its packets carry (see packetMediaFromCodecData). */
        const auto &serv_info = dist_session_ctx->info->getMbsServInfo();
        if (serv_info.has_value() && serv_info.value()) {
            /* In the order of mbsMedCompNum, the component's own number, not that of the map's key, which
               the Application Provider chooses freely. */
            std::vector<std::pair<std::string, reftools::mbsf::MbsMediaCompRm *>> ordered;
            for (const auto &comp : serv_info.value()->getMbsMediaComps()) {
                if (comp.second.has_value() && comp.second.value())
                    ordered.emplace_back(comp.first, comp.second.value().get());
            }
            std::stable_sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) {
                return a.second->getMbsMedCompNum() < b.second->getMbsMedCompNum();
            });
            for (const auto &comp : ordered) {
                const auto &media_info = comp.second->getMbsMediaInfo();
                if (!media_info.has_value() || !media_info.value()) continue;
                const auto &codecs = media_info.value()->getCodecs();
                if (!codecs.has_value()) continue;
                std::vector<std::string> codec_data;
                for (const auto &c : codecs.value()) if (c.has_value()) codec_data.push_back(c.value());
                const auto packet_media = packetMediaFromCodecData(codec_data);
                if (!packet_media) {
                    ogs_warn("mbsServInfo component [%s]: no usable media line in its codecs, not announced",
                             comp.first.c_str());
                    continue;
                }
                medias.push_back(build_media(packet_media->media, packet_media->proto, packet_media->fmt,
                                             packet_media->attributes));
            }
        }
    }
    if (medias.empty()) {
        medias.push_back(build_media("application", object_distribution ? "FLUTE/UDP" : "udp",
                                     object_distribution ? "0" : "octet-stream", {}));
    }

    /* What the Session Description said before this update, for the new version of it that an extended end time makes.
       Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
    std::string sdp_before;
    TimingInformation::timestamp_type old_end_time = TimingInformation::NO_TIMESTAMP;
    if (dist_session_ctx->sdp) {
        try {
            sdp_before = std::format("{}", *dist_session_ctx->sdp);
        } catch (const std::out_of_range &) {
            sdp_before.clear();
        }
        if (!dist_session_ctx->sdp->timingInformations().empty()) old_end_time = dist_session_ctx->sdp->timingInformations().front()->endTime();
    }
    const bool end_extended = dist_session_ctx->sdp && inbandmetadata::endExtended(old_end_time, timings->endTime(), TimingInformation::NO_TIMESTAMP);

    if (dist_session_ctx->sdp) {
        // Update existing SDP
        if (dist_session_ctx->sdp->sessionName() != session_name) dist_session_ctx->sdp->sessionName(session_name);
        if (*dist_session_ctx->sdp->timingInformations().front() != *timings) {
            dist_session_ctx->sdp->timingInformationsClear();
            dist_session_ctx->sdp->timingInformationAdd(timings);
        }
        const auto existing_medias = dist_session_ctx->sdp->mediaDescriptions();
        bool media_changed = existing_medias.size() != medias.size();
        if (!media_changed) {
            auto existing = existing_medias.begin();
            for (const auto &m : medias) {
                if (**existing != *m) { media_changed = true; break; }
                ++existing;
            }
        }
        if (media_changed) {
            dist_session_ctx->sdp->mediaDescriptionsClear();
            for (const auto &m : medias) dist_session_ctx->sdp->mediaDescriptionAdd(m);
        }

        /* Session-level attributes are rebuilt on both paths rather than left as first written.
           TS 29.580 V18.8.0 clause 5.3.2.4.2 permits every attribute of a Distribution Session
           other than mbsSessionId, mbsDistSessionId and locationDependent to be updated while it
           is INACTIVE, fecConfig among them, and the FEC declaration and redundancy level below
           are derived from it. Leaving the originals in place would keep advertising a FEC scheme
           the session no longer uses. */
        dist_session_ctx->sdp->sessionAttributesClear();
    } else {
        // Create new SDP
        auto origin = Originator::makeOriginator(ssm_source);

        dist_session_ctx->sdp = SDP::makeSDP(origin, session_name, timings);

        for (const auto &m : medias) dist_session_ctx->sdp->mediaDescriptionAdd(m);
    }

    /* The "c=" line is at session level for a packet session, and in the media descriptions for an object one.
       Basis: 3GPP TS 26.346 V19.3.0, clause 8B.3.2.3. */
    sdpconnection::place(*dist_session_ctx->sdp, object_distribution, ssm_dest, family);

    if (service_type_value) dist_session_ctx->sdp->sessionAttributeAdd("mbs-servicetype", *service_type_value);

    // TS 26.346 V18.2.0 clause 7.3.2.8 gives the shape of this attribute, and an example of it:
    /* Declared only for a session that has FEC. TS 26.346 V18.2.0 clause 7.3.2.8: "This attribute
       is optional to use for the download delivery method as the information will be available
       elsewhere (e.g. FLUTE FDT Instances). If this attribute is not used, and no other FEC-OTI
       information is signalled to the UE by other means, the UE may assume that support for FEC id
       0 is sufficient capability to enter the session."

       So omitting it says exactly what a session with no FEC configuration means, while emitting
       "encoding-id=0" states a FEC declaration the session does not have. Raised by review on
       5G-MAG/rt-mbs-function#52: the FEC attributes are only valid where FEC is implemented. */
    if (announced.fecDeclaration) {
        dist_session_ctx->sdp->sessionAttributeAdd(
            "FEC-declaration", std::format("0 encoding-id={}", fec_encoding_id));
    }

    // The AL-FEC overhead the MBSTF was provisioned with is the receiver's only source for the
    // level protecting these objects: the download profile forbids carrying it per object in the
    // FDT (TS 26.346 V18.2.0 clause L.4.4 lists mbms2012:FEC-Redundancy-Level among the
    // attributes that "shall not be carried in the FDT sent by the FLUTE sender:"), so the
    // session description is the only route. TS 29.580 V18.8.0 clause 6.2.6.2.14 defines
    // fecOverHead as a percentage of the unprotected data, which is the same quantity as the
    // redundancy level, so it is emitted unchanged. Omitted when the session provisioned no FEC,
    // since there is then no level to declare.
    if (announced.fecRedundancyLevel && dist_session_ctx->info) {
        const auto &fec_config = dist_session_ctx->info->getFecConfig();
        if (fec_config.has_value() && fec_config.value()) {
            dist_session_ctx->sdp->sessionAttributeAdd(
                "FEC-redundancy-level",
                std::format("0 redundancy-level={}", fec_config.value()->getFecOverHead()));
        }
    }
    if (!ssm_source.empty()) {
        dist_session_ctx->sdp->sessionAttributeAdd("source-filter", std::format("incl {} * {}", ssm_proto, ssm_source));
    }
    /* The TSI identifies a FLUTE session, so it is declared only for one. TS 26.346 V18.2.0
       clause 7.3.2.4: "There shall be exactly one occurrence of this descriptor in a complete FLUTE
       SDP session description and it shall appear at session level."

       A Packet Distribution Session runs no FLUTE session, so it has no TSI to declare and the
       descriptor has no place in its description. Raised by review on
       5G-MAG/rt-mbs-function#52. */
    if (announced.fluteTsi) {
        dist_session_ctx->sdp->sessionAttributeAdd("flute-tsi", std::format("{}", dist_session_ctx->tsi));
    }

    // SessionDescriptionProtocol::operator std::string() (rt-common-shared/lib/rtsdp) throws
    // std::out_of_range for an SDP with no valid origin and no connection information at either
    // session or media level, which is what the code above leaves for a BROADCAST (no SSM)
    // Distribution Session: only the SSM branch supplies an origin address or media connection info.
    // Caught here, consistent with the early-return-on-error pattern used above for an unrecognised
    // SSM address family, so the announcement document is not written and the caller is told; uncaught
    // it would end the MBSF process on every BROADCAST activation using PUSH or SINGLE.
    std::string sdp_content;
    bool new_sdp_version = false;
    try {
        sdp_content = std::format("{}", *dist_session_ctx->sdp);
        /* A Session Description that says something other than the one before is a new version of it, whose origin the library has moved with the changes made to it.
           Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
        new_sdp_version = inbandmetadata::newVersion(sdp_before, sdp_content);
    } catch (const std::out_of_range &ex) {
        ogs_error("Failed to serialise SDP for %s: %s", sdp_filename.string().c_str(), ex.what());
        return false;
    }

    /* The Session Description is located by the URL that the announcement gives it, which is the Content-Location of its body part in the bundle and the URL that identifies it
       in the FLUTE session when a new version of it is sent in-band.
       Basis: 3GPP TS 26.517 V19.3.0, clauses 5.2.4 and 5.3.1A. */
    const std::string locator = App::self().context()->sessionDescriptionLocator(user_data_ing_session->userDataIngSessionId(), dist_session_ctx->distSessionInfoKey);
    bool rv = writeToFile(root_dir.string(), sdp_filename.string(), sdp_content, err);
    if (rv) {
        rv = writeToFile(metadata_dir.string(), sdp_filename.string(), "Content-Type: application/sdp\r\nContent-Location: " + locator + "\r\n", err);
        if (rv) {
            addToServingFiles(sdp_filename.string());
            /* When the end time was extended the new version is sent in-band of the download session, which the MBSTF does for the file that it is given.
               Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
            if (new_sdp_version && end_extended) {
                user_data_ing_session->postInBandMetadata(dist_session_ctx->distSessionInfoKey, inbandmetadata::sdpMediaType(), locator, sdp_content);
            }
        } else {
            ogs_error("Failed to write metadata for %s, Error: %s", sdp_filename.string().c_str(), err.c_str());
        }
    } else {
        ogs_error("Failed to write %s, Error: %s", sdp_filename.string().c_str(), err.c_str());
    }
    return rv;
}

bool UserServiceAnnBundle::writeToFile(const std::string &abs_directory_path, const std::string &file_name,
                const std::string &content, std::string &err)
{
    err.clear();

    try {
        std::filesystem::path directory(abs_directory_path);
        if (!directory.is_absolute()) {
            err = "Provided directory path is not absolute.";
            return false;
        }

        std::error_code ec;
        if (!std::filesystem::exists(directory, ec)) {
            if (!std::filesystem::create_directories(directory, ec)) {
                err = "Failed to create directory: " + ec.message();
                return false;
            }
        } else if (ec) {
            err = "Filesystem error checking directory: " + ec.message();
            return false;
        }

        std::filesystem::path target = directory / file_name;
        std::filesystem::path tmp = target;
        tmp += ".tmp";

        std::ofstream ofs(tmp, std::ios::binary);
        if (!ofs) {
            err = "Failed to open temporary file for writing.";
            return false;
        }

        ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
        if (!ofs) {
            err = "Write failed.";
            ofs.close();
            std::filesystem::remove(tmp, ec);
            return false;
        }
        ofs.close();

        std::filesystem::rename(tmp, target, ec);
        if (ec) {
            std::filesystem::remove(tmp, ec);
            err = "Failed to move temporary file into place: " + ec.message();
            return false;
        }

        return true;
    } catch (const std::filesystem::filesystem_error &e) {
        err = std::string("Filesystem exception: ") + e.what();
        return false;
    } catch (const std::exception &e) {
        err = std::string("Exception: ") + e.what();
        return false;
    } catch (...) {
        err = "Unknown error.";
        return false;
    }
}

void UserServiceAnnBundle::processEvent(ogs_event_t *event)
{

}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
