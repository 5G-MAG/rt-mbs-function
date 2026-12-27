#ifndef _MBS_F_MBS_SESSION_ID_RULES_HH_
#define _MBS_F_MBS_SESSION_ID_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the MBS Session Identifiers of the Distribution Sessions of an Ingest Session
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

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "RefCountedSet.hh"
#include "UniqueMBSSessionId.hh"

MBSF_NAMESPACE_START

/** What the MBS Session Identifiers of the Distribution Sessions of one MBS User Data Ingest Session have to satisfy once an update is applied.
 *
 * A pure function on the identifiers, the target service areas they are held with and the multiplex signature of the flagged Distribution Sessions, so that it
 * can be exercised without a live Open5GS. The Distribution Sessions that share one MBS Session Identifier are those of a location dependent service, which
 * have disjoint target service areas, and those of a multiplex, which have identical ones and share the identifier.
 */
namespace mbssessionid {

/** One Distribution Session of the Ingest Session, as it is once the update is applied. */
struct Member {
    std::string key;                                  /**< its key in mbsDisSessInfos */
    std::optional<UniqueMbsSessionId> id;             /**< its MBS Session Identifier with its target service areas, nothing while it has none */
    std::optional<std::string> multiplexSignature;    /**< multiplex_signature() when it is flagged as part of a multiplex, nothing otherwise */
    bool changed = false;                             /**< added by the update, or its target service areas changed by it: the others are not judged again */
};

/** Why a Distribution Session is refused. */
enum class Refusal {
    OverlappingServiceArea,    /**< its target service areas overlap those of another that shares its MBS Session Identifier */
    MultiplexMembersDiffer,    /**< it shares an MBS Session Identifier with a multiplex it does not belong to, as its signature differs */
    MultiplexIdentifiersDiffer /**< it is of a multiplex whose other members have another MBS Session Identifier */
};

struct Conflict {
    std::string key;
    Refusal refusal;
};

/** The first of the changed Distribution Sessions that the MBS Session Identifiers do not allow, or nothing.
 *
 * @p members are those of the Ingest Session once the update is applied, in the order of the update; @p held_by_others are the identifiers that the Distribution
 * Sessions of all other Ingest Sessions hold. The Distribution Sessions that the update did not change are taken as they are: they were accepted when they
 * were made, and an update does not have to answer for them.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6.
 */
inline std::optional<Conflict> check(const std::vector<Member> &members, const RefCountedSet<UniqueMbsSessionId> &held_by_others)
{
    RefCountedSet<UniqueMbsSessionId> held(held_by_others);
    /* The signature of the flagged Distribution Session that holds each identifier, and the identifier each signature has */
    std::map<UniqueMbsSessionId, std::string> flagged_by_id;
    std::map<std::string, UniqueMbsSessionId> id_by_signature;

    for (const auto &member : members) {
        if (member.changed || !member.id) continue;
        held.add(*member.id);
        if (member.multiplexSignature) {
            flagged_by_id.emplace(*member.id, *member.multiplexSignature);
            id_by_signature.emplace(*member.multiplexSignature, *member.id);
        }
    }

    for (const auto &member : members) {
        if (!member.changed || !member.id) continue;
        if (held.contains(*member.id)) {
            const auto holder = flagged_by_id.find(*member.id);
            if (member.multiplexSignature && holder != flagged_by_id.end()) {
                if (holder->second != *member.multiplexSignature) return Conflict{member.key, Refusal::MultiplexMembersDiffer};
            } else {
                return Conflict{member.key, Refusal::OverlappingServiceArea};
            }
        }
        if (member.multiplexSignature) {
            const auto same_signature = id_by_signature.find(*member.multiplexSignature);
            if (same_signature != id_by_signature.end() && same_signature->second != *member.id) {
                return Conflict{member.key, Refusal::MultiplexIdentifiersDiffer};
            }
            id_by_signature.emplace(*member.multiplexSignature, *member.id);
            flagged_by_id.emplace(*member.id, *member.multiplexSignature);
        }
        held.add(*member.id);
    }
    return std::nullopt;
}

/** The keys of the Distribution Sessions of a multiplex that name another MBS Session Identifier than the first Distribution Session of their multiplex does.
 *
 * A pure function on the identifiers that the members name, in the order of @p members: those that name none are not judged, as it is for the MBSF to give them
 * the one of the MBS Session that they join. This is the rule of a request that creates the Distribution Sessions, as well as of one that updates them.
 *
 * Basis: 3GPP TS 26.502 V19.6.0, clause 4.5.6.
 */
inline std::vector<std::string> multiplexIdentifierConflicts(const std::vector<Member> &members)
{
    std::vector<std::string> keys;
    std::map<std::string, UniqueMbsSessionId> id_by_signature;
    for (const auto &member : members) {
        if (!member.id || !member.multiplexSignature) continue;
        const auto first = id_by_signature.emplace(*member.multiplexSignature, *member.id);
        if (!first.second && first.first->second != *member.id) keys.push_back(member.key);
    }
    return keys;
}

} // namespace mbssessionid

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_MBS_SESSION_ID_RULES_HH_ */
