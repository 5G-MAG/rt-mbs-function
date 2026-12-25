#ifndef _MBS_F_MBSSF_SERVICE_HH_
#define _MBS_F_MBSSF_SERVICE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the MBSSF module inside the MBSF
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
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
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>

#include "common.hh"
#include "MbsSecurityContextRules.hh"
#include "MbssfSettings.hh"
#include "openapi/model/MBSUserService.h"
#include "openapi/model/SecurityDescription.h"

MBSF_NAMESPACE_START

/** The MBS Security Function as a module of the MBSF (TS 26.502 clause 4.3.4A, TS 23.247 clause 6.13). The MBSF protects the Distribution Sessions that its
 * configuration says (the mbssf root key), has the key management server make their keys, and announces each of them with a SecurityDescription. The key
 * management server, the MIKEY delivery and the key rotation are libmbssf (src/mbssf); this class is what joins them to the MBSF. */
class DistributionSessionDesc;

class MbssfService {
public:
    static MbssfService &self();

    /** Take the configuration (the tree of the mbssf root key). Throws std::out_of_range with what is wrong. */
    void configure(const mbssfconfig::Node &node);
    bool configured() const;

    /** The source of the credentials of the UEs, instead of the BSF that the configuration names (gba). Without either the key management server answers
     * 504 to every UE that authenticates, as it cannot ask. Set before start(). */
    void setCredentialProvider(std::unique_ptr<mbssf::CredentialProvider> provider);

    /** Start the key management server. Throws std::runtime_error when it cannot (a key or a certificate that cannot be read or used, a port in use). */
    void start();
    void stop();
    bool running() const;

    /** The SecurityDescription of a Distribution Session, which is protected from now on (its keys are made when the first call is made for it). Null when the
     * module is not configured, the configuration protects none, or the keys cannot be made.
     *
     * One MSK serves the user service, so the Distribution Sessions of an Ingest Session share the keys, and the form of the delivery (streaming with SRTP, or
     * download) is that of the first Distribution Session that is announced.
     *
     * \param session_key  the Ingest Session identifier
     * \param service_ids  the identifiers of the user service that announces it, which a UE registers with
     * \param packet_method  a PACKET Distribution Session (streaming, SRTP) and not an OBJECT one (download) */
    std::shared_ptr<reftools::mbsf::SecurityDescription> securityDescription(const std::string &session_key,
                                                                            const reftools::mbsf::MBSUserService::ExtServiceIdsType &service_ids, bool packet_method);

    /** Announce the Distribution Session @p desc with its SecurityDescription, which the Ingest Session @p session_key and the user service identifiers @p service_ids
     * give it (see securityDescription(); the method of the description says streaming or download). Nothing is added when the session is not protected. */
    void announce(const std::string &session_key, const reftools::mbsf::MBSUserService::ExtServiceIdsType &service_ids, DistributionSessionDesc *desc);

    /** The current MSK and MTK of the Ingest Session as the MB-SMF is given them in the multicast session security context. The keys are made here when the session has none yet
     * (the same keys as securityDescription() gives, so the MBSF has one MSK for the user service). Nothing when the module is not configured, the configuration protects
     * none, or the keys cannot be made.
     *
     * \param session_key  the Ingest Session identifier
     * \param service_ids  the identifiers of the user service, which a UE registers with
     * \param packet_method  a PACKET Distribution Session (streaming, SRTP) and not an OBJECT one (download) */
    std::optional<mbssecuritycontext::KeyInfo> securityKeys(const std::string &session_key, const reftools::mbsf::MBSUserService::ExtServiceIdsType &service_ids, bool packet_method);

    /** The MIKEY message of the current MTK of the protected Ingest Session, as bytes of a string (it is binary), made for a download session; nothing for a session that is not
     * protected or has no keys. The message carries the MTK protected by the MSK.
     * Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.3.2.1. */
    std::optional<std::string> mikeyMessage(const std::string &session_key);

    /** The current keys of an Ingest Session that is protected, nothing for one that is not. */
    std::optional<mbssecuritycontext::KeyInfo> currentSecurityKeys(const std::string &session_key) const;

    /** When the keys of the protected Ingest Session next change by themselves (the end of the MSK lifetime or of the MTK lifetime), nothing when they do not expire. */
    std::optional<std::chrono::system_clock::time_point> nextKeyChange(const std::string &session_key) const;

    /** How often the key management server looks for keys that are due. */
    std::chrono::milliseconds keyTickInterval() const;

    /** The keys of the Ingest Session are deleted (it is released). */
    void release(const std::string &session_key);

    /** The running key management server, for the MBSTF to get its MTK from; null when it does not run. */
    mbssf::MbssfRuntime *runtime() const;

private:
    MbssfService() = default;

    mutable std::mutex m_mutex;
    std::optional<mbssfconfig::Settings> m_settings;
    std::unique_ptr<mbssf::CredentialProvider> m_credentials;              //!< the one that setCredentialProvider() gave
    std::unique_ptr<mbssf::CredentialProvider> m_configured_credentials;   //!< the one that start() made from the configuration, while the module runs
    std::unique_ptr<mbssf::CredentialProvider> m_akma_credentials;         //!< the AAnF client that start() made from the configuration (akma), while the module runs
    std::unique_ptr<mbssf::MbssfRuntime> m_runtime;
    std::set<std::string> m_sessions;
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBSSF_SERVICE_HH_ */
