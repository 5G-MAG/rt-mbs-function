#ifndef _MBS_F_MBS_SECURITY_CONTEXT_RULES_HH_
#define _MBS_F_MBS_SECURITY_CONTEXT_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the multicast session security context given to the MB-SMF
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

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

#include "common.hh"
#include "KeyStore.hh"

MBSF_NAMESPACE_START

/** The multicast session security context that the MBSF gives the MB-SMF in Nmbsmf_MBSSession_Create and Nmbsmf_MBSSession_Update, made from the MSK and the MTK that
 * the MBS Security Function module (src/mbssf) has made for the MBS session.
 *
 * Pure functions, so the rule can be exercised without a live Open5GS.
 */
namespace mbssecuritycontext {

/** The key information of the MBS session: the current MSK and the current MTK with their identifiers, TS 29.571 clause 5.9.4.13. */
struct KeyInfo {
    std::array<std::uint8_t, 3> keyDomainId{};                           //!< MCC || MNC
    std::array<std::uint8_t, 4> mskId{};                                 //!< the Key Group part and the Key Number part
    std::array<std::uint8_t, 16> msk{};
    std::optional<std::chrono::system_clock::time_point> mskLifetime;    //!< the end of the MSK lifetime, when it has one
    std::optional<std::array<std::uint8_t, 2>> mtkId;                    //!< present with the MTK
    std::optional<std::array<std::uint8_t, 16>> mtk;

    bool operator==(const KeyInfo &) const = default;
};

/** The name of the key information in the keyList: the MSK ID as eight hexadecimal digits behind msk-, which is unique for the MSKs of the session and has 12 characters,
 * so within the 32 that the key of the map may have.
 * Basis: 3GPP TS 29.571 V19.8.0, clause 5.9.4.12. */
inline std::string keyName(const KeyInfo &info)
{
    static const char digits[] = "0123456789abcdef";
    std::string name("msk-");
    for (const std::uint8_t octet : info.mskId) {
        name.push_back(digits[octet >> 4]);
        name.push_back(digits[octet & 0x0F]);
    }
    return name;
}

/** The key information for the MSK @p msk and the MTK @p mtk of the session, nothing when the MSK has not the size that the type gives it. The MTK is given with its MTK ID only when it
 * is a key of that MSK and has the size of an MTK, as it is present if available.
 * Basis: 3GPP TS 29.571 V19.8.0, clause 5.9.4.13. */
inline std::optional<KeyInfo> makeKeyInfo(const mbssf::Msk &msk, const std::optional<mbssf::Mtk> &mtk)
{
    KeyInfo info;
    if (msk.key.size() != info.msk.size()) return std::nullopt;
    const auto domain = msk.domain.bytes();
    std::copy(domain.begin(), domain.end(), info.keyDomainId.begin());
    const auto id = msk.id.bytes();
    if (id.size() != info.mskId.size()) return std::nullopt;
    std::copy(id.begin(), id.end(), info.mskId.begin());
    std::copy(msk.key.begin(), msk.key.end(), info.msk.begin());
    info.mskLifetime = msk.expiresAt;
    if (mtk && mtk->msk == msk.id && mtk->key.size() == 16) {
        info.mtkId = std::array<std::uint8_t, 2>{static_cast<std::uint8_t>(mtk->id >> 8), static_cast<std::uint8_t>(mtk->id & 0xFF)};
        std::array<std::uint8_t, 16> key{};
        std::copy(mtk->key.begin(), mtk->key.end(), key.begin());
        info.mtk = key;
    }
    return info;
}

/** Whether the MB-SMF has to be given the keys @p now: it has none yet (@p given is empty), or the MSK or the MTK is another one. The updated multicast session security
 * context is sent when the MSK needs to be updated, and an updated MTK may come with it.
 * Basis: 3GPP TS 23.247 V19.3.0, clause 6.13. */
inline bool mustGive(const std::optional<KeyInfo> &given, const KeyInfo &now)
{
    return !given.has_value() || !(*given == now);
}

/** When the keys next change by themselves: the end of the MSK lifetime, or the end of the MTK lifetime of the policy, whichever is first; nothing for keys that do not expire. */
inline std::optional<std::chrono::system_clock::time_point> nextChange(const mbssf::Msk &msk, const std::optional<mbssf::Mtk> &mtk, const mbssf::KeyPolicy &policy)
{
    std::optional<std::chrono::system_clock::time_point> next = msk.expiresAt;
    if (mtk && policy.mtkLifetime) {
        const auto due = mtk->createdAt + *policy.mtkLifetime;
        if (!next || due < *next) next = due;
    }
    return next;
}

} // namespace mbssecuritycontext

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBS_SECURITY_CONTEXT_RULES_HH_ */
