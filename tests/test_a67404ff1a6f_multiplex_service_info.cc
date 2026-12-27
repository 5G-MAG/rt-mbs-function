/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS Service Information of the members of a multiplex, combined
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

/* Case a67404ff1a6f, the Multiplexed service flag: the MBS Distribution Sessions of a multiplex are put onto one MBS Session, whatever MBS Service Information each of them
 * gives. The rules of the combination are those of ServiceInfoCombination.hh.
 *
 * TS 26.502 V19.6.0 clause 4.5.6: “If set, all MBS Distribution Sessions in the scope of the same parent MBS User Data Ingest Session with identical or empty sets of Target service areas shall be multiplexed onto the same MBS Session.”
 *
 * The sentence names the target service areas as what the members share, and no sentence of TS 26.502 or of TS 29.580 says how the MBS Service Information of members that
 * differ is combined. The clause of the example is of members that differ: TS 26.502 V19.6.0 clause C.2.2: “In this case, the MBS User Service is provisioned to distribute the audio and video segments on separate MBS Distribution Sessions, with the two resulting MBS Distribution Sessions multiplexed onto the same MBS Session.”
 *
 * What the combination is made of, TS 29.571 V19.8.0 Table 5.9.4.16-1: “Contains the information of one or several media component(s). The key of the map is the "mbsMedCompNum" attribute of the corresponding MbsMediaCompRm data structure provided as a map entry.”
 *
 * TS 29.571 V19.8.0 Table 5.9.4.16-1: “Contains the required MBS Session-AMBR.”
 *
 * TS 29.571 V19.8.0 Table 5.9.4.17-1: “It shall take precedence over the value of the same attribute within the parent MbsServiceInfo data structure.” */

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "ServiceInfoCombination.hh"

namespace sic = com::fiveg_mag::ref_tools::mbsf::serviceinfocombination;
using reftools::mbsf::MbsServiceInfo;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; std::printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; std::printf("ERROR: %s failed.\n", what.c_str()); }
}

static std::shared_ptr<MbsServiceInfo> info(const std::string &json)
{
    return std::make_shared<MbsServiceInfo>(json, true);
}

static std::string comp(int number, const std::string &flow, const std::string &extra = "")
{
    return "\"" + std::to_string(number) + "\":{\"mbsMedCompNum\":" + std::to_string(number) + ",\"mbsFlowDescs\":[\"permit out 17 from 10.0.0.1 to " + flow + "\"]" + extra + "}";
}

static const reftools::mbsf::MbsMediaCompRm *compOf(const std::shared_ptr<MbsServiceInfo> &combined, const std::string &key)
{
    const auto &comps = combined->getMbsMediaComps();
    const auto it = comps.find(key);
    if (it == comps.end() || !it->second.has_value() || !it->second.value()) return nullptr;
    return it->second.value().get();
}

static bool flowHas(const reftools::mbsf::MbsMediaCompRm *comp, const char *text)
{
    if (!comp || !comp->getMbsFlowDescs().has_value() || comp->getMbsFlowDescs().value().empty()) return false;
    const auto &flow = comp->getMbsFlowDescs().value().front();
    return flow.has_value() && flow.value().find(text) != std::string::npos;
}

int main()
{
    check(sic::mode() == sic::Mode::COMBINE, "the default is that the members share the MBS Session with the combination of their information");
    check(sic::parseMode("combine") == sic::Mode::COMBINE && sic::parseMode("identical") == sic::Mode::IDENTICAL, "the two values of the option are read");
    check(!sic::parseMode("Combine") && !sic::parseMode("") && !sic::parseMode("union"), "any other value is no mode");

    {   /* nothing given */
        check(sic::combine({}) == nullptr, "no members: no information");
        check(sic::combine({nullptr, nullptr}) == nullptr, "members that gave none: no information");
    }
    {   /* one, or the same */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "},\"mbsSessionAmbr\":\"5 Mbps\"}");
        check(sic::combine({a}) == a, "one member: its information, unchanged");
        auto same = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "},\"mbsSessionAmbr\":\"5 Mbps\"}");
        auto c = sic::combine({a, same, nullptr});
        check(c && c->toJSON(true).serialise() == a->toJSON(true).serialise(), "members that give the same information: that information, the AMBR is not added up");
    }
    {   /* audio and video, as the clause of the example has them */
        auto audio = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000", ",\"qosRef\":\"audio\"") + "},\"mbsSessionAmbr\":\"2 Mbps\"}");
        auto video = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002", ",\"qosRef\":\"video\"") + "},\"mbsSessionAmbr\":\"8 Mbps\"}");
        auto c = sic::combine({audio, video});
        check(c != nullptr, "audio and video members: a combination");
        if (c) {
            check(c->getMbsMediaComps().size() == 2, "the media components of both members are there");
            const auto *a = compOf(c, "1");
            const auto *v = compOf(c, "2");
            check(a && a->getQosRef() && a->getQosRef().value() == "audio", "component 1 is the audio component");
            check(v && v->getQosRef() && v->getQosRef().value() == "video", "component 2 is the video component");
            check(c->getMbsSessionAmbr() == std::optional<std::string>("10000000 bps"), "the AMBR is the sum of the AMBRs that the members require (2 Mbps and 8 Mbps)");
        }
    }
    {   /* a number that two different components have */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "}}");
        auto b = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5002") + "}}");
        auto c = sic::combine({a, b});
        check(c && c->getMbsMediaComps().size() == 2, "two different components that have the number 1: both are there");
        if (c) {
            const auto *first = compOf(c, "1");
            const auto *second = compOf(c, "2");
            check(first && first->getMbsMedCompNum() == 1 && flowHas(first, "5000"),
                  "the component of the first member keeps its number");
            check(second && second->getMbsMedCompNum() == 2 && flowHas(second, "5002"),
                  "the component of the second member gets the next number that is free, in the key of the map and in mbsMedCompNum");
            check(c->getMbsSessionAmbr() == std::nullopt, "no member gave an AMBR: none is given");
        }
    }
    {   /* the same component in two members */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "}}");
        auto b = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "," + comp(2, "232.1.1.1 5002") + "}}");
        auto c = sic::combine({a, b});
        check(c && c->getMbsMediaComps().size() == 2, "a component that two members give in the same form is there once");
    }
    {   /* the same component under another number */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "}}");
        auto b = info("{\"mbsMediaComps\":{" + comp(7, "232.1.1.1 5000") + "}}");
        auto c = sic::combine({a, b});
        check(c && c->getMbsMediaComps().size() == 1, "the same component under another number is there once");
    }
    {   /* the reservation priority */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "},\"mbsSdfResPrio\":\"PRIO_1\"}");
        auto b = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002") + "},\"mbsSdfResPrio\":\"PRIO_5\"}");
        auto c = sic::combine({a, b});
        check(c && !c->getMbsSdfResPrio().has_value(), "different priorities of the members: none at the level of the session");
        if (c) {
            const auto *first = compOf(c, "1");
            const auto *second = compOf(c, "2");
            check(first && first->getMbsSdfResPrio() && first->getMbsSdfResPrio().value()->toJSON(true).serialise() == "\"PRIO_1\"", "the component of the first member has the priority of the first member");
            check(second && second->getMbsSdfResPrio() && second->getMbsSdfResPrio().value()->toJSON(true).serialise() == "\"PRIO_5\"", "the component of the second member has the priority of the second member");
        }
        auto own = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002", ",\"mbsSdfResPrio\":\"PRIO_9\"") + "},\"mbsSdfResPrio\":\"PRIO_5\"}");
        auto d = sic::combine({a, own});
        const auto *kept = d ? compOf(d, "2") : nullptr;
        check(kept && kept->getMbsSdfResPrio() && kept->getMbsSdfResPrio().value()->toJSON(true).serialise() == "\"PRIO_9\"", "a component that has a priority of its own keeps it");

        auto e1 = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "},\"mbsSdfResPrio\":\"PRIO_3\"}");
        auto e2 = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002") + "},\"mbsSdfResPrio\":\"PRIO_3\"}");
        auto e = sic::combine({e1, e2});
        check(e && e->getMbsSdfResPrio() && e->getMbsSdfResPrio().value()->toJSON(true).serialise() == "\"PRIO_3\"", "the same priority of all members stays at the level of the session");
    }
    {   /* the AMBR */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "},\"mbsSessionAmbr\":\"2 Mbps\"}");
        auto b = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002") + "}}");
        auto c = sic::combine({a, b});
        check(c && c->getMbsSessionAmbr() == std::nullopt, "a member that requires no AMBR: none is required of the whole");
        auto f = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "},\"mbsSessionAmbr\":\"1.5 Gbps\"}");
        auto g = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002") + "},\"mbsSessionAmbr\":\"500 Mbps\"}");
        auto h = sic::combine({f, g});
        check(h && h->getMbsSessionAmbr() == std::optional<std::string>("2000000000 bps"), "AMBRs in different units are added up (1.5 Gbps and 500 Mbps)");
    }
    {   /* the application identifier */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "}}");
        auto b = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002") + "},\"afAppId\":\"app-1\"}");
        auto c = sic::combine({a, b});
        check(c && c->getAfAppId() == std::optional<std::string>("app-1"), "the application identifier that a member gave is kept");
    }
    {   /* the order of the members and the members that gave none */
        auto a = info("{\"mbsMediaComps\":{" + comp(1, "232.1.1.1 5000") + "},\"mbsSessionAmbr\":\"2 Mbps\"}");
        auto b = info("{\"mbsMediaComps\":{" + comp(2, "232.1.1.1 5002") + "},\"mbsSessionAmbr\":\"8 Mbps\"}");
        auto c = sic::combine({nullptr, a, nullptr, b});
        check(c && c->getMbsMediaComps().size() == 2 && c->getMbsSessionAmbr() == std::optional<std::string>("10000000 bps"), "a member that gave none adds nothing and takes nothing away");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
