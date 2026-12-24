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

#include <stdexcept>
#include <utility>

#include "KeyStore.hh"

MBSSF_NAMESPACE_START

std::optional<KeyDomainId> KeyDomainId::fromPlmn(std::string_view mcc, std::string_view mnc)
{
    auto digits = [](std::string_view s) {
        for (char c : s) if (c < '0' || c > '9') return false;
        return true;
    };
    if (mcc.size() != 3 || (mnc.size() != 2 && mnc.size() != 3) || !digits(mcc) || !digits(mnc)) return std::nullopt;
    auto d = [](char c) { return static_cast<std::uint8_t>(c - '0'); };
    KeyDomainId id;
    id.octets[0] = static_cast<std::uint8_t>(d(mcc[1]) << 4 | d(mcc[0]));
    id.octets[1] = static_cast<std::uint8_t>((mnc.size() == 3 ? d(mnc[2]) : 0x0F) << 4 | d(mcc[2]));
    id.octets[2] = static_cast<std::uint8_t>(d(mnc[1]) << 4 | d(mnc[0]));
    return id;
}

std::optional<KeyDomainId> KeyDomainId::fromBytes(crypto::ByteView octets)
{
    if (octets.size() != 3) return std::nullopt;
    KeyDomainId id;
    std::copy(octets.begin(), octets.end(), id.octets.begin());
    return id;
}

Bytes MskId::bytes() const
{
    return Bytes{static_cast<std::uint8_t>(keyGroup >> 8), static_cast<std::uint8_t>(keyGroup & 0xFF),
                 static_cast<std::uint8_t>(keyNumber >> 8), static_cast<std::uint8_t>(keyNumber & 0xFF)};
}

std::optional<MskId> MskId::fromBytes(crypto::ByteView octets)
{
    if (octets.size() != 4) return std::nullopt;
    MskId id;
    id.keyGroup = static_cast<std::uint16_t>(octets[0] << 8 | octets[1]);
    id.keyNumber = static_cast<std::uint16_t>(octets[2] << 8 | octets[3]);
    /* The Key Group part zero is reserved, so an identifier that has it is not one that this module accepts.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.2.1. */
    if (id.keyGroup == 0) return std::nullopt;
    return id;
}

KeyContext::KeyContext(std::string session_id, const KeyDomainId &domain, std::uint16_t key_group, const KeyPolicy &policy,
                       std::function<std::uint16_t()> next_group, TimePoint now)
    :m_sessionId(std::move(session_id))
    ,m_domain(domain)
    ,m_policy(policy)
    ,m_nextGroup(std::move(next_group))
{
    if (key_group == 0) throw std::invalid_argument("The Key Group zero is reserved");
    if (m_policy.firstMtkId == 0) throw std::invalid_argument("The first MTK ID has to be greater than zero");
    if (m_policy.firstMtkId > kMaxSeqUpper) throw std::invalid_argument("The first MTK ID is above the largest that SEQu admits");
    if (m_policy.mtkIdIncrement == 0) throw std::invalid_argument("The MTK ID has to go up");
    m_msks.push_back(makeMsk(MskId{key_group, 1}, now));
    m_mtk = makeMtk(m_policy.firstMtkId, now);
    m_mtk.counter = 1;
}

Msk KeyContext::makeMsk(const MskId &id, TimePoint now) const
{
    Msk msk;
    msk.domain = m_domain;
    msk.id = id;
    msk.key = crypto::randomBytes(16);
    msk.rand = crypto::randomBytes(16);
    msk.createdAt = now;
    if (m_policy.mskLifetime) msk.expiresAt = now + *m_policy.mskLifetime;
    /* SEQl is the value that the first MTK ID has to exceed and SEQu is never the largest 16 bit value.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.5.1. */
    msk.seqLower = static_cast<MtkId>(m_policy.firstMtkId - 1);
    msk.seqUpper = kMaxSeqUpper;
    return msk;
}

Mtk KeyContext::makeMtk(MtkId id, TimePoint now) const
{
    Mtk mtk;
    mtk.id = id;
    mtk.msk = currentMsk().id;
    mtk.key = crypto::randomBytes(16);
    mtk.salt = crypto::randomBytes(14);
    mtk.createdAt = now;
    return mtk;
}

const Msk *KeyContext::findMsk(const MskId &id) const
{
    if (id.keyGroup != keyGroup()) return nullptr;
    if (id.isCurrent()) return &currentMsk();
    for (const auto &msk : m_msks) {
        if (msk.id.keyNumber == id.keyNumber) return &msk;
    }
    return nullptr;
}

const Msk &KeyContext::rotateMsk(TimePoint now)
{
    MskId next{currentMsk().id.keyGroup, static_cast<std::uint16_t>(currentMsk().id.keyNumber + 1)};
    if (currentMsk().id.keyNumber == 0xFFFF) {
        /* The Key Numbers of the group are used up (zero is the 'current' value, so they go from 1 to 0xFFFF): go on in a group of its own. */
        next = MskId{m_nextGroup ? m_nextGroup() : static_cast<std::uint16_t>(currentMsk().id.keyGroup + 1), 1};
        if (next.keyGroup == 0) next.keyGroup = 1;
        m_msks.clear();
    }
    m_msks.push_back(makeMsk(next, now));
    while (m_msks.size() > 2) m_msks.pop_front();
    /* The first MTK sent under a new MSK has an MTK ID of the initial value, so the MTK of this session starts again.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.3.1. */
    m_mtk = makeMtk(m_policy.firstMtkId, now);
    /* The counter of the MTK messages starts again with a new MSK and goes up by one for each new MTK message.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.4.3. */
    m_mtk.counter = 1;
    return currentMsk();
}

bool KeyContext::rotateMtk(TimePoint now)
{
    const unsigned next = static_cast<unsigned>(m_mtk.id) + m_policy.mtkIdIncrement;
    /* An MTK ID above SEQu would be refused by the UE, and the MTK ID of a next MTK has to be greater than the one before: the way
       out is a new MSK, under which the MTK IDs start again.
       Basis: 3GPP TS 33.246 V19.0.0, clause 6.3.3.1. */
    if (next > currentMsk().seqUpper) {
        rotateMsk(now);
        return true;
    }
    const std::uint32_t counter = m_mtk.counter + 1;
    m_mtk = makeMtk(static_cast<MtkId>(next), now);
    m_mtk.counter = counter;
    return false;
}

bool KeyStore::groupInUse(std::uint16_t group) const
{
    for (const auto &[id, ctx] : m_sessions) {
        if (ctx->keyGroup() == group) return true;
    }
    return false;
}

std::uint16_t KeyStore::allocateGroup()
{
    if (m_sessions.size() >= 0xFFFF) throw std::runtime_error("No Key Group is free");
    if (m_lastGroup == 0) {
        /* A start that differs from one run of the MBSSF to the next, so that a Key Group a UE still holds from before is not given again at once. */
        const Bytes seed = crypto::randomBytes(2);
        m_lastGroup = static_cast<std::uint16_t>(seed[0] << 8 | seed[1]);
    }
    for (;;) {
        m_lastGroup = static_cast<std::uint16_t>(m_lastGroup + 1);
        if (m_lastGroup != 0 && !groupInUse(m_lastGroup)) return m_lastGroup;
    }
}

KeyContext &KeyStore::create(const std::string &session_id, const KeyDomainId &domain, const KeyPolicy &policy, TimePoint now)
{
    m_sessions.erase(session_id);
    const std::uint16_t group = allocateGroup();
    auto next = [this]() { return allocateGroup(); };
    auto ctx = std::make_unique<KeyContext>(session_id, domain, group, policy, next, now);
    KeyContext &ref = *ctx;
    m_sessions[session_id] = std::move(ctx);
    return ref;
}

KeyContext *KeyStore::find(const std::string &session_id)
{
    auto it = m_sessions.find(session_id);
    return it == m_sessions.end() ? nullptr : it->second.get();
}

const KeyContext *KeyStore::find(const std::string &session_id) const
{
    auto it = m_sessions.find(session_id);
    return it == m_sessions.end() ? nullptr : it->second.get();
}

KeyContext *KeyStore::findByMsk(const KeyDomainId &domain, std::uint16_t key_group)
{
    if (key_group == 0) return nullptr;
    for (auto &[id, ctx] : m_sessions) {
        if (ctx->domain() == domain && ctx->keyGroup() == key_group) return ctx.get();
    }
    return nullptr;
}

bool KeyStore::erase(const std::string &session_id)
{
    return m_sessions.erase(session_id) > 0;
}

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
