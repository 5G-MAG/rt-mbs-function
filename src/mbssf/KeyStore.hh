#ifndef _MBSSF_KEY_STORE_HH_
#define _MBSSF_KEY_STORE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the MBS Service Keys and MBS Traffic Keys of the MBS sessions
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <array>
#include <chrono>
#include <compare>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "common.hh"
#include "Crypto.hh"

MBSSF_NAMESPACE_START

using TimePoint = std::chrono::system_clock::time_point;

/** The Key Domain ID of an MSK: MCC || MNC, three octets.
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1 gives the length (3 bytes) and not the coding of the digits. They are coded as the PLMN identity is
 * everywhere else in 3GPP (TS 24.008 clause 10.5.1.13, TS 38.413 clause 9.3.3.5): octet 1 holds MCC digit 2 and MCC digit 1, octet 2 holds
 * MNC digit 3 (1111 for an MNC of two digits) and MCC digit 3, octet 3 holds MNC digit 2 and MNC digit 1. A deployment that wants another
 * value (the AF of a network sharing scenario chooses it, TS 33.501 clause W.4.4) gives the three octets as they are.
 */
struct KeyDomainId {
    std::array<std::uint8_t, 3> octets{};

    static std::optional<KeyDomainId> fromPlmn(std::string_view mcc, std::string_view mnc);
    static std::optional<KeyDomainId> fromBytes(crypto::ByteView octets);

    Bytes bytes() const { return Bytes(octets.begin(), octets.end()); }
    auto operator<=>(const KeyDomainId &) const = default;
};

/** The MSK ID: the Key Group part (octets 0 and 1) and the Key Number part (octets 2 and 3), TS 33.246 clause 6.3.2.1. */
struct MskId {
    std::uint16_t keyGroup = 0;
    std::uint16_t keyNumber = 0;

    /** Whether this names "the current MSK" of the key group (a Key Number part of zero). */
    bool isCurrent() const { return keyNumber == 0; }
    Bytes bytes() const;
    /** Four octets, and a Key Group that is not zero (that value is reserved), or nullopt. */
    static std::optional<MskId> fromBytes(crypto::ByteView octets);
    auto operator<=>(const MskId &) const = default;
};

/** The MTK ID: a two octet sequence number, TS 33.246 clause 6.3.3.1. */
using MtkId = std::uint16_t;

/** The largest MTK ID that SEQu may be: one less than the maximum of the two octets (TS 33.246 clause 6.4.5.1). */
constexpr MtkId kMaxSeqUpper = 0xFFFE;

/** An MBS Service Key with what is kept with it. */
struct Msk {
    KeyDomainId domain;
    MskId id;                              //!< a stored MSK always has a Key Number of its own (never the 'current' zero)
    Bytes key;                             //!< 16 octets
    Bytes rand;                            //!< the MIKEY-RAND of the MSK, 16 octets, the same for every UE and for the MTK messages of this MSK
    TimePoint createdAt;
    std::optional<TimePoint> expiresAt;    //!< the end of the MSK lifetime, when it has one
    MtkId seqLower = 0;                    //!< SEQl: the MTK IDs above it are valid under this MSK
    MtkId seqUpper = kMaxSeqUpper;         //!< SEQu: and those up to and including it
};

/** An MBS Traffic Key, protected by the MSK named in \p msk. */
struct Mtk {
    MtkId id = 0;
    MskId msk;
    Bytes key;                             //!< 16 octets
    Bytes salt;                            //!< 14 octets (112 bits): the master salt that SRTP takes with the MTK of a streaming service
    TimePoint createdAt;
    std::uint32_t counter = 1;             //!< the counter of the TS payload of the MIKEY message of this MTK (TS 33.246 clause 6.4.3)
};

/** How the keys of an MBS session are renewed. */
struct KeyPolicy {
    std::optional<std::chrono::seconds> mskLifetime;   //!< none: the MSK does not expire
    std::optional<std::chrono::seconds> mtkLifetime;   //!< none: the MTK is not renewed with time
    MtkId firstMtkId = 1;                              //!< the first MTK ID of an MSK, greater than zero (TS 33.246 clause 6.3.3.1)
    MtkId mtkIdIncrement = 1;                          //!< the step between two MTK IDs, 1 or another increment (TS 33.246 clause 6.3.3.1)
};

/** The keys of one MBS session: its MSKs, the newest one the current, and the MTK in use. Not safe for use by two threads at once. */
class KeyContext {
public:
    /** \param next_group  gives a Key Group that nobody else uses, for when the Key Numbers of the group are used up. */
    KeyContext(std::string session_id, const KeyDomainId &domain, std::uint16_t key_group, const KeyPolicy &policy,
               std::function<std::uint16_t()> next_group, TimePoint now);

    const std::string &sessionId() const { return m_sessionId; }
    const KeyDomainId &domain() const { return m_domain; }
    const KeyPolicy &policy() const { return m_policy; }
    std::uint16_t keyGroup() const { return m_msks.back().id.keyGroup; }

    const Msk &currentMsk() const { return m_msks.back(); }
    const Mtk &currentMtk() const { return m_mtk; }

    /** The MSK named by \p id: the current one when its Key Number is zero, otherwise the one of that number if it is still kept. */
    const Msk *findMsk(const MskId &id) const;

    /** Take a new MSK into use: the next Key Number, a key of its own and a MIKEY-RAND of its own, and a first MTK under it. */
    const Msk &rotateMsk(TimePoint now);

    /** Take a new MTK into use: the next MTK ID, new key and salt. When the MTK IDs of the MSK are used up the MSK is rotated first.
     *  \return whether the MSK was rotated. */
    bool rotateMtk(TimePoint now);

    bool mskDue(TimePoint now) const { return currentMsk().expiresAt && now >= *currentMsk().expiresAt; }
    bool mtkDue(TimePoint now) const { return m_policy.mtkLifetime && now >= m_mtk.createdAt + *m_policy.mtkLifetime; }

private:
    Msk makeMsk(const MskId &id, TimePoint now) const;
    Mtk makeMtk(MtkId id, TimePoint now) const;

    std::string m_sessionId;
    KeyDomainId m_domain;
    KeyPolicy m_policy;
    std::function<std::uint16_t()> m_nextGroup;
    std::deque<Msk> m_msks;   //!< the two newest, the oldest first: a UE keeps two MSKs of a Key Group (TS 33.246 clause 6.5.3)
    Mtk m_mtk;
};

/** The keys of all the MBS sessions that the MBSSF protects. */
class KeyStore {
public:
    /** Create the keys of the MBS session \p session_id in a Key Group of its own, as two BM-SCs of an operator must not share a Key Group value
     *  (TS 33.246 clause 6.3.2.1). An existing session of that identifier is replaced. */
    KeyContext &create(const std::string &session_id, const KeyDomainId &domain, const KeyPolicy &policy, TimePoint now);

    KeyContext *find(const std::string &session_id);
    const KeyContext *find(const std::string &session_id) const;
    /** The session that uses the MSKs of this Key Domain and Key Group, or null. */
    KeyContext *findByMsk(const KeyDomainId &domain, std::uint16_t key_group);

    bool erase(const std::string &session_id);

    std::size_t size() const { return m_sessions.size(); }
    template <typename F> void forEach(F &&f) { for (auto &[id, ctx] : m_sessions) f(*ctx); }

private:
    std::uint16_t allocateGroup();
    bool groupInUse(std::uint16_t group) const;

    std::map<std::string, std::unique_ptr<KeyContext>> m_sessions;
    std::uint16_t m_lastGroup = 0;
};

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_KEY_STORE_HH_ */
