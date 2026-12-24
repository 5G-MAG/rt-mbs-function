#ifndef _MBS_F_SECURITY_DESCRIPTION_RULES_HH_
#define _MBS_F_SECURITY_DESCRIPTION_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the Security Description of an announced MBS Distribution Session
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

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "openapi/model/BackOffParameters.h"
#include "openapi/model/SecurityDescription.h"
#include "openapi/model/SecurityDescription_mBSServiceKeyInfo.h"

#include "Crypto.hh"
#include "KeyStore.hh"

MBSF_NAMESPACE_START

/** The SecurityDescription that the MBSF announces for a Distribution Session whose data the MBSSF protects: where the key management servers are, which
 * MSK to ask them for, and when to ask.
 *
 * The announcement is of what the operator has configured for the key management (mbssf.keyManagement, this implementation's own configuration and not a
 * specified interface) and of the keys of the session, which the MBSSF has made. Whether a Distribution Session is protected is the MBSF's choice by that
 * configuration too: the flag that the Application Provider would set has no attribute in the Nmbsf_MBSUserDataIngestSession OpenAPI.
 */
namespace securitydesc {

/** What the operator configures. */
struct Settings {
    std::vector<std::string> mbssfAddresses;           //!< the absolute URLs of the key management servers (the base URL of each, without the keymanagement resource)
    bool uiccKeyManagement = false;                    //!< UICC based key management is required
    bool gba2gAllowed = false;                         //!< 2G GBA is permitted
    std::optional<int> backOffOffsetTime;              //!< seconds
    std::optional<int> backOffRandomTimePeriod;        //!< seconds
    /** Which of GBA and AKMA the key management server authenticates a UE with: what the configuration of the BSF (gba) and of the AAnF (akma) offers. It is the indication that
     * the description of the service protection is to include with the user-plane procedure, which no property of the SecurityDescription carries (see authenticationIndication()). */
    struct Authentication {
        bool gba = false;
        bool akma = false;
    } authentication;
};

/** The indication of the authentication methods of the user-plane procedure as text: GBA, AKMA, GBA and AKMA, or nothing where neither is offered.
 *
 * TS 33.501 clause W.4.2 has the description of the service protection include an indication of whether GBA or AKMA is supported, where the user-plane procedure is indicated.
 * Neither Table 5.2.10-1 of TS 26.517 (SecurityDescription: mBSSFAddresses, mBSServiceKeyInfo, uICCKeyManagement, 2GGBAallowed, backOffParameters) nor Table 4.5.8-1 of TS 26.502
 * has an attribute for it, so the MBSF holds it as a parameter of its own and cannot announce it: a spec defect candidate.
 * Basis: 3GPP TS 33.501 V19.7.0, clause W.4.2.
 */
inline std::string authenticationIndication(const Settings &settings)
{
    if (settings.authentication.gba && settings.authentication.akma) return "GBA and AKMA";
    if (settings.authentication.gba) return "GBA";
    if (settings.authentication.akma) return "AKMA";
    return std::string();
}

namespace detail {

inline bool isAbsoluteUrl(const std::string &url)
{
    const auto scheme_end = url.find("://");
    if (scheme_end == std::string::npos || scheme_end == 0 || scheme_end + 3 >= url.size()) return false;
    for (std::string::size_type i = 0; i < scheme_end; i++) {
        const char c = url[i];
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (i > 0 && ((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.'));
        if (!ok) return false;
    }
    return url.find_first_of(" \t\r\n") == std::string::npos;
}

} // namespace detail

/** What is wrong with @p settings as the content of an announcement, or nothing when it can be announced.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.10.
 */
inline std::optional<std::string> violation(const Settings &settings)
{
    if (settings.mbssfAddresses.empty()) return "at least one key management server address is needed";
    for (const auto &address : settings.mbssfAddresses) {
        if (!detail::isAbsoluteUrl(address)) return "the key management server address \"" + address + "\" is not an absolute URL";
    }
    if (settings.backOffOffsetTime && *settings.backOffOffsetTime < 0) return "backOff offsetTime is negative";
    if (settings.backOffRandomTimePeriod && *settings.backOffRandomTimePeriod < 0) return "backOff randomTimePeriod is negative";
    return std::nullopt;
}

/** The identifier of the MSK of a session as the SecurityDescription gives it: the 4 octets of the MSK ID with the Key Number part zero (the current MSK),
 * Base64 coded as the XML of TS 26.346 clause 11 and the string format byte of TS 29.571 do for it. The specifications do not say how the string is coded
 * in the JSON of the announcement, so this is the coding that the key management messages of the same MSK use.
 *
 * Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.2.1.
 */
inline std::string mskIdText(std::uint16_t key_group)
{
    return mbssf::crypto::base64Encode(mbssf::MskId{key_group, 0}.bytes());
}

/** The identifier of the MSK domain of a session as the SecurityDescription gives it: the 3 octets of the Key Domain ID, Base64 coded. */
inline std::string keyDomainText(const mbssf::KeyDomainId &domain)
{
    return mbssf::crypto::base64Encode(domain.bytes());
}

/** The SecurityDescription of a session of the Key Domain @p domain and the Key Group @p key_group, for the configuration @p settings that violation() has
 * found free of problems, or null when it has not.
 *
 * The properties are named as in the OpenAPI of annex A.2 of TS 26.517 (mBSId and mBSDomainId, which table 5.2.10-1 calls mSKId and mSKDomainId). The
 * flags are written only when true, as absent is false.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.10.
 */
inline std::shared_ptr<reftools::mbsf::SecurityDescription> model(const Settings &settings, const mbssf::KeyDomainId &domain, std::uint16_t key_group)
{
    if (violation(settings) || key_group == 0) return nullptr;
    auto description = std::make_shared<reftools::mbsf::SecurityDescription>();
    for (const auto &address : settings.mbssfAddresses) description->addMBSSFAddresses(address);
    auto key_info = std::make_shared<reftools::mbsf::SecurityDescription_mBSServiceKeyInfo>();
    key_info->setMBSId(mskIdText(key_group));
    key_info->setMBSDomainId(keyDomainText(domain));
    description->setMBSServiceKeyInfo(key_info);
    if (settings.uiccKeyManagement) description->setUICCKeyManagement(true);
    if (settings.gba2gAllowed) description->setR2GGBAallowed(true);
    if (settings.backOffOffsetTime || settings.backOffRandomTimePeriod) {
        auto back_off = std::make_shared<reftools::mbsf::BackOffParameters>();
        if (settings.backOffOffsetTime) back_off->setOffsetTime(*settings.backOffOffsetTime);
        if (settings.backOffRandomTimePeriod) back_off->setRandomTimePeriod(*settings.backOffRandomTimePeriod);
        description->setBackOffParameters(back_off);
    }
    return description;
}

} // namespace securitydesc

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_SECURITY_DESCRIPTION_RULES_HH_ */
