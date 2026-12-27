/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS Session Identifiers of the Distribution Sessions of an Ingest Session once an update is applied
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

/* Cases eaec96b74e87, 7df127ba8ecd and 6fd7a1bc360a, the MBS Session Identifier of the Distribution Sessions that share one.
 *
 * TS 26.502 V19.6.0 clause 4.5.6: “The provided set of regions shall be disjoint with that of every other MBS Distribution Session sharing the same MBS Session Identifier.”
 * TS 26.502 V19.6.0 clause 4.5.2: “Location-dependent MBS Distribution Session variants shall have the same MBS Session Identifier, but they shall have disjoint Target service areas.”
 * TS 26.502 V19.6.0 clause 4.5.2: “The MBS Session Identifier shall be the same for all MBS Distribution Sessions within the multiplex.”
 * TS 26.502 V19.6.0 clause 4.5.6: “All MBS Distribution Sessions in the multiplex shall be assigned the same MBS Session Identifier.”
 * TS 29.580 V19.6.0 clause 6.2.7.3: “Indicates that the provided MBS service area overlaps with the MBS service area of an existing MBS Distribution Session that shares the same MBS session Identifier.”
 *
 * The two clauses do not contradict where it matters: the Distribution Sessions of a multiplex have identical target service areas by definition and so cannot be
 * disjoint, and they are the one case of sharing an identifier that the disjointness is not asked of. mbssessionid::check() judges the Distribution Sessions that an
 * update adds or changes the target service areas of, against those that the update leaves as they are and against those of the other Ingest Sessions: they are
 * refused when they overlap another that shares the identifier, unless both are of the same multiplex, and a member of a multiplex is refused when it names another
 * identifier than the others do. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "MbsSessionIdRules.hh"
#include "openapi/model/CJson.hh"
#include "openapi/model/ExternalMbsServiceArea.h"
#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/MbsSessionId.h"

using fiveg_mag_reftools::CJson;
using com::fiveg_mag::ref_tools::mbsf::UniqueMbsSessionId;
namespace mbssessionid = com::fiveg_mag::ref_tools::mbsf::mbssessionid;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static std::shared_ptr<reftools::mbsf::MbsSessionId> tmgi(const char *service_id)
{
    CJson json(CJson::parse(std::string("{\"tmgi\":{\"mbsServiceId\":\"") + service_id + "\",\"plmnId\":{\"mcc\":\"262\",\"mnc\":\"01\"}}}"));
    return std::make_shared<reftools::mbsf::MbsSessionId>(json, true);
}

static std::shared_ptr<reftools::mbsf::MbsServiceArea> area(std::initializer_list<const char *> tacs)
{
    std::string text("{\"taiList\":[");
    bool first = true;
    for (const char *tac : tacs) {
        if (!first) text += ",";
        first = false;
        text += std::string("{\"plmnId\":{\"mcc\":\"262\",\"mnc\":\"01\"},\"tac\":\"") + tac + "\"}";
    }
    text += "]}";
    CJson json(CJson::parse(text));
    return std::make_shared<reftools::mbsf::MbsServiceArea>(json, true);
}

static UniqueMbsSessionId id(const char *service_id, std::initializer_list<const char *> tacs)
{
    return UniqueMbsSessionId(false, tmgi(service_id), area(tacs), nullptr);
}

static mbssessionid::Member member(const std::string &key, const std::optional<UniqueMbsSessionId> &unique, bool changed,
                                   const std::optional<std::string> &signature = std::nullopt)
{
    mbssessionid::Member m;
    m.key = key;
    m.id = unique;
    m.changed = changed;
    m.multiplexSignature = signature;
    return m;
}

using Refusal = mbssessionid::Refusal;
using Held = RefCountedSet<UniqueMbsSessionId>;

int main(int, char *[])
{
    const Held none;

    /* eaec96b74e87 and 7df127ba8ecd: location dependent variants of one identifier keep disjoint areas when an update changes one of them. */
    {
        std::vector<mbssessionid::Member> members;
        members.push_back(member("north", id("000001", {"000010"}), false));
        members.push_back(member("south", id("000001", {"000020"}), true));
        CHECK(!mbssessionid::check(members, none).has_value(), "a variant that moves to an area that is free keeps the identifier");

        std::vector<mbssessionid::Member> overlap;
        overlap.push_back(member("north", id("000001", {"000010", "000011"}), false));
        overlap.push_back(member("south", id("000001", {"000011", "000020"}), true));
        auto conflict = mbssessionid::check(overlap, none);
        CHECK(conflict.has_value() && conflict->key == "south" && conflict->refusal == Refusal::OverlappingServiceArea,
              "a variant that grows into the area of another variant of the same identifier is refused, and named");

        std::vector<mbssessionid::Member> other_id;
        other_id.push_back(member("north", id("000001", {"000010"}), false));
        other_id.push_back(member("south", id("000002", {"000010"}), true));
        CHECK(!mbssessionid::check(other_id, none).has_value(), "the same area under another identifier is not an overlap");
    }

    /* The areas of the Distribution Sessions of other Ingest Sessions count as well. */
    {
        Held held;
        held.add(id("000001", {"000030"}));
        std::vector<mbssessionid::Member> members;
        members.push_back(member("only", id("000001", {"000030", "000031"}), true));
        auto conflict = mbssessionid::check(members, held);
        CHECK(conflict.has_value() && conflict->refusal == Refusal::OverlappingServiceArea, "an area that overlaps one held by another Ingest Session is refused");

        std::vector<mbssessionid::Member> free_area;
        free_area.push_back(member("only", id("000001", {"000031"}), true));
        CHECK(!mbssessionid::check(free_area, held).has_value(), "an area that is free of the ones other Ingest Sessions hold is accepted");
    }

    /* An update does not answer for what it leaves as it is. */
    {
        std::vector<mbssessionid::Member> members;
        members.push_back(member("a", id("000001", {"000040"}), false));
        members.push_back(member("b", id("000001", {"000040"}), false));
        members.push_back(member("c", id("000003", {"000050"}), true));
        CHECK(!mbssessionid::check(members, none).has_value(), "Distribution Sessions that were not changed are not judged again");
    }

    /* 6fd7a1bc360a: the members of a multiplex have identical areas and share one identifier. */
    {
        const std::string signature = "sig-1";
        std::vector<mbssessionid::Member> members;
        members.push_back(member("video", id("000001", {"000060"}), false, signature));
        members.push_back(member("audio", id("000001", {"000060"}), true, signature));
        CHECK(!mbssessionid::check(members, none).has_value(), "a member that joins a multiplex with its identifier is not an overlap");

        std::vector<mbssessionid::Member> all_changed;
        all_changed.push_back(member("video", id("000001", {"000061"}), true, signature));
        all_changed.push_back(member("audio", id("000001", {"000061"}), true, signature));
        CHECK(!mbssessionid::check(all_changed, none).has_value(), "all the members of a multiplex can move to new areas together");

        std::vector<mbssessionid::Member> other_signature;
        other_signature.push_back(member("video", id("000001", {"000060"}), false, signature));
        other_signature.push_back(member("audio", id("000001", {"000060"}), true, "sig-2"));
        auto differs = mbssessionid::check(other_signature, none);
        CHECK(differs.has_value() && differs->key == "audio" && differs->refusal == Refusal::MultiplexMembersDiffer,
              "a flagged member that names the identifier of a multiplex it does not belong to is refused");

        std::vector<mbssessionid::Member> unflagged;
        unflagged.push_back(member("video", id("000001", {"000060"}), false, signature));
        unflagged.push_back(member("audio", id("000001", {"000060"}), true));
        auto plain = mbssessionid::check(unflagged, none);
        CHECK(plain.has_value() && plain->refusal == Refusal::OverlappingServiceArea, "a Distribution Session that is not flagged cannot share the identifier of a multiplex");
    }

    /* 6fd7a1bc360a: all the members of a multiplex have the same identifier. */
    {
        const std::string signature = "sig-1";
        std::vector<mbssessionid::Member> members;
        members.push_back(member("video", id("000001", {"000060"}), false, signature));
        members.push_back(member("audio", id("000002", {"000060"}), true, signature));
        auto conflict = mbssessionid::check(members, none);
        CHECK(conflict.has_value() && conflict->key == "audio" && conflict->refusal == Refusal::MultiplexIdentifiersDiffer,
              "a member of a multiplex that names another identifier than the others do is refused");

        std::vector<mbssessionid::Member> together;
        together.push_back(member("video", id("000001", {"000060"}), true, signature));
        together.push_back(member("audio", id("000002", {"000060"}), true, signature));
        auto added = mbssessionid::check(together, none);
        CHECK(added.has_value() && added->key == "audio" && added->refusal == Refusal::MultiplexIdentifiersDiffer,
              "two members that are added with different identifiers are refused, the later one named");

        std::vector<mbssessionid::Member> no_id;
        no_id.push_back(member("video", id("000001", {"000060"}), false, signature));
        no_id.push_back(member("audio", std::nullopt, true, signature));
        CHECK(!mbssessionid::check(no_id, none).has_value(), "a member that names no identifier is left to the MBSF to give one");

        std::vector<mbssessionid::Member> two_multiplexes;
        two_multiplexes.push_back(member("video", id("000001", {"000060"}), false, "sig-1"));
        two_multiplexes.push_back(member("sub", id("000002", {"000070"}), true, "sig-2"));
        CHECK(!mbssessionid::check(two_multiplexes, none).has_value(), "multiplexes of different signatures each have their own identifier");
    }

    /* 6fd7a1bc360a: a request that creates the Distribution Sessions is judged on the identifiers they name. */
    {
        const std::string signature = "sig-1";
        std::vector<mbssessionid::Member> same;
        same.push_back(member("video", id("000001", {"000060"}), true, signature));
        same.push_back(member("audio", id("000001", {"000060"}), true, signature));
        CHECK(mbssessionid::multiplexIdentifierConflicts(same).empty(), "members of a multiplex that name the same identifier are not in conflict");

        std::vector<mbssessionid::Member> differ;
        differ.push_back(member("video", id("000001", {"000060"}), true, signature));
        differ.push_back(member("audio", id("000002", {"000060"}), true, signature));
        differ.push_back(member("subtitles", id("000001", {"000060"}), true, signature));
        const auto conflicts = mbssessionid::multiplexIdentifierConflicts(differ);
        CHECK(conflicts.size() == 1 && conflicts[0] == "audio", "the member that names another identifier than the first of its multiplex is named");

        std::vector<mbssessionid::Member> unflagged;
        unflagged.push_back(member("north", id("000001", {"000060"}), true));
        unflagged.push_back(member("south", id("000002", {"000061"}), true));
        CHECK(mbssessionid::multiplexIdentifierConflicts(unflagged).empty(), "Distribution Sessions that are not of a multiplex have identifiers of their own");

        std::vector<mbssessionid::Member> no_id;
        no_id.push_back(member("video", id("000001", {"000060"}), true, signature));
        no_id.push_back(member("audio", std::nullopt, true, signature));
        CHECK(mbssessionid::multiplexIdentifierConflicts(no_id).empty(), "a member that names no identifier is not judged");
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
