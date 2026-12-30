/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: App context class
 ******************************************************************************
 * Copyright: (C)2025 British Broadcasting Corporation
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

#include <netinet/in.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <ifaddrs.h>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

#include "ogs-core.h"
#include "ogs-sbi.h"
#include "ogs-app.h"

#include <DocrootHTTPRequestHandler.hh>
#include <HTTPServer.hh>
#include <fstream>
#include "UserServAnnServer.hh"
#include "TlsCheck.hh"
#include "Curl.hh"
#include <PathDelegatorHTTPRequestHandler.hh>
#include <SockAddr.hh>

#include "common.hh"
#include "AnnouncementBundleIndexHandler.hh"
#include "AnnouncementBundleRequestHandler.hh"
#include "AnnouncementBundleUrl.hh"
#include "ConformanceProfileRules.hh"
#include "MbstfStatusSubscriptionRules.hh"
#include "ServerIdentification.hh"
#include "UserServiceDiscoveryHandler.hh"
#include "App.hh"
#include "Open5GSNetworkFunction.hh"
#include "Open5GSSBIHeader.hh"
#include "Open5GSSBIServer.hh"
#include "Open5GSSockAddr.hh"
#include "Open5GSYamlDocument.hh"
#include "Open5GSYamlIter.hh"
#include "UserDataIngStatSubsc.hh"
#include "UserService.hh"
#include "UserServiceAnnChannel.hh"
#include "UserDataIngSession.hh"
#include "UniqueMBSSessionId.hh"
#include "utilities.hh"
#include "openapi/model/ExternalMbsServiceArea.h"
#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/MbsSessionId.h"

#include "AdmissionRules.hh"
#include "Availability.hh"
#include "ClientCredentials.hh"
#include "NfServerHeaderRules.hh"
#include "ObjRepairIngestRules.hh"
#include "ServiceInfoCombination.hh"
#include "Context.hh"
#include "UserServiceDiscoveryHttp.hh"
#include "MbssfService.hh"

using reftools::mbsf::ExternalMbsServiceArea;
using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::MbsSessionId;

HTTPXPP_NAMESPACE_USING(DocrootHTTPRequestHandler);
HTTPXPP_NAMESPACE_USING(HTTPRequestHandler);
HTTPXPP_NAMESPACE_USING(HTTPServer);
HTTPXPP_NAMESPACE_USING(PathDelegatorHTTPRequestHandler);
HTTPXPP_NAMESPACE_USING(SockAddr);

MBSF_NAMESPACE_START

static void parse_overload_control(Open5GSYamlIter &iter);

namespace {

class Socket {
public:
    Socket() :m_fd(-1) {};
    Socket(int family, int typ, int proto) :m_fd(::socket(family, typ, proto)) {};
    Socket(const Socket &other) :m_fd((other.m_fd >= 0)?::dup(other.m_fd):-1) {};
    Socket(Socket &&other) :m_fd(other.m_fd) { other.m_fd = -1; };

    ~Socket() { close(); };

    Socket &operator=(const Socket &other) { m_fd = (other.m_fd >= 0)?::dup(other.m_fd):-1; return *this; };
    Socket &operator=(Socket &other) { m_fd = other.m_fd; other.m_fd = -1; return *this; };

    void close() { if (m_fd >= 0) { ::close(m_fd); m_fd = -1; } };
    void connect(const SockAddr &remote_addr) { if (m_fd >= 0) { ::connect(m_fd, remote_addr.addr(), remote_addr.addrLen()); } };
    SockAddr getLocalSockAddr() const { SockAddr result; if (m_fd >= 0) { result.fromSockName(m_fd); } return result; };

private:
    int m_fd;
};

class NetworkInterface {
public:
    NetworkInterface() :m_name(), m_addr(), m_netmask() {};
    NetworkInterface(const struct ifaddrs &ifa) :m_name(ifa.ifa_name), m_addr(), m_netmask() {
        if(ifa.ifa_addr && (ifa.ifa_addr->sa_family == AF_INET || ifa.ifa_addr->sa_family == AF_INET6)) {
           m_addr = SockAddr(*ifa.ifa_addr);
       }
       if(ifa.ifa_netmask && (ifa.ifa_netmask->sa_family == AF_INET || ifa.ifa_netmask->sa_family == AF_INET6)) {
            m_netmask = SockAddr(*ifa.ifa_netmask);
        }
    };

    NetworkInterface(const NetworkInterface &other) :m_name(other.m_name), m_addr(other.m_addr), m_netmask(other.m_netmask) {};
    NetworkInterface(NetworkInterface &&other) :m_name(std::move(other.m_name)), m_addr(std::move(other.m_addr)), m_netmask(std::move(other.m_netmask)) {};

    ~NetworkInterface() {};

    NetworkInterface &operator=(const NetworkInterface &other) { m_name = other.m_name; m_addr = other.m_addr; m_netmask = other.m_netmask; return *this; };
    NetworkInterface &operator=(NetworkInterface &&other) { m_name = std::move(other.m_name); m_addr = std::move(other.m_addr); m_netmask = std::move(other.m_netmask); return *this; };

    bool operator==(const SockAddr &local_addr) const {
        return local_addr.family() == m_addr.family() && local_addr.applyNetmask(m_netmask) == m_addr.applyNetmask(m_netmask);
    };
    operator bool() const { return !m_name.empty(); };

    const std::string &name() const { return m_name; };
    const SockAddr &address() const { return m_addr; };
    const SockAddr &netmask() const { return m_netmask; };

    bool networkContains(const SockAddr &addr) const { return *this == addr; };

private:
    std::string m_name;
    SockAddr m_addr;
    SockAddr m_netmask;
};

}

static std::list<SockAddr> get_sock_addrs(int family, const std::string &hostname, in_port_t port);
static void clear_directory(const std::string &directory);
static NetworkInterface get_net_interface_for(const SockAddr &local_addr);
static std::string url_escape(const std::string &unescaped);

Context::Context()
    :servers()
    ,cacheControl({60, 60, 60, 60})
    ,capacity({100,100})
    ,allowedMulticastRange()
    ,maxRequestBodySize(std::nullopt)
    ,notificationBindAddress(nullptr)
    ,m_userDataIngSessMutex(new std::recursive_mutex)
    ,m_userDataIngSessIndex()
    ,m_mbsSessionIdsMutex(new std::recursive_mutex)
    ,m_mbsSessionIds()
    ,m_userDataIngStatSubscMutex(new std::recursive_mutex)
    ,m_userDataIngStatSubscs()
    ,m_notifServerMapMutex(new std::recursive_mutex)
    ,m_notifServerMap()
    ,m_userServiceAnnChannelMutex(new std::recursive_mutex)
    ,m_userServiceAnnChannel()
    ,m_userServAnnRequestHandler()
    ,m_userServAnnAddresses()
    ,m_userServAnnServers()
{
}

Context::~Context()
{
    for (auto &svrs : servers) {
        for (auto &svr: svrs) {
            svr.reset();
        }
    }
    {
        std::lock_guard<decltype(m_userDataIngSessMutex)::element_type> lock(*m_userDataIngSessMutex);
        m_userDataIngSessIndex.clear();
    }

    UserDataIngSession::clearRegistries();

    {
        std::lock_guard<decltype(m_userDataIngStatSubscMutex)::element_type> lock(*m_userDataIngStatSubscMutex);
        m_userDataIngStatSubscs.clear();
    }

    if (notificationBindAddress) {
        ogs_freeaddrinfo(notificationBindAddress);
        notificationBindAddress = nullptr;
    }
}

bool Context::parseConfig()
{
    ogs_sbi_server_t *server;
    ogs_list_t *sbi_servers = &ogs_sbi_self()->server_list;
    ogs_list_for_each(sbi_servers, server) {
        servers[OPEN5GS_SBI_SERVER].emplace_back(new Open5GSSBIServer(server));
    }
    Open5GSYamlDocument doc(App::self().configDocument());
    Open5GSYamlIter root_iter(doc);
    while (root_iter.next()) {
        std::string root_key(root_iter.key());
        if (root_key == "mbsf") {
            Open5GSYamlIter mbsf_iter(root_iter);
            while (mbsf_iter.next()) {
                std::string mbsf_key(mbsf_iter.key());
                if (mbsf_key == "sbi" || mbsf_key == "service_name" || mbsf_key == "discovery" || mbsf_key == "default" || mbsf_key == "oauth2") {
                    // Handled by SBI config parser
                } else if (mbsf_key == "serverResponseCacheControl") {
                    Open5GSYamlIter cc_array(mbsf_iter);
                    if (cc_array.type() == YAML_MAPPING_NODE) {
                        parseCacheControl(cc_array);
                    } else if (cc_array.type() == YAML_SEQUENCE_NODE) {
                        if (!cc_array.next()) break;
                        Open5GSYamlIter cc_iter(cc_array);
                        parseCacheControl(cc_iter);
                    } else if (cc_array.type() == YAML_SCALAR_NODE) {
                        break;
                    } else {
                        throw std::out_of_range("Bad configuration node at mbsf.serverResponseCacheControl");
                     }

                } else if (mbsf_key == "objectRepairParameters") {
                    Open5GSYamlIter orp_array(mbsf_iter);
                    if (orp_array.type() == YAML_MAPPING_NODE) {
                        parseObjectRepairParameters(orp_array);
                    } else if (orp_array.type() == YAML_SEQUENCE_NODE) {
                        if (!orp_array.next()) break;
                        Open5GSYamlIter orp_iter(orp_array);
                        parseObjectRepairParameters(orp_iter);
                    } else if (orp_array.type() == YAML_SCALAR_NODE) {
                        break;
                    } else {
                        throw std::out_of_range("Bad configuration node at mbsf.objectRepairParameters");
                     }

                } else if (mbsf_key == "userServiceAnnouncement") {
                    Open5GSYamlIter sa_array(mbsf_iter);
                    if (sa_array.type() == YAML_MAPPING_NODE) {
                        parseUserServiceAnnouncement(mbsf_key, sa_array);
                    } else if (sa_array.type() == YAML_SEQUENCE_NODE) {
                        if (!sa_array.next()) break;
                        Open5GSYamlIter sa_iter(sa_array);
                        parseUserServiceAnnouncement(mbsf_key, sa_iter);
                    } else if (sa_array.type() == YAML_SCALAR_NODE) {
                        break;
                    } else {
                        throw std::out_of_range("Bad configuration node at mbsf.userServiceAnnouncement");
                    }

                } else if (mbsf_key == "activeDistributionSessionsSoftLimit") {
                      std::string active_distribution_sessions_limit(mbsf_iter.value());
                      capacity.activeDistributionSessionsSoftLimit = std::stoi(active_distribution_sessions_limit);

                } else if (mbsf_key == "activeUserServicesSoftLimit") {
                    std::string active_user_services_limit(mbsf_iter.value());
                    capacity.activeUserServicesSoftLimit = std::stoi(active_user_services_limit);
                } else if (mbsf_key == "actPeriodGoToEstablishedState") {
                     std::string act_period_established_state_dur(mbsf_iter.value());
                     actPeriodEstablishedStateDuration = std::stoll( act_period_established_state_dur);
                } else if (mbsf_key == "tlsCaFile") {
                    const std::string ca_file(mbsf_iter.value() ? mbsf_iter.value() : "");
                    /* A file that cannot hold a certificate is refused at start, rather than showing as every HTTPS request failing its handshake. */
                    if (!ca_file.empty()) {
                        const std::string problem = caFileProblem(ca_file);
                        if (!problem.empty()) throw std::runtime_error(std::format("mbsf.tlsCaFile \"{}\" {}", ca_file, problem));
                    }
                    Curl::setCaFile(ca_file);
                } else if (mbsf_key == "unavailable") {
                    /* A name that is neither the NF nor a service of the MBSF is refused at start, rather than leaving the service in service. */
                    const std::string unavailable(mbsf_iter.value() ? mbsf_iter.value() : "");
                    const std::string problem = availability::configure(unavailable);
                    if (!problem.empty()) throw std::runtime_error(std::format("mbsf.unavailable {}", problem));
                } else if (mbsf_key == "clientCredentialsTrustAnchors") {
                    /* A file that holds no certificate is refused at start, rather than showing as every Client Credentials Assertion failing to verify. */
                    const std::string anchors_file(mbsf_iter.value() ? mbsf_iter.value() : "");
                    const std::string problem = clientcredentials::configureTrustAnchors(anchors_file);
                    if (!problem.empty()) throw std::runtime_error(std::format("mbsf.clientCredentialsTrustAnchors \"{}\" {}", anchors_file, problem));
                } else if (mbsf_key == "multiplexedServiceInfo") {
                    /* A value that is neither combine nor identical is refused at start, rather than leaving the members of a multiplex sharing in a way that was not asked for. */
                    const std::string multiplexed_service_info(mbsf_iter.value() ? mbsf_iter.value() : "");
                    const auto parsed_mode = serviceinfocombination::parseMode(multiplexed_service_info);
                    if (!parsed_mode) throw std::runtime_error(std::format("mbsf.multiplexedServiceInfo \"{}\" is neither combine nor identical", multiplexed_service_info));
                    serviceinfocombination::mode() = *parsed_mode;
                } else if (mbsf_key == "maxRequestBodySize") {
                    std::string max_request_body_size(mbsf_iter.value());
                    size_t idx = 0;
                    maxRequestBodySize = std::stoul(max_request_body_size, &idx);
                    if (idx != max_request_body_size.size()) {
                        throw std::out_of_range("Bad configuration value at mbsf.maxRequestBodySize");
                    }
                } else if (mbsf_key == "sdpBandwidthMtu") {
                    std::string sdp_bandwidth_mtu(mbsf_iter.value());
                    size_t idx = 0;
                    sdpBandwidthMtu = std::stoul(sdp_bandwidth_mtu, &idx);
                    if (idx != sdp_bandwidth_mtu.size()) {
                        throw std::out_of_range("Bad configuration value at mbsf.sdpBandwidthMtu");
                    }
                } else if (mbsf_key == "inBandMetadataOverheadPercent") {
                    std::string metadata_overhead(mbsf_iter.value());
                    size_t idx = 0;
                    inBandMetadataOverheadPercent = std::stoul(metadata_overhead, &idx);
                    if (idx != metadata_overhead.size()) {
                        throw std::out_of_range("Bad configuration value at mbsf.inBandMetadataOverheadPercent");
                    }
                } else if (mbsf_key == "mbstfStatusSubscription") {
                    const std::optional<mbstfstatussubscription::Mode> mode(mbstfstatussubscription::parseMode(std::string(mbsf_iter.value())));
                    if (!mode) throw std::out_of_range("Bad configuration value at mbsf.mbstfStatusSubscription, it is create or separate");
                    mbstfStatusSubscriptionSeparate = (*mode == mbstfstatussubscription::Mode::SEPARATE);
                } else if (mbsf_key == "nrParameters") {
                    Open5GSYamlIter nr_array(mbsf_iter);
                    do {
                        if (nr_array.type() == YAML_MAPPING_NODE) {
                            parseNrParameters(nr_array);
                        } else if (nr_array.type() == YAML_SEQUENCE_NODE) {
                            if (!nr_array.next()) break;
                            Open5GSYamlIter nr_iter(nr_array);
                            parseNrParameters(nr_iter);
                        } else if (nr_array.type() == YAML_SCALAR_NODE) {
                            break;
                        } else {
                            throw std::out_of_range("Bad configuration node at mbsf.nrParameters");
                        }
                    } while (nr_array.type() == YAML_SEQUENCE_NODE);
                } else if (mbsf_key == "intendedServiceAreas") {
                    Open5GSYamlIter isa_array(mbsf_iter);
                    do {
                        if (isa_array.type() == YAML_MAPPING_NODE) {
                            parseIntendedServiceAreas(isa_array);
                        } else if (isa_array.type() == YAML_SEQUENCE_NODE) {
                            if (!isa_array.next()) break;
                            Open5GSYamlIter isa_iter(isa_array);
                            parseIntendedServiceAreas(isa_iter);
                        } else if (isa_array.type() == YAML_SCALAR_NODE) {
                            break;
                        } else {
                            throw std::out_of_range("Bad configuration node at mbsf.intendedServiceAreas");
                        }
                    } while (isa_array.type() == YAML_SEQUENCE_NODE);
                } else if (mbsf_key == "updateResponse") {
                    const std::optional<updateresponse::Style> style(updateresponse::parseConfiguration(std::string(mbsf_iter.value())));
                    if (!style) throw std::out_of_range("Bad configuration value at mbsf.updateResponse, it is 200 or 204");
                    updateResponseStyle = *style;
                } else if (mbsf_key == "tmgiAllocation") {
                    const std::optional<tmgiallocation::Mode> mode(tmgiallocation::parseMode(std::string(mbsf_iter.value())));
                    if (!mode) throw std::out_of_range("Bad configuration value at mbsf.tmgiAllocation, it is withSession or first");
                    tmgiAllocationMode = *mode;
                } else if (mbsf_key == "mbsPolicyAuthorization" || mbsf_key == "pcfBindingLookup" || mbsf_key == "mbsContactPcfIndication") {
                    const std::string value(mbsf_iter.value());
                    if (value != "true" && value != "false") {
                        throw std::out_of_range("Bad configuration value at mbsf." + mbsf_key + ", it is true or false");
                    }
                    bool &option = (mbsf_key == "mbsPolicyAuthorization") ? mbsPolicyAuthorization :
                                   (mbsf_key == "pcfBindingLookup") ? pcfBindingLookup : mbsContactPcfIndication;
                    option = (value == "true");
                } else if (mbsf_key == "requestedDistSessState") {
                    const std::optional<requestedstate::Mode> mode(requestedstate::parseMode(std::string(mbsf_iter.value())));
                    if (!mode) throw std::out_of_range("Bad configuration value at mbsf.requestedDistSessState, it is accept or ignore");
                    requestedDistSessStateMode = *mode;
                } else if (mbsf_key == "conformanceProfiles") {
                    Open5GSYamlIter profile_iter(mbsf_iter);
                    do {
                        if (profile_iter.type() == YAML_SEQUENCE_NODE) {
                            if (!profile_iter.next()) break;
                        } else if (profile_iter.type() == YAML_MAPPING_NODE) {
                            throw std::out_of_range("Bad configuration node at mbsf.conformanceProfiles, it is a list of term identifiers");
                        }
                        const std::string given(profile_iter.value() ? profile_iter.value() : "");
                        /* A term identifier is given as the URN or the URL, or in the percent-encoded form of the profiles* parameter, and is kept as the URN or the URL. */
                        const std::optional<std::string> profile(conformanceprofile::canonical(given));
                        if (!profile) {
                            throw std::out_of_range("Bad configuration value at mbsf.conformanceProfiles, a term identifier is a URN or a URL carried as an encodedv: " + given);
                        }
                        if (conformanceprofile::isUrl(*profile) && !conformanceprofile::hasDateSpecifier(*profile)) {
                            ogs_warn("mbsf.conformanceProfiles: the URL %s has no date specifier in the form YYYY-MM", profile->c_str());
                        }
                        conformanceProfiles.push_back(*profile);
                    } while (profile_iter.type() == YAML_SEQUENCE_NODE);
                } else if (mbsf_key == "redirects") {
                    Open5GSYamlIter redirect_array(mbsf_iter);
                    do {
                        if (redirect_array.type() == YAML_MAPPING_NODE) {
                            parseRedirects(redirect_array);
                        } else if (redirect_array.type() == YAML_SEQUENCE_NODE) {
                            if (!redirect_array.next()) break;
                            Open5GSYamlIter redirect_iter(redirect_array);
                            parseRedirects(redirect_iter);
                        } else if (redirect_array.type() == YAML_SCALAR_NODE) {
                            break;
                        } else {
                            throw std::out_of_range("Bad configuration node at mbsf.redirects");
                        }
                    } while (redirect_array.type() == YAML_SEQUENCE_NODE);
                } else if (mbsf_key == "overloadControl") {
                    Open5GSYamlIter oc_iter(mbsf_iter);
                    if (oc_iter.type() != YAML_MAPPING_NODE) {
                        throw std::out_of_range("Bad configuration node at mbsf.overloadControl");
                    }
                    parse_overload_control(oc_iter);
                } else if (mbsf_key == "serverHeader") {
                    const std::optional<nfserverheader::Mode> header_mode(nfserverheader::parseMode(std::string(mbsf_iter.value())));
                    if (!header_mode) throw std::out_of_range("Bad configuration value at mbsf.serverHeader, it is nfInstanceId or extended");
                    nfserverheader::mode(*header_mode);
                } else if (mbsf_key == "unsupportedQueryParameters") {
                    const std::optional<bool> reject(admission::parseQueryParameterMode(std::string(mbsf_iter.value())));
                    if (!reject) throw std::out_of_range("Bad configuration value at mbsf.unsupportedQueryParameters, it is ignore or reject");
                    admission::controller().rejectUnsupportedQueryParameters(*reject);
                } else if (mbsf_key == "mbsSessionDnn") {
                    const std::optional<std::string> dnn(mbssessionnetwork::parseDnn(std::string(mbsf_iter.value())));
                    if (!dnn) throw std::out_of_range("Bad configuration value at mbsf.mbsSessionDnn, it is a Data Network Name");
                    mbsSessionDnn = dnn;
                } else if (mbsf_key == "mbsSessionSnssai") {
                    Open5GSYamlIter nssai_iter(mbsf_iter);
                    if (nssai_iter.type() != YAML_MAPPING_NODE) {
                        throw std::out_of_range("Bad configuration node at mbsf.mbsSessionSnssai, it has sst and optionally sd");
                    }
                    parseMbsSessionSnssai(nssai_iter);
                } else if (mbsf_key == "timeSynchronization") {
                    Open5GSYamlIter ts_iter(mbsf_iter);
                    if (ts_iter.type() != YAML_MAPPING_NODE) {
                        throw std::out_of_range("Bad configuration node at mbsf.timeSynchronization");
                    }
                    parseTimeSynchronization(ts_iter);
                } else if (mbsf_key == "allowedMulticastRange" ) {
                    allowedMulticastRange = std::string(mbsf_iter.value());
                } else if (mbsf_key == "broadcastDistribution") {
                    Open5GSYamlIter bd_array(mbsf_iter);
                    if (bd_array.type() == YAML_MAPPING_NODE) {
                        parseBroadcastDistribution(bd_array);
                    } else if (bd_array.type() == YAML_SEQUENCE_NODE) {
                        if (!bd_array.next()) break;
                        Open5GSYamlIter bd_iter(bd_array);
                        parseBroadcastDistribution(bd_iter);
                    } else if (bd_array.type() == YAML_SCALAR_NODE) {
                        break;
                    } else {
                        throw std::out_of_range("Bad configuration node at mbsf.broadcastDistribution");
                    }
                } else if (mbsf_key == "mbsUserServices" || mbsf_key == "mbsUserDataIngestSession") {
                    Open5GSYamlIter mbsUserServices_array(mbsf_iter);
                    do {
                        if (mbsUserServices_array.type() == YAML_MAPPING_NODE) {
                            parseConfiguration(mbsf_key, mbsUserServices_array);
                        } else if (mbsUserServices_array.type() == YAML_SEQUENCE_NODE) {
                            if (!mbsUserServices_array.next()) break;
                            Open5GSYamlIter mbsUserServices_iter(mbsUserServices_array);
                            parseConfiguration(mbsf_key, mbsUserServices_iter);
                        } else if (mbsUserServices_array.type() == YAML_SCALAR_NODE) {
                            break;
                        } else {
                            throw std::out_of_range(std::format("Bad configuration node at mbsf.{}", mbsf_key));
                        }

                    } while (mbsUserServices_array.type() == YAML_SEQUENCE_NODE);
                } else if (mbsf_key == "notificationListener") {
                    Open5GSYamlIter notificationListener_iter(mbsf_iter);
                    do {
                        if (notificationListener_iter.type() == YAML_MAPPING_NODE) {
                            if (parseNotificationConfig("mbsf.notificationListener", notificationListener_iter) != OGS_OK) {
                                ogs_warn("Problem in mbsf.notificationListener section of configuration");
                            }
                        } else if (notificationListener_iter.type() == YAML_SEQUENCE_NODE) {
                            if (!notificationListener_iter.next()) break;
                            Open5GSYamlIter notificationListener_array_iter(notificationListener_iter);
                            if (parseNotificationConfig("mbsf.notificationListener", notificationListener_array_iter) != OGS_OK) {
                                ogs_warn("Problem in mbsf.notificationListener section of configuration");
                            }
                        } else if (notificationListener_iter.type() == YAML_SCALAR_NODE) {
                            break;
                        } else {
                            throw std::out_of_range(std::format("Bad configuration node at mbsf.{}", mbsf_key));
                        }
                    } while (notificationListener_iter.type() == YAML_SEQUENCE_NODE);
                } else {
                    ogs_warn("Unknown key `mbsf.%s` in configuration", mbsf_key.c_str());
                }
            }
        } else if (root_key == "mbsaf") {
            Open5GSYamlIter mbsaf_iter(root_iter);
            configureMBSAF("mbsaf", mbsaf_iter);
        } else if (root_key == "mbssf") {
            MbssfService::self().configure(mbssfconfig::readNode(root_iter));
        }
    }

    checkTimeSynchronization();

    if (m_userServiceAnnChannel && m_userServAnnAddresses.empty()) {
        throw std::out_of_range("User Service Announcement configured without server addresses");
    }

    if (!m_userServAnnAddresses.empty()) {
        checkUserServAnnTls();
        startUserServAnnServers();

        if (m_userServAnnServers.empty()) {
            throw std::out_of_range("Failed to start any co-located MBS AF servers");
        }
    }

    /* The MBSSF module runs as part of the MBSF when the configuration has the mbssf root key. */
    if (MbssfService::self().configured()) MbssfService::self().start();

    return true;
}

void Context::addUserService(const std::shared_ptr<UserService> &service)
{
    std::shared_ptr<UserService> map_service(service);
    UserServices.insert(std::make_pair<std::string, std::shared_ptr<UserService> >(std::string(map_service->userServiceId()), std::move(map_service)));
}


void Context::deleteUserService(const std::string &id)
{
    auto it = UserServices.find(id);
    if (it != UserServices.end()) {
        UserServices.erase(it);
    } else {
        throw std::out_of_range("MBSF: User Service not found");
    }
}

const std::shared_ptr<UserService> &Context::findUserService(const std::string &id) const
{
    auto it = UserServices.find(id);
    if (it != UserServices.end()) {
        return it->second;
    }
    static const std::shared_ptr<UserService> null_us;
    return null_us;
}

void Context::addUserDataIngSession(const std::shared_ptr<UserDataIngSession> &session)
{
    if (!session) return;
    auto &mbs_user_data_ing_session = session->getMBSUserIngSession();
    auto &mbs_user_service_id = mbs_user_data_ing_session->getMbsUserServId();
    auto it = UserServices.find(mbs_user_service_id);
    if (it == UserServices.end()) {
        throw std::out_of_range(std::format("User Service {} not found when adding User Data Ingest Session", mbs_user_service_id));
    }
    auto &mbs_user_service = it->second;
    mbs_user_service->addUserDataIngSession(session);
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    std::remove_reference<decltype(mbs_user_service)>::type::weak_type weak_service(mbs_user_service);
    m_userDataIngSessIndex.insert(std::make_pair<decltype(m_userDataIngSessIndex)::key_type, decltype(m_userDataIngSessIndex)::mapped_type>(std::string(session->userDataIngSessionId()), std::move(weak_service)));
}


void Context::deleteUserDataIngSession(const std::string &id)
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    auto it = m_userDataIngSessIndex.find(id);
    if (it != m_userDataIngSessIndex.end()) {
        auto mbs_user_service = it->second.lock();
        if (mbs_user_service) mbs_user_service->deleteUserDataIngSession(id);
        m_userDataIngSessIndex.erase(it);
        std::lock_guard<decltype(m_userServiceAnnChannelMutex)::element_type> lock(*m_userServiceAnnChannelMutex);
        if (m_userServiceAnnChannel) m_userServiceAnnChannel->notify();
    } else {
        throw std::out_of_range("MBSF: User Ingest Session to be deleted is not found");
    }
}

std::vector<std::shared_ptr<UserDataIngSession> > Context::allUserDataIngSessions() const
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    std::vector<std::shared_ptr<UserDataIngSession> > result;
    result.reserve(m_userDataIngSessIndex.size());
    for (const auto &entry : m_userDataIngSessIndex) {
        auto mbs_user_service = entry.second.lock();
        if (!mbs_user_service) continue;
        const auto &ing_sess = mbs_user_service->findUserDataIngSession(entry.first);
        if (ing_sess) result.push_back(ing_sess);
    }
    return result;
}

const std::shared_ptr<UserDataIngSession> &Context::findUserDataIngSession(const std::string &id) const
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngSessMutex);
    auto it = m_userDataIngSessIndex.find(id);
    if (it != m_userDataIngSessIndex.end()) {
        auto mbs_user_service = it->second.lock();
        if (mbs_user_service) {
            return mbs_user_service->findUserDataIngSession(id);
        }
    }
    static const std::shared_ptr<UserDataIngSession> null_udis(nullptr);
    return null_udis;
}

void Context::addMbsSessionId(const UniqueMbsSessionId &mbs_session_id)
{
    std::lock_guard<std::recursive_mutex> lock(*m_mbsSessionIdsMutex);
    /* Once for each MBS Distribution Session that holds it: the members of a multiplex hold the same one */
    if (m_mbsSessionIds.add(mbs_session_id) > 1) {
        ogs_debug("%s is held by more than one MBS Distribution Session (a multiplex)", mbs_session_id.repr().c_str());
    }
}

void Context::addMbsSessionId(bool request_tmgi, const std::shared_ptr<MbsSessionId> &mbs_session_id,
                              const std::shared_ptr<MbsServiceArea> &mbs_svc_area,
                              const std::shared_ptr<ExternalMbsServiceArea> &ext_mbs_svc_area)
{
    addMbsSessionId(UniqueMbsSessionId(request_tmgi, mbs_session_id, mbs_svc_area, ext_mbs_svc_area));
}

void Context::deleteMbsSessionId(const UniqueMbsSessionId &mbs_session_id)
{
    std::lock_guard<std::recursive_mutex> lock(*m_mbsSessionIdsMutex);
    if (!m_mbsSessionIds.remove(mbs_session_id)) {
        ogs_warn("Attempt to delete non-existant %s from context", mbs_session_id.repr().c_str());
    }
}

void Context::deleteMbsSessionId(bool request_tmgi, const std::shared_ptr<MbsSessionId> &mbs_session_id,
                                 const std::shared_ptr<MbsServiceArea> &mbs_svc_area,
                                 const std::shared_ptr<ExternalMbsServiceArea> &ext_mbs_svc_area)
{
    deleteMbsSessionId(UniqueMbsSessionId(request_tmgi, mbs_session_id, mbs_svc_area, ext_mbs_svc_area));
}

bool Context::haveMbsSessionId(const UniqueMbsSessionId &mbs_session_id) const
{
    std::lock_guard<std::recursive_mutex> lock(*m_mbsSessionIdsMutex);
    return m_mbsSessionIds.contains(mbs_session_id);
}

RefCountedSet<UniqueMbsSessionId> Context::mbsSessionIds() const
{
    std::lock_guard<std::recursive_mutex> lock(*m_mbsSessionIdsMutex);
    return m_mbsSessionIds;
}

bool Context::haveMbsSessionId(bool request_tmgi, const std::shared_ptr<MbsSessionId> &mbs_session_id,
                               const std::shared_ptr<MbsServiceArea> &mbs_svc_area,
                               const std::shared_ptr<ExternalMbsServiceArea> &ext_mbs_svc_area) const
{
    return haveMbsSessionId(UniqueMbsSessionId(request_tmgi, mbs_session_id, mbs_svc_area, ext_mbs_svc_area));
}

void Context::parseCacheControl(Open5GSYamlIter &iter) {
    /* The resources whose own max-age the configuration did not give take the default one, so that
       setting defaultMaxAge alone sets them all. A value that is not a whole number of seconds from 0 to
       2147483647 (see discovery::parseMaxAgeSeconds()) is reported and treated as not given: the resource then
       takes defaultMaxAge, and defaultMaxAge itself keeps the built-in value. */
    bool user_service_set = false, ingest_session_set = false, user_service_description_set = false;
    while (iter.next()) {
        std::string cc_key(iter.key());
        std::string cc_val(iter.value());
        unsigned int *target = nullptr;
        bool *set_flag = nullptr;
        if (cc_key == "defaultMaxAge") {
            target = &cacheControl.defaultMaxAge;
        } else if (cc_key == "mbsUserServiceMaxAge") {
            target = &cacheControl.MBSUserServiceMaxAge;
            set_flag = &user_service_set;
        } else if (cc_key == "mbsUserDataIngestSessionMaxAge") {
            target = &cacheControl.MBSUserDataIngestSessionMaxAge;
            set_flag = &ingest_session_set;
        } else if (cc_key == "userServiceDescriptionMaxAge") {
            target = &cacheControl.UserServiceDescriptionMaxAge;
            set_flag = &user_service_description_set;
        } else {
            continue;
        }
        if (discovery::parseMaxAgeSeconds(cc_val, *target)) {
            if (set_flag) *set_flag = true;
        } else {
            ogs_error("Cache control value for %s of \"%s\" is not a whole number of seconds from 0 to 2147483647; treated as not given.",
                      cc_key.c_str(), cc_val.c_str());
        }
    }
    if (!user_service_set) cacheControl.MBSUserServiceMaxAge = cacheControl.defaultMaxAge;
    if (!ingest_session_set) cacheControl.MBSUserDataIngestSessionMaxAge = cacheControl.defaultMaxAge;
    if (!user_service_description_set) cacheControl.UserServiceDescriptionMaxAge = cacheControl.defaultMaxAge;
}

void Context::parseObjectRepairParameters(Open5GSYamlIter &iter) {
    while (iter.next()) {
        std::string orp_key(iter.key());
        std::string orp_val(iter.value());
        try {
            if (orp_key == "offsetTime") {
                objectRepairParameters.backOffParametersOffsetTime = std::stoi(orp_val);
            } else if (orp_key == "randomTimePeriod") {
                objectRepairParameters.backOffParametersRandomTimePeriod = std::stoi(orp_val);
            } else if (orp_key == "inSessionOffsetTime") {
                objectRepairParameters.inSessionOffsetTime = std::stoi(orp_val);
            } else if (orp_key == "inSessionRandomTimePeriod") {
                objectRepairParameters.inSessionRandomTimePeriod = std::stoi(orp_val);
            } else if (orp_key == "inSessionRepairLimitPercentage") {
                /* TS 26.517 V19.3.0 clause 5.2.8: a percentage of the last 100 objects, 100.0 when it is not given */
                size_t used = 0;
                const double percentage = std::stod(orp_val, &used);
                if (used == orp_val.size() && percentage >= 0.0 && percentage <= 100.0) {
                    objectRepairParameters.inSessionRepairLimitPercentage = percentage;
                } else {
                    ogs_error("mbsf.objectRepairParameters.inSessionRepairLimitPercentage of \"%s\" is not a percentage from 0 to 100; treated as not given.", orp_val.c_str());
                }
            }
        } catch (std::out_of_range &ex) {
            ogs_error("Cache control value for %s of \"%s\" is too big for integer storage.", orp_key.c_str(), orp_val.c_str());
        } catch (std::invalid_argument &ex) {
            ogs_error("Cache control value for %s of \"%s\" is not understood as an integer.", orp_key.c_str(), orp_val.c_str());
        }

        if (orp_key == "objectRepairBaseLocator") {
                objectRepairParameters.objectRepairBaseLocator = std::string(orp_val);
            }
        if (orp_key == "mbsAsIngestBaseUrl") {
            /* The MBS AS to push to is not further defined by the specifications (MBS-9), so the operator names it.
               Basis: 3GPP TS 26.502 V19.6.0, clause 4.3.4. */
            if (objrepairingest::validBaseUrl(orp_val)) {
                objectRepairParameters.mbsAsIngestBaseUrl = orp_val;
            } else {
                ogs_error("mbsf.objectRepairParameters.mbsAsIngestBaseUrl of \"%s\" is not an absolute http or https URL without a query or a fragment; treated as not given.", orp_val.c_str());
            }
        }
        if (orp_key == "hostedBy") {
            /* "mbstf": the repair base locator is the address of the MBS AS co-located with the MBSTF (TS 26.502 V19.5.0 clause 4.3.4), under which each
               session's objects are found by the session's identifier in the MBSTF. Absent: any other MBS AS, as before. */
            if (orp_val == "mbstf") {
                objectRepairParameters.hostedByMbstf = true;
            } else {
                ogs_error("mbsf.objectRepairParameters.hostedBy of \"%s\" is not understood (only \"mbstf\" is); treated as not given.", orp_val.c_str());
            }
        }

    }
}

void Context::parseBroadcastDistribution(Open5GSYamlIter &iter) {
    while (iter.next()) {
        std::string bd_key(iter.key());
        if (bd_key == "sourceAddress") {
            broadcastDistribution.sourceAddress = std::string(iter.value());
        } else if (bd_key == "destinationAddress") {
            broadcastDistribution.destinationAddress = std::string(iter.value());
        }
    }
}

void Context::parseNrParameters(Open5GSYamlIter &iter) {
    NrFrequency entry;
    bool have_band = false, have_arfcn = false;
    auto to_int = [](const std::string &key, const std::string &val) {
        size_t idx = 0;
        unsigned long v = std::stoul(val, &idx);
        if (idx != val.size() || v > static_cast<unsigned long>(INT32_MAX)) {
            throw std::out_of_range(std::format("Bad configuration value at mbsf.nrParameters.{}", key));
        }
        return static_cast<int32_t>(v);
    };
    while (iter.next()) {
        std::string key(iter.key());
        std::string val(iter.value());
        if (key == "mbsFSAId") {
            entry.mbsFSAId = val;
        } else if (key == "freqBandIndicator") {
            entry.freqBandIndicator = to_int(key, val);
            have_band = true;
        } else if (key == "aRFCNValue") {
            entry.aRFCNValue = to_int(key, val);
            have_arfcn = true;
        } else {
            ogs_warn("Unknown key `mbsf.nrParameters.%s` in configuration", key.c_str());
        }
    }
    if (!have_band || !have_arfcn) {
        throw std::out_of_range("mbsf.nrParameters entries need both freqBandIndicator and aRFCNValue");
    }
    m_nrFrequencies.push_back(entry);
}

void Context::parseIntendedServiceAreas(Open5GSYamlIter &iter) {
    std::optional<std::string> mbs_fsa_id, polygon, circle;
    while (iter.next()) {
        std::string key(iter.key());
        std::string val(iter.value());
        if (key == "mbsFSAId") {
            mbs_fsa_id = val;
        } else if (key == "polygon") {
            polygon = val;
        } else if (key == "circle") {
            circle = val;
        } else {
            ogs_warn("Unknown key `mbsf.intendedServiceAreas.%s` in configuration", key.c_str());
        }
    }
    if (polygon.has_value() == circle.has_value()) {
        throw std::out_of_range("mbsf.intendedServiceAreas entries need exactly one of polygon and circle");
    }
    m_intendedServiceAreas.push_back(polygon ? intendedservicearea::parsePolygon(mbs_fsa_id, *polygon)
                                             : intendedservicearea::parseCircle(mbs_fsa_id, *circle));
}

void Context::parseRedirects(Open5GSYamlIter &iter) {
    redirect::Entry entry;
    bool have_api_root = false;
    std::optional<std::string> nf_instance_id, nf_service_instance_id;
    while (iter.next()) {
        std::string key(iter.key());
        std::string val(iter.value());
        if (key == "apiRoot") {
            while (!val.empty() && val.back() == '/') val.pop_back();
            if (!redirect::validApiRoot(val)) throw std::out_of_range("Bad configuration value at mbsf.redirects.apiRoot, it is an http or https URI with no path to a resource");
            entry.apiRoot = val;
            have_api_root = true;
        } else if (key == "status") {
            size_t idx = 0;
            const int status = std::stoi(val, &idx);
            if (idx != val.size() || !redirect::validStatus(status)) throw std::out_of_range("Bad configuration value at mbsf.redirects.status, it is 307 or 308");
            entry.status = status;
        } else if (key == "nfInstanceId") {
            nf_instance_id = val;
        } else if (key == "nfServiceInstanceId") {
            nf_service_instance_id = val;
        } else if (key == "method") {
            entry.method = val;
        } else if (key == "path") {
            if (!val.empty() && val[0] != '/') throw std::out_of_range("Bad configuration value at mbsf.redirects.path, it starts with a slash");
            while (val.size() > 1 && val.back() == '/') val.pop_back();
            entry.pathPrefix = val == "/" ? std::string() : val;
        } else if (key == "notification") {
            const std::optional<bool> flag(redirect::parseNotificationFlag(val));
            if (!flag) throw std::out_of_range("Bad configuration value at mbsf.redirects.notification, it is true or false");
            entry.notification = *flag;
        } else {
            ogs_warn("Unknown key `mbsf.redirects.%s` in configuration", key.c_str());
        }
    }
    if (!have_api_root) throw std::out_of_range("mbsf.redirects entries need an apiRoot");
    /* The redirection says which NF it goes to, in the 3gpp-Sbi-Target-Nf-Id header.
       Basis: 3GPP TS 29.500 V19.7.1, clause 6.10.9.1. */
    entry.target = redirect::requiredTarget(nf_instance_id, nf_service_instance_id);
    m_redirects.push_back(entry);
}

/* The limits of mbsf.overloadControl, none of which is set unless the configuration sets it. Each is a whole number of one or more. */
static void parse_overload_control(Open5GSYamlIter &iter)
{
    admission::Limits limits;
    while (iter.next()) {
        const std::string key(iter.key());
        const std::string value(iter.value());
        const std::optional<unsigned> number(admission::parseLimit(value));
        if (!number) throw std::out_of_range("Bad configuration value at mbsf.overloadControl." + key + ", it is a whole number of one or more");
        if (key == "maxRequestRate") limits.requestRate = *number;
        else if (key == "maxServiceRequestRate") limits.serviceRequestRate = *number;
        else if (key == "maxResources") limits.resources = *number;
        else if (key == "maxUserServices") limits.userServices = *number;
        else if (key == "maxIngestSessions") limits.ingestSessions = *number;
        else if (key == "maxStatusSubscriptions") limits.statusSubscriptions = *number;
        else if (key == "retryAfter") limits.retryAfter = *number;
        else ogs_warn("Unknown key `mbsf.overloadControl.%s` in configuration", key.c_str());
    }
    admission::controller().configure(limits);
}

void Context::parseMbsSessionSnssai(Open5GSYamlIter &iter) {
    std::string sst, sd;
    while (iter.next()) {
        const std::string key(iter.key());
        if (key == "sst") {
            sst = iter.value();
        } else if (key == "sd") {
            sd = iter.value();
        } else {
            ogs_warn("Unknown key `mbsf.mbsSessionSnssai.%s` in configuration", key.c_str());
        }
    }
    const std::optional<mbssessionnetwork::Snssai> snssai(mbssessionnetwork::parseSnssai(sst, sd));
    if (!snssai) throw std::out_of_range("Bad configuration value at mbsf.mbsSessionSnssai, sst is 0 to 255 and sd six hexadecimal digits");
    mbsSessionSnssai = snssai;
}

void Context::parseTimeSynchronization(Open5GSYamlIter &iter) {
    timesync::Parameters parameters;
    while (iter.next()) {
        std::string key(iter.key());
        if (key == "ranTimeTransmitted") {
            std::string val(iter.value());
            if (val != "true" && val != "false") {
                throw std::out_of_range("Bad configuration value at mbsf.timeSynchronization.ranTimeTransmitted");
            }
            parameters.ranTimeTransmitted = (val == "true");
        } else if (key == "timeServiceEndpoints") {
            Open5GSYamlIter ep_array(iter);
            do {
                if (ep_array.type() == YAML_MAPPING_NODE) {
                    parseTimeServiceEndpoint(ep_array, parameters);
                } else if (ep_array.type() == YAML_SEQUENCE_NODE) {
                    if (!ep_array.next()) break;
                    Open5GSYamlIter ep_iter(ep_array);
                    parseTimeServiceEndpoint(ep_iter, parameters);
                } else if (ep_array.type() == YAML_SCALAR_NODE) {
                    break;
                } else {
                    throw std::out_of_range("Bad configuration node at mbsf.timeSynchronization.timeServiceEndpoints");
                }
            } while (ep_array.type() == YAML_SEQUENCE_NODE);
        } else {
            ogs_warn("Unknown key `mbsf.timeSynchronization.%s` in configuration", key.c_str());
        }
    }
    /* What the clause requires of an announcement is checked when the configuration is read, so that the MBSF is not started to announce what a client
       cannot use.
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.11. */
    if (auto problem = timesync::violation(parameters, true)) {
        throw std::out_of_range("Bad configuration at mbsf.timeSynchronization: " + *problem);
    }
    m_timeSynchronization = std::move(parameters);
}

void Context::checkTimeSynchronization() const {
    /* The endpoints are judged on what is announced, which may default to the MBS AS time service, so once the whole configuration is read.
       Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.11. */
    const auto parameters = timesync::announced(m_timeSynchronization, mbsAsTimeService());
    if (!parameters) return;
    if (auto problem = timesync::violation(*parameters)) {
        throw std::out_of_range("Bad configuration at mbsf.timeSynchronization: " + *problem);
    }
}

std::optional<timesync::Endpoint> Context::mbsAsTimeService() const {
    return timesync::mbsAsTimeService(objectRepairParameters.hostedByMbstf, objectRepairParameters.objectRepairBaseLocator);
}

void Context::parseTimeServiceEndpoint(Open5GSYamlIter &iter, timesync::Parameters &parameters) {
    timesync::Endpoint endpoint;
    while (iter.next()) {
        std::string key(iter.key());
        std::string val(iter.value());
        if (key == "protocolScheme") {
            endpoint.protocolScheme = val;
        } else if (key == "endpoint") {
            endpoint.endpoint = val;
        } else if (key == "accuracy") {
            size_t idx = 0;
            unsigned long v = std::stoul(val, &idx);
            if (idx != val.size() || v > static_cast<unsigned long>(INT32_MAX)) {
                throw std::out_of_range("Bad configuration value at mbsf.timeSynchronization.timeServiceEndpoints.accuracy");
            }
            endpoint.accuracy = static_cast<int32_t>(v);
        } else {
            ogs_warn("Unknown key `mbsf.timeSynchronization.timeServiceEndpoints.%s` in configuration", key.c_str());
        }
    }
    parameters.timeServiceEndpoints.push_back(std::move(endpoint));
}

std::shared_ptr<reftools::mbsf::TimeSynchronizationParameters> Context::timeSynchronizationParameters() const {
    const auto parameters = timesync::announced(m_timeSynchronization, mbsAsTimeService());
    if (!parameters) return nullptr;
    return timesync::model(*parameters);
}

std::vector<Context::NrFrequency> Context::nrFrequenciesFor(const std::optional<std::string> &mbs_fsa_id) const {
    std::vector<NrFrequency> found;
    if (mbs_fsa_id) {
        for (const auto &e : m_nrFrequencies) {
            if (e.mbsFSAId && *e.mbsFSAId == *mbs_fsa_id) found.push_back(e);
        }
    }
    if (found.empty()) {
        for (const auto &e : m_nrFrequencies) {
            if (!e.mbsFSAId) found.push_back(e);
        }
    }
    return found;
}

void Context::parseUserServiceAnnouncement(const std::string &pc_key, Open5GSYamlIter &iter) {
    bool has_doc_root = false;
    while (iter.next()) {
        std::string usac_key(iter.key());
        auto conf_key = std::format("mbsf.{}.{}", pc_key, usac_key);
        try {
            if (usac_key == "announcementRepetitionTime") {
                userServiceAnnouncement.announcementRepetitionTime = std::stoi(iter.value());
            } else if (usac_key == "keepUpdatedInterval") {
                userServiceAnnouncement.keepUpdatedInterval = std::stoi(iter.value());
            } else if (usac_key == "ssmPort") {
                userServiceAnnouncement.ssmPort = std::stol(iter.value());
            }

        } catch (std::out_of_range &ex) {
            ogs_error("Cache control value for %s of \"%s\" is too big for integer storage.", conf_key.c_str(), iter.value());
        } catch (std::invalid_argument &ex) {
            ogs_error("Cache control value for %s of \"%s\" is not understood as an integer.", conf_key.c_str(), iter.value());
        }

        if (usac_key == "mbr") {
            if(!validate_mbr(iter.value())) {
                throw std::invalid_argument(std::format("MBSF: Invalid MBR value \"{}\" in {}", iter.value(), conf_key));
            }
            userServiceAnnouncement.mbr = std::string(iter.value());
        } else if (usac_key == "ssmSourceAddress") {
            userServiceAnnouncement.ssmSourceAddress = std::string(iter.value());
        } else if (usac_key == "ssmDestinationAddress") {
            userServiceAnnouncement.ssmDestinationAddress = std::string(iter.value());
        } else if (usac_key == "docRoot") {
            has_doc_root = true;
            userServiceAnnouncement.docRoot = std::string(iter.value());
        }
    }
    if (has_doc_root) {
        clear_directory(userServiceAnnouncement.docRoot);
    } else {
        throw std::runtime_error(std::format("MBSF: docRoot missing in mbsf.{} configuration", pc_key));
    }
}

void Context::configureMBSAF(const std::string &pc_key, Open5GSYamlIter &iter)
{
    while (iter.next()) {
        std::string mbsaf_key(iter.key());
        auto conf_key = std::format("{}.{}", pc_key, mbsaf_key);
        if (mbsaf_key == "server") {
            Open5GSYamlIter server_iter(iter);
            do {
                if (server_iter.type() == YAML_MAPPING_NODE) {
                    parseUserServAnnSvrConfiguration(conf_key, server_iter);
                } else if (server_iter.type() == YAML_SEQUENCE_NODE) {
                    if (!server_iter.next()) break;
                    Open5GSYamlIter user_serv_announce_seq_iter(server_iter);
                    parseUserServAnnSvrConfiguration(conf_key, user_serv_announce_seq_iter);
                } else if (server_iter.type() == YAML_SCALAR_NODE) {
                    break;
                } else {
                    throw std::out_of_range(std::format("Bad configuration node at {}", conf_key));
                }
            } while (server_iter.type() == YAML_SEQUENCE_NODE);
        } else {
            ogs_warn("Unknown configuration key %s", conf_key.c_str());
        }
    }
}

void Context::addUserDataIngStatSubsc(const std::shared_ptr<UserDataIngStatSubsc> &subsc)
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngStatSubscMutex);
    std::shared_ptr<UserDataIngStatSubsc> map_subsc(subsc);
    m_userDataIngStatSubscs.insert(std::make_pair<std::string, std::shared_ptr<UserDataIngStatSubsc> >(std::string(map_subsc->subscriptionId()), std::move(map_subsc)));
}

void Context::deleteUserDataIngStatSubsc(const std::string &id)
{
    std::lock_guard<std::recursive_mutex> lock(*m_userDataIngStatSubscMutex);
    auto it = m_userDataIngStatSubscs.find(id);
    if (it != m_userDataIngStatSubscs.end()) {
        m_userDataIngStatSubscs.erase(it);
    } else {
        throw std::out_of_range("MBSF: User Ingest Stat Subsc to be deleted is not found");
    }
}

void Context::parseConfiguration(const std::string &pc_key, Open5GSYamlIter &iter)   {
     ogs_list_t list, list6;
     ogs_socknode_t *node = NULL, *node6 = NULL;
     int rv;
     int i, family = AF_UNSPEC;
     int num = 0;
     const char *hostname[OGS_MAX_NUM_OF_HOSTNAME];
     int num_of_advertise = 0;
     const char *advertise[OGS_MAX_NUM_OF_HOSTNAME];
     uint16_t port = 0;
     const char *dev = NULL;
     ogs_sockaddr_t *addr = NULL;
     ogs_sockopt_t option;
     bool is_option = false;

     while (iter.next()) {
         std::string sbi_key(iter.key());
         if (sbi_key == "family") {
             const char *v = iter.value();
             if (v) family = atoi(v);
             if (family != AF_UNSPEC && family != AF_INET && family != AF_INET6) {
                 ogs_warn("Ignore family(%d) : ""AF_UNSPEC(%d), " "AF_INET(%d), AF_INET6(%d) ", family, AF_UNSPEC, AF_INET, AF_INET6);
                 family = AF_UNSPEC;
             }
         } else if ((sbi_key == "addr") || (sbi_key == "name")) {
             Open5GSYamlIter hostname_iter(iter);
             ogs_assert(hostname_iter.type() != YAML_MAPPING_NODE);
             do {
                    if (hostname_iter.type() == YAML_SEQUENCE_NODE) {
                        if (!hostname_iter.next()) break;
                    }
                    ogs_assert(num < OGS_MAX_NUM_OF_HOSTNAME);
                    hostname[num++] = hostname_iter.value();
                } while (hostname_iter.type() == YAML_SEQUENCE_NODE);
         } else if (sbi_key == "advertise") {
             Open5GSYamlIter advertise_iter(iter);
             ogs_assert(advertise_iter.type() != YAML_MAPPING_NODE);
             do {
                    if (advertise_iter.type() == YAML_SEQUENCE_NODE) {
                        if (!advertise_iter.next()) break;
                    }
                   ogs_assert(num_of_advertise < OGS_MAX_NUM_OF_HOSTNAME);
                   advertise[num_of_advertise++] = advertise_iter.value();
                } while (advertise_iter.type() == YAML_SEQUENCE_NODE);
        } else if (sbi_key == "port") {
             const char *v = iter.value();
             if (v) port = atoi(v);
        } else if (sbi_key == "dev") {
             dev = iter.value();
        } else if (sbi_key == "option") {
             is_option = true;
        } else if (sbi_key == "tls") {
            Open5GSYamlIter tls_iter(iter);
            while (tls_iter.next()) {
              std::string tls_key(tls_iter.key());
              if (tls_key == "key") {
                   //key = tls_iter.value();
               } else if (tls_key == "pem") {
                   //pem = tls_iter.value();
               } else
                   ogs_warn("unknown key `%s`", tls_key.c_str());
            }
        } else
            ogs_warn("unknown key `%s`", sbi_key.c_str());

    }
    if (port == 0){
        ogs_warn("Specify the [%s] port, otherwise a random port will be used", pc_key.c_str());
    }

    addr = NULL;
    for (i = 0; i < num; i++) {
        rv = ogs_addaddrinfo(&addr, family, hostname[i], port, 0);
        ogs_assert(rv == OGS_OK);
    }

    ogs_list_init(&list);
    ogs_list_init(&list6);

    if (addr) {
        if (ogs_global_conf()->parameter.no_ipv4 == 0)
            ogs_socknode_add(&list, AF_INET, addr, NULL);
        if (ogs_global_conf()->parameter.no_ipv6 == 0)
            ogs_socknode_add(&list6, AF_INET6, addr, NULL);
        ogs_freeaddrinfo(addr);
    }

    if (dev) {
        rv = ogs_socknode_probe(ogs_global_conf()->parameter.no_ipv4 ? NULL : &list,
                                ogs_global_conf()->parameter.no_ipv6 ? NULL : &list6,
                                dev, port, NULL);
        ogs_assert(rv == OGS_OK);
    }

    addr = NULL;
    for (i = 0; i < num_of_advertise; i++) {
        rv = ogs_addaddrinfo(&addr, family, advertise[i], port, 0);
        ogs_assert(rv == OGS_OK);
    }
    ogs_list_for_each(&list, node) {
        if (node) {
            std::shared_ptr<Open5GSSBIServer> new_server = findServerForAddr(node);

            if (!new_server) {
                new_server.reset(new Open5GSSBIServer(node, is_option ? &option : nullptr));
                new_server->ogsSBIServerAdvertise(addr);
            }

            if (pc_key == "mbsUserServices") {
                servers[MBS_USER_SERVICES].push_back(new_server);
            } else if (pc_key == "mbsUserDataIngestSession") {
                servers[MBS_USER_DATA_INGEST_SESSION].push_back(new_server);
            }
        }
    }
    ogs_list_for_each(&list6, node6) {
        if (node6) {
            std::shared_ptr<Open5GSSBIServer> new_server = findServerForAddr(node6);

            if (!new_server) {
                new_server.reset(new Open5GSSBIServer(node6, is_option ? &option : nullptr));
                new_server->ogsSBIServerAdvertise(addr);
            }

            if (pc_key == "mbsUserServices") {
                servers[MBS_USER_SERVICES].push_back(new_server);
            } else if (pc_key == "mbsUserDataIngestSession") {
                servers[MBS_USER_DATA_INGEST_SESSION].push_back(new_server);
            }
        }
    }
    if (addr) ogs_freeaddrinfo(addr);
    ogs_socknode_remove_all(&list);
    ogs_socknode_remove_all(&list6);
}

void Context::parseUserServAnnSvrConfiguration(const std::string &pc_key, Open5GSYamlIter &iter) {
    in_port_t port = 0;
    const char *addr = nullptr;
    std::optional<std::string> advertise;
    std::optional<HTTPServer::TlsConfig> tls;

    while (iter.next()) {
        std::string sbi_key(iter.key());
        if (sbi_key == "addr") {
            addr = iter.value();;
        } else if (sbi_key == "port") {
            const char *v = iter.value();
            if (v) port = atoi(v);
        } else if (sbi_key == "advertise") {
            /* The host name that the announced URLs of this server carry in place of its address. With TLS it has to be a name that
               the certificate carries, since the clients check it. */
            if (iter.value()) advertise = std::string(iter.value());
        } else if (sbi_key == "tls") {
            /* A tls block selects HTTPS, and only HTTPS, for this server. One that lacks a file is kept as it is: the server then
               refuses to start and names the file, rather than serving cleartext where TLS was asked for. */
            Open5GSYamlIter tls_iter(iter);
            HTTPServer::TlsConfig config;
            while (tls_iter.next()) {
                std::string tls_key(tls_iter.key());
                if (tls_key == "pem") {
                    if (tls_iter.value()) config.certificateFile = tls_iter.value();
                } else if (tls_key == "key") {
                    if (tls_iter.value()) config.privateKeyFile = tls_iter.value();
                } else if (tls_key == "password") {
                    if (tls_iter.value()) config.privateKeyPassword = std::string(tls_iter.value());
                } else {
                    ogs_warn("unknown key `%s`", tls_key.c_str());
                }
            }
            tls = config;
        } else {
            ogs_warn("unknown key `%s`", sbi_key.c_str());
        }
    }
    if (port == 0){
        ogs_warn("Specify the [%s] port, otherwise a random port will be used", pc_key.c_str());
    }

    auto addresses = get_sock_addrs(AF_UNSPEC, addr, port);
    m_userServAnnAddresses.insert(addresses.begin(), addresses.end());
    for (const auto &address : addresses) {
        if (tls) m_userServAnnTls.insert_or_assign(address, *tls);
        if (advertise) m_userServAnnAdvertise.insert_or_assign(address, *advertise);
    }
}

/* The Server response header of the co-located server.
 *
 * TS 26.517 V19.2.0 clause 8.2.3.3.1 puts the host name after a single hyphen in the product identifier and the release
 * number as its version; clause 8.2.3.3.4 names the MBS AF "MBSAF" and clause 8.2.3.3.2 the MBSF at MBS-1 "MBSF". The
 * host name is read once, when the first header is built.
 */
static std::string userServAnnServerHeader(const std::string &type)
{
    static const std::string host_name = []() {
        std::string name = serverident::localHostName();
        if (name.empty()) ogs_warn("The host name of this machine cannot be read, the Server header of the co-located server carries none");
        return name;
    }();
    return serverident::headerValue(type, host_name,
            std::format("{}; {}", HTTPServer::httpLibraryVersion(), HTTPServer::httpLibraryVersionComment()));
}

void Context::checkUserServAnnTls() const
{
    /* TS 26.517 V19.3.0 clause 8.2.1.1: "TLS [24] shall be supported on these interfaces"; the clause says nothing of how a server behaves when its TLS settings cannot be
       used. That the MBSF does not start is this implementation's choice, the same as for mbsf.tlsCaFile and as the MBSTF makes for its servers. */
    for (const auto &[address, tls] : m_userServAnnTls) {
        std::string error, warning;
        if (!checkTlsFiles(tls, error, warning)) throw std::runtime_error(std::format("mbsaf.server {} tls: {}", address, error));
        if (!warning.empty()) ogs_warn("mbsaf.server %s tls: %s", std::format("{}", address).c_str(), warning.c_str());
    }
}

void Context::startUserServAnnServers() {
    createUserServAnnRequestHandler();
    if (m_userServAnnRequestHandler) {
        for (const auto &sa : m_userServAnnAddresses) {
            // new address so create new server
            const auto tls = m_userServAnnTls.find(sa);
            std::string error;
            std::shared_ptr<HTTPServer> server = startUserServAnnServer(
                    sa, m_userServAnnRequestHandler,
                    tls != m_userServAnnTls.end() ? std::optional<HTTPServer::TlsConfig>(tls->second) : std::nullopt, error);
            if (!server) {
                /* Never cleartext instead: the address stays unserved, and the announced URLs follow the servers that do run. */
                ogs_error("%s", std::format("Co-located MBS AF at {} is not running: {}", sa, error).c_str());
                continue;
            }
            m_userServAnnServers.emplace_back(server);
            server->serverName(userServAnnServerHeader("MBSAF"));
            ogs_debug("%s", std::format("Co-located MBS AF running at {} ({})", server->listenAddress(), server->tlsEnabled() ? "HTTPS" : "HTTP").c_str());
        }
    }
}

void Context::createUserServAnnRequestHandler()
{
    if (m_userServAnnRequestHandler) return;
    const std::string path = userServiceAnnDocRoot();
    try {
        if (!std::filesystem::exists(path)) std::filesystem::create_directories(path);
        std::shared_ptr<AnnouncementBundleIndexHandler> announce_index{new AnnouncementBundleIndexHandler};
        std::shared_ptr<DocrootHTTPRequestHandler> docroot_handler{new DocrootHTTPRequestHandler(path, std::static_pointer_cast<DocrootHTTPRequestHandler::IndexHandler>(announce_index))};
        docroot_handler->addMimeType("sdp", "application/sdp");
        // TS 26.517 V18.6.0 cl.9.2.2: the standard MBS-5 User Service Description retrieval API,
        // base path "{apiRoot}/3gpp-mbs-user-service-discovery/{apiVersion}/" -- served from this
        // same co-located MBS AF server, alongside the pre-existing private docroot path above
        // (left untouched; what else may depend on it has not been established).
        auto discovery_handler = std::shared_ptr<UserServiceDiscoveryHandler>(new UserServiceDiscoveryHandler);
        auto handler = std::shared_ptr<PathDelegatorHTTPRequestHandler>(new PathDelegatorHTTPRequestHandler({
            /* The object locator the MBSTF pulls (MBS-11): the server's own name, MBSAF. */
            {bundleurl::objectLocatorPath(), std::shared_ptr<HTTPRequestHandler>(new AnnouncementBundleRequestHandler(docroot_handler, announce_index))},
            /* The same bundle at MBS-1, the URL passed back to the MBS Application Provider: it names itself MBSF
               (TS 26.517 V19.2.0 clause 8.2.3.3.2). */
            {bundleurl::mbs1Path(), std::shared_ptr<HTTPRequestHandler>(new serverident::ServerIdentifyingRequestHandler(
                    std::shared_ptr<HTTPRequestHandler>(new AnnouncementBundleRequestHandler(docroot_handler, announce_index)),
                    userServAnnServerHeader("MBSF")))},
            {"/3gpp-mbs-user-service-discovery/v1/", std::static_pointer_cast<HTTPRequestHandler>(discovery_handler)}
        }));
        m_userServAnnRequestHandler = std::static_pointer_cast<HTTPRequestHandler>(handler);
    } catch (std::error_condition &ex) {
        ogs_warn("%s", std::format("Failed to initialise co-located MBS AF for path {}: {}", path, ex.message()).c_str());
        m_userServAnnRequestHandler.reset();
    } catch (std::filesystem::filesystem_error &ex) {
        ogs_warn("%s", std::format("Unable to create User Service Announcement bundles path {}: {}", path, ex.what()).c_str());
        m_userServAnnRequestHandler.reset();
    }
}

std::vector <std::shared_ptr<Open5GSSockAddr> > Context::MBSFUserServicesAddresses()
{
    std::vector<std::shared_ptr<Open5GSSockAddr> > sockAddrs;
    std::vector<std::shared_ptr<Open5GSSBIServer>> srvs = servers[MBS_USER_SERVICES];
    if (!srvs.empty()) {
        for (const auto &srv: srvs) {
            sockAddrs.emplace_back(new Open5GSSockAddr(srv->ogsSBIServer()->node.addr));
        }
    } else {
        ogs_warn("No MBS User Services API servers configured");
    }
    return sockAddrs;
}

std::vector <std::shared_ptr<Open5GSSockAddr> > Context::MBSFUserDataIngestSessionAddresses()
{
    std::vector<std::shared_ptr<Open5GSSockAddr> > sockAddrs;
    std::vector<std::shared_ptr<Open5GSSBIServer>> srvs = servers[MBS_USER_DATA_INGEST_SESSION];
    if (!srvs.empty()) {
        for (const auto &srv: srvs) {
            sockAddrs.emplace_back(new Open5GSSockAddr(srv->ogsSBIServer()->node.addr));
        }
    } else {
        ogs_warn("No MBS User Data Ingest Session API servers configured");
    }
    return sockAddrs;
}


int Context::parseNotificationConfig(const std::string &pc_key, Open5GSYamlIter &iter) {
    const char *addr = nullptr;
    uint16_t port = 0;

    // Iterate through the keys inside the current block (e.g., address, port)
    while (iter.next()) {
        std::string key(iter.key());

        if (key == "addr") {
            addr = iter.value();
        } else if (key == "port") {
            const char *v = iter.value();
            if (v) {
                char *end_ptr = nullptr;
                unsigned long num = strtoul(v, &end_ptr, 0);

                if (!end_ptr || *end_ptr || num >= 65536) {
                    ogs_error("Notification port (%s) must be 0-65535", v);
                    return OGS_ERROR;
                } else {
                    port = (uint16_t)num;
                }
            }
        } else {
            ogs_warn("Unknown key `%s.%s`", pc_key.c_str(), key.c_str());
        }
    }

    // Process the collected configuration
    if (addr) {
        /* Resolve hostname/IP and fill notification_bind_address */
        if (ogs_getaddrinfo(&notificationBindAddress, AF_UNSPEC, addr, port,
                            AI_V4MAPPED | AI_ADDRCONFIG | AI_PASSIVE) != OGS_OK) {
            ogs_error("[%s.address] Could not get address info for %s", pc_key.c_str(), addr);
            return OGS_ERROR;
        }
    } else {
        /* Default to IPv4 Any (0.0.0.0) if only port is provided */
        if (notificationBindAddress) ogs_freeaddrinfo(notificationBindAddress);
        notificationBindAddress = (ogs_sockaddr_t*)ogs_calloc(1, sizeof(ogs_sockaddr_t));
        ogs_assert(notificationBindAddress);
        notificationBindAddress->ogs_sa_family = AF_INET;
        notificationBindAddress->ogs_sin_port = htons(port);
    }
    return OGS_OK;
}

std::string Context::assignNotificationServer(const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &dist_session_id)
{
    const ogs_sockaddr_t *notif_address = notificationBindAddress;

    if (!notif_address) {
        /* if not configured, use ephemeral port on IPv4 any address */
        static const ogs_sockaddr_t any_ephemeral_v4 = { .sa = { .sa_family = AF_INET } };
        notif_address = &any_ephemeral_v4;
    }

    Open5GSSBIHeader header;
    header.serviceName("notify");
    header.apiVersion("v1");

    std::shared_ptr<Open5GSSBIServer> notification_server(ephemeralNotificationServer(notif_address));
    header.resourceComponent(0, url_escape(dist_session_id->first).c_str());
    header.resourceComponent(1, url_escape(dist_session_id->second).c_str());

    std::string notif_url = notification_server->makeUrl(header);
    if (!notif_url.empty()) {
        std::lock_guard<decltype(m_notifServerMapMutex)::element_type> lock(*m_notifServerMapMutex);
        m_notifServerMap.insert(decltype(m_notifServerMap)::value_type(notif_url, dist_session_id));
    }
    return notif_url;
}

void Context::freeNotificationServer(const std::string &notif_url)
{
    auto it = m_notifServerMap.find(notif_url);
    if (it != m_notifServerMap.end()) m_notifServerMap.erase(it);
}

std::shared_ptr<Open5GSSBIServer> Context::ephemeralNotificationServer(const ogs_sockaddr_t *address)
{
    /* An address with port 0 asks for an ephemeral port, and the server that gets one records the port it was given
       as its own address. findServerForAddr() therefore never finds it again for the same request, so every call
       created another server, drawn from a pool of fixed size (max.peer) and never given back: the MBSF aborted in
       ogs_sbi_server_add() after about 60 Distribution Sessions. The notification URLs carry the session
       identifiers in their path, so one listener serves them all. */
    const bool ephemeral = (address->ogs_sa_family == AF_INET && address->sin.sin_port == 0) ||
                           (address->ogs_sa_family == AF_INET6 && address->sin6.sin6_port == 0);
    if (!ephemeral) return getServerForAddr(address, MBS_NOTIFICATION_LISTENER);

    std::lock_guard<std::mutex> lock(m_ephemeralNotificationServerMutex);
    if (!m_ephemeralNotificationServer) {
        m_ephemeralNotificationServer = getServerForAddr(address, MBS_NOTIFICATION_LISTENER);
    }
    return m_ephemeralNotificationServer;
}

std::shared_ptr<Open5GSSBIServer> Context::newSbiServer(const ogs_sockaddr_t *address)
{
    ogs_sbi_server_t *svr = ogs_sbi_server_add(NULL, OpenAPI_uri_scheme_http, (ogs_sockaddr_t*)address, NULL);
    if (svr) {
        svr->actions->start(svr, ogs_sbi_server_handler);
        if ((address->ogs_sa_family == AF_INET && address->sin.sin_port == 0) ||
            (address->ogs_sa_family == AF_INET6 && address->sin6.sin6_port == 0)) {
            /* Retrieve bound address to get port number of ephemeral port */
            char buf[OGS_ADDRSTRLEN];
            socklen_t len = ogs_sockaddr_len(&svr->node.sock->local_addr);
            getsockname(svr->node.sock->fd, (struct sockaddr*)&svr->node.sock->local_addr, &len);
            ogs_freeaddrinfo(svr->node.addr);
            ogs_copyaddrinfo(&svr->node.addr, &svr->node.sock->local_addr);
            ogs_info("Ephemeral server(%s) [%s://%s]:%u", svr->interface ? svr->interface : "",
                     svr->ssl_ctx ? "https" : "http", OGS_ADDR(svr->node.addr, buf), OGS_PORT(svr->node.addr));
        }
    }
    return std::shared_ptr<Open5GSSBIServer>(new Open5GSSBIServer(svr));
}

std::vector <std::shared_ptr<Open5GSSBIServer> > Context::MBSFNotificationServers()
{
    return servers[MBS_NOTIFICATION_LISTENER];
}

int Context::load()
{
    return UserDataIngSession::numberOfDistributionSessions();
}

std::shared_ptr<Open5GSSBIServer> Context::getServerForAddr(const ogs_sockaddr_t *addr, int add_to_server_type)
{
    std::shared_ptr<Open5GSSBIServer> svr = findServerForAddr(addr);
    if (!svr) {
        svr = newSbiServer(addr);
        servers[add_to_server_type].push_back(svr);
    } else {
        auto it = std::find(servers[add_to_server_type].begin(), servers[add_to_server_type].end(), svr);
        if (it == servers[add_to_server_type].end()) servers[add_to_server_type].push_back(svr);
    }
    return svr;
}

const std::shared_ptr<Open5GSSBIServer> &Context::findServerForAddr(const ogs_sockaddr_t *addr) const
{
    if (addr) {
        int i = 0;
        for (i=0; i<SERVER_MAX_NUM; i++) {
            for (const auto &srv : servers[i]) {
                if (srv && ogs_sockaddr_is_equal(addr, srv->ogsSBIServer()->node.addr)) {
                    return srv;
                }
            }
        }
    }
    static const std::shared_ptr<Open5GSSBIServer>null_svr(nullptr);
    return null_svr;
}

const std::shared_ptr<Open5GSSBIServer> &Context::findServerForAddr(const ogs_socknode_t *node) const
{
    if (node) return findServerForAddr(node->addr);
    static const std::shared_ptr<Open5GSSBIServer>null_svr(nullptr);
    return null_svr;
}

bool Context::serverIsType(const Open5GSSBIServer &server, Context::ServerType typ) const
{
    if (typ >= SERVER_MAX_NUM) return false;
    for (const auto &svr : servers[typ]) {
        if (svr->ogsSBIServer() == server.ogsSBIServer()) return true;
    }
    return false;
}

const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> &Context::findDistSessIdFromUrl(const std::string &notif_url) const
{
    std::lock_guard<decltype(m_notifServerMapMutex)::element_type> lock(*m_notifServerMapMutex);
    auto it = m_notifServerMap.find(notif_url);
    if (it != m_notifServerMap.end()) return it->second;
    static const std::shared_ptr<UserDataIngSession::UserDataIngDistSessId> null_dist_sess_id;
    return null_dist_sess_id;
}

void Context::setUserServiceAnnouncementChannel()
{
    std::lock_guard<std::recursive_mutex> lock(*m_userServiceAnnChannelMutex);
    m_userServiceAnnChannel.reset(new UserServiceAnnChannel());
}

const std::shared_ptr<HTTPServer> &Context::findUserServAnnServerForRemote(const SockAddr &remote_addr) const
{
    Socket s(remote_addr.family(), SOCK_DGRAM, 0);
    s.connect(remote_addr);
    auto local_addr = s.getLocalSockAddr();
    local_addr.port(0);
    s.close();

    auto net_ifc = get_net_interface_for(local_addr);

    for (auto &svr : m_userServAnnServers) {
        auto &svr_addr = svr->listenAddress();
        if (net_ifc.networkContains(svr_addr)) return svr;
    }

    throw std::out_of_range(std::format("Could not find server address that can talk to {}", remote_addr));
}

std::string Context::userServAnnObjectLocatorForRemote(const SockAddr &remote_addr, const std::string &ingest_session_id) const
{
    const std::shared_ptr<HTTPServer> &svr = findUserServAnnServerForRemote(remote_addr);
    return bundleurl::objectLocator(std::format("{}", svr->listenAddress()), ingest_session_id, svr->tlsEnabled());
}

std::string Context::userServAnnServerAuthority() const
{
    for (const auto &svr : m_userServAnnServers) {
        const auto advertise = m_userServAnnAdvertise.find(svr->listenAddress());
        if (advertise != m_userServAnnAdvertise.end()) {
            // A name is written as it is; an IPv6 literal given here is bracketed.
            const bool bracket = advertise->second.find(':') != std::string::npos && advertise->second.front() != '[';
            if (bracket) return std::format("[{}]:{}", advertise->second, static_cast<unsigned>(svr->listenAddress().port()));
            return std::format("{}:{}", advertise->second, static_cast<unsigned>(svr->listenAddress().port()));
        }
        return std::format("{}", svr->listenAddress());
    }
    return std::string();
}

std::string Context::sessionDescriptionLocator(const std::string &ingest_session_id, const std::string &dist_session_key) const
{
    return bundleurl::sessionDescriptionLocator(userServAnnServerAuthority(), ingest_session_id, dist_session_key, userServAnnServerTls());
}

bool Context::userServAnnServerTls() const
{
    for (const auto &svr : m_userServAnnServers) {
        return svr->tlsEnabled();
    }
    return false;
}

bool Context::userServiceAnnouncementConfigured()
{
    if(userServiceAnnouncement.mbr.empty() || userServiceAnnouncement.ssmSourceAddress.empty()
                   || userServiceAnnouncement.ssmDestinationAddress.empty())
    {
        return false;
    }
    return true;
}

int32_t Context::incAnnChannelCounter()
{
    userServicesWithViaMbsDistSession++;
    if(m_userServiceAnnChannel) m_userServiceAnnChannel->notify();
    return userServicesWithViaMbsDistSession;
}

int32_t Context::decAnnChannelCounter()
{
    userServicesWithViaMbsDistSession--;
    if(m_userServiceAnnChannel) m_userServiceAnnChannel->notify();
    return userServicesWithViaMbsDistSession;
}

int32_t Context::updateAnnChannelCounter(bool new_user_service_ann_channel, bool old_user_service_ann_channel)
{
    if(new_user_service_ann_channel && !old_user_service_ann_channel) {
        ++userServicesWithViaMbsDistSession;
    } else if (!new_user_service_ann_channel && old_user_service_ann_channel) {
        --userServicesWithViaMbsDistSession;
    }
    if(m_userServiceAnnChannel) m_userServiceAnnChannel->notify();
    return userServicesWithViaMbsDistSession;
}

int32_t Context::annChannelCount()
{
    return userServicesWithViaMbsDistSession;
}

const std::shared_ptr<UserServiceAnnChannel> &Context::userServiceAnnouncementChannel() const
{
    std::lock_guard<decltype(m_userServiceAnnChannelMutex)::element_type> lock(*m_userServiceAnnChannelMutex);
    return m_userServiceAnnChannel;
}




static std::list<SockAddr> get_sock_addrs(int family, const std::string &hostname, in_port_t port)
{
    struct addrinfo *ai = nullptr;
    auto port_name = std::format("{}", port);
    getaddrinfo(hostname.c_str(), port_name.c_str(), nullptr, &ai);
    std::list<SockAddr> result;

    for (auto *it = ai; it; it = it->ai_next) {
        if (family == AF_UNSPEC || it->ai_family == family) {
            try {
                result.emplace_back(*it->ai_addr);
            } catch (std::out_of_range &ex) {
                // Ignore address families that are not handled
            }
        }
    }

    if (ai) freeaddrinfo(ai);

    return result;
}

static void clear_directory(const std::string &directory)
{
    /* Clear all contents of the directory (not the directory itself) */
    try {
        for (const auto &dir_entry : std::filesystem::directory_iterator{directory}) {
            std::filesystem::remove_all(dir_entry);
        }
    } catch (std::filesystem::filesystem_error &ex) {
    }
}

static NetworkInterface get_net_interface_for(const SockAddr &local_addr)
{
    struct ifaddrs *ifa = nullptr;
    NetworkInterface result;

    if (!getifaddrs(&ifa)) {
        for (auto *it = ifa; it; it = it->ifa_next) {
            if (!it->ifa_addr) continue;
            NetworkInterface ifc(*it);
            if (ifc == local_addr) {
                result = std::move(ifc);
                break;
            }
        }

        freeifaddrs(ifa);
    }

    return result;
}

static std::string url_escape(const std::string &unescaped)
{
    static const char reserved[] = "%!#$&\'()*+,/:;=?@[]";
    std::string result;
    for (auto c : unescaped) {
        if (c < 33 || c > 126 || strchr(reserved, c)) {
            result += std::format("%{:02x}", c);
        } else {
            result += c;
        }
    }
    return result;
}

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
