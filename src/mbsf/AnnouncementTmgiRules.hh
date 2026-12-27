#ifndef _MBS_F_ANNOUNCEMENT_TMGI_RULES_HH_
#define _MBS_F_ANNOUNCEMENT_TMGI_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the TMGI in the MBS service type attribute of the Session Description
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

#include <cctype>
#include <cstdint>
#include <optional>
#include <string>

#include "common.hh"

MBSF_NAMESPACE_START

/** The attribute that declares the MBS service type and the TMGI of an MBS Distribution Session in its Session Description, for the Object Distribution
 * Method and the Packet Distribution Method alike: when it is written, and what it says.
 *
 * Pure functions on the values they are given, so that they can be exercised without a Distribution Session.
 */
namespace announcementtmgi {

enum class ServiceType {
    BROADCAST,
    MULTICAST
};

namespace detail {

inline bool allDigits(const std::string &text, bool hex)
{
    if (text.empty()) return false;
    for (const unsigned char c : text) {
        if (hex ? !std::isxdigit(c) : !std::isdigit(c)) return false;
    }
    return true;
}

inline unsigned digit(char c)
{
    return std::isdigit(static_cast<unsigned char>(c)) ? static_cast<unsigned>(c - '0') : static_cast<unsigned>(std::tolower(static_cast<unsigned char>(c)) - 'a' + 10);
}

} // namespace detail

/** The TMGI as the decimal number of the attribute, nothing for an MBS Service ID or a PLMN that is not one.
 *
 * @param mbs_service_id The MBS Service ID, six hexadecimal digits.
 * @param mcc            The three digits of the MCC.
 * @param mnc            The two or three digits of the MNC. A two digit MNC has the filler F as its third digit.
 *
 * The number is that of octets 3 to 8 of the TMGI information element of TS 24.008, octet 3 the most significant: the MBS Service ID, then MCC digit 2 and
 * MCC digit 1, MNC digit 3 and MCC digit 3, MNC digit 2 and MNC digit 1. The leading zeros of the MBS Service ID do not appear in a decimal number.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 6.2.2.2.
 */
inline std::optional<uint64_t> tmgiDecimal(const std::string &mbs_service_id, const std::string &mcc, const std::string &mnc)
{
    if (mbs_service_id.size() != 6 || !detail::allDigits(mbs_service_id, true)) return std::nullopt;
    if (mcc.size() != 3 || !detail::allDigits(mcc, false)) return std::nullopt;
    if ((mnc.size() != 2 && mnc.size() != 3) || !detail::allDigits(mnc, false)) return std::nullopt;

    uint64_t value = 0;
    for (const char c : mbs_service_id) value = (value << 4) | detail::digit(c);

    const uint64_t mcc1 = detail::digit(mcc[0]), mcc2 = detail::digit(mcc[1]), mcc3 = detail::digit(mcc[2]);
    const uint64_t mnc1 = detail::digit(mnc[0]), mnc2 = detail::digit(mnc[1]), mnc3 = (mnc.size() == 3) ? detail::digit(mnc[2]) : 0xF;

    return (value << 24) | (mcc2 << 20) | (mcc1 << 16) | (mnc3 << 12) | (mcc3 << 8) | (mnc2 << 4) | mnc1;
}

/** Whether the Session Description has the attribute: it does for a Broadcast MBS Session, and for a Multicast MBS Session that uses a TMGI as its MBS Session
 * ID. A Multicast MBS Session identified by an SSM address has none.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 6.2.2.1; 3GPP TS 26.517 V19.3.0, clause 7.2.3.1.
 */
inline bool attributeRequired(ServiceType type, bool tmgi_known)
{
    return type == ServiceType::BROADCAST || tmgi_known;
}

/** What follows a=mbs-servicetype: in the Session Description, the service type and the TMGI as a decimal number of at most fifteen digits, nothing where
 * there is no TMGI, as the line has no form without it.
 * Basis: 3GPP TS 26.517 V19.3.0, clause 6.2.2.2.
 */
inline std::optional<std::string> attributeValue(ServiceType type, const std::optional<uint64_t> &tmgi)
{
    if (!tmgi) return std::nullopt;
    return std::string(type == ServiceType::BROADCAST ? "broadcast " : "multicast ") + std::to_string(*tmgi);
}

} // namespace announcementtmgi

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */

#endif /* _MBS_F_ANNOUNCEMENT_TMGI_RULES_HH_ */
