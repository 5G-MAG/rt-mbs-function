#ifndef _MBSSF_RUNTIME_HH_
#define _MBSSF_RUNTIME_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the running key management server
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "common.hh"
#include "HttpServer.hh"
#include "KeyStore.hh"
#include "Mbssf.hh"
#include "MikeyDistributor.hh"
#include "Udm.hh"

MBSSF_NAMESPACE_START

struct RuntimeConfig {
    MbssfConfig mbssf;                               //!< the FQDN of the NAF, the Server header, the Digest algorithms
    HttpServer::Options http;                        //!< where and how the key management endpoint listens
    MikeyConfig mikey;                               //!< the delivery of the MSK
    std::string mikeyBindAddress;                    //!< numeric, empty for any
    std::uint16_t mikeyBindPort = 2269;              //!< 2269 is the UDP port that TS 33.246 gives MIKEY; zero lets the system choose
    std::optional<KeyDomainId> keyDomain;            //!< MCC and MNC of the operator
    KeyPolicy keyPolicy;                             //!< lifetimes and MTK identifiers
    bool allowAllUsers = false;                      //!< every authenticated user may register for every protected service
    std::vector<std::pair<std::string, std::string>> allowedUsers;   //!< the user identity (IMPI or GPSI) and the service identifier
    CredentialProvider *akmaCredentials = nullptr;   //!< where the keys of the UEs that authenticate with AKMA come from (the AAnF); AKMA is not offered when null, and the provider outlives the runtime
    /** The UDM that authorizes the UE to the user services where the local configuration has no rule for the user (mbssf.udm); none, and the local configuration only. */
    struct Udm {
        bool enabled = false;
        std::string url;
        std::chrono::seconds timeout{5};
        bool http2PriorKnowledge = false;
        std::string caFile;
    } udm;
    std::chrono::milliseconds tickInterval{1000};    //!< how often keys that are due are rotated and the MIKEY retransmissions are looked at
};

/** The key management server of the MBSSF as one running unit: the endpoint of MBS-10, the delivery of the MSK to the UE in MIKEY messages, the rotation of
 *  the keys when they are due, and the keys that an MBS Distribution Session is protected with.
 *
 *  It has no dependency on the MBSF: the MBSF asks for a session to be protected, with the identifiers of the user services that announce it, and reads the
 *  Key Domain and the Key Group of the MSK for the announcement. The MBSTF gets the MIKEY message of the current MTK with mtkMessage() and is told of a
 *  new one by the listener (the interface between the MBSF and the MBSTF is not defined by 3GPP, TS 26.502 clause 4.3.4A). */
class MbssfRuntime {
public:
    /** The listener runs on the thread that rotates the keys, after the new MTK is in use. \p msk_changed says that the MSK was rotated too. */
    using KeyListener = std::function<void(const std::string &session_id, bool msk_changed)>;

    MbssfRuntime(RuntimeConfig config, CredentialProvider &credentials);
    ~MbssfRuntime();

    /** Start the endpoint, the MIKEY socket and the thread. False when one of them cannot start (nothing stays running then). */
    bool start();
    void stop();
    bool running() const { return m_running; }
    std::uint16_t httpPort() const { return m_http.port(); }
    std::uint16_t mikeyPort() const { return m_udp.port(); }

    struct Protection {
        KeyDomainId domain;
        std::uint16_t keyGroup = 0;
    };

    /** Protect a session: make its keys, and make the user services \p service_ids ones that a UE registers to for them. A session that is protected already
     *  keeps its keys; the service identifiers that it lacks are added. Nothing when an identifier belongs to another session, or no Key Domain is configured. */
    std::optional<Protection> protect(const std::string &session_id, const std::vector<std::string> &service_ids, bool streaming,
                                      const SrtpSession &srtp = SrtpSession{});

    /** The keys of the session and its services are deleted. */
    bool release(const std::string &session_id);
    bool isProtected(const std::string &session_id) const;

    /** The Key Domain and the Key Group of a protected session, for its announcement. */
    std::optional<Protection> protection(const std::string &session_id) const;

    /** The MIKEY message that carries the current MTK of the session under its current MSK, for the MBSTF to send with the data (TS 33.246 clause 6.4.5.3).
     *  A new message, with a CSB ID of its own, at each call. */
    std::optional<Bytes> mtkMessage(const std::string &session_id);

    /** The current MTK of the session, for the MBSTF that protects the data with it. */
    std::optional<Mtk> currentMtk(const std::string &session_id) const;
    std::optional<Msk> currentMsk(const std::string &session_id) const;

    void setKeyListener(KeyListener listener);

    /** Rotate the keys that are due at \p now and run what follows, and send again what is not acknowledged. The thread does it every tick; the tests call it. */
    void tick(TimePoint now);

    Mbssf &mbssf() { return m_mbssf; }
    MikeyDistributor &mikey() { return m_mikey; }

private:
    struct SessionInfo {
        bool streaming = false;
        SrtpSession srtp;
        std::vector<std::string> serviceIds;
    };

    void run();

    RuntimeConfig m_config;
    CredentialProvider &m_credentials;
    LocalAuthorizer m_authorizer;
    std::unique_ptr<UdmAuthorizer> m_udmAuthorizer;   //!< asks the UDM where the local configuration has no rule, when one is configured
    UdpMikeyService m_udp;
    MikeyDistributor m_mikey;
    Mbssf m_mbssf;
    HttpServer m_http;

    mutable std::mutex m_mutex;
    std::map<std::string, SessionInfo> m_sessions;
    KeyListener m_listener;

    bool m_running = false;
    std::mutex m_stopMutex;
    std::condition_variable m_stopCv;
    bool m_stopRequested = false;
    std::thread m_thread;
};

MBSSF_NAMESPACE_STOP

#endif /* _MBSSF_RUNTIME_HH_ */
