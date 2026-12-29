/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: multiplex signature unit test
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 ******************************************************************************/

/* Covers multiplexed() and multiplex_signature(). The members of a multiplex (TS 29.580 V18.8.0 table 6.2.6.2.4-1,
 * multiplexedServFlag) are put on one MB-SMF MBS Session, which is created with one set of target service areas, so they are compared on what makes a multiplex: members
 * that have the same target service areas and the same Location-dependent service flag share the session, members that say something else do not. The MBS Service Information
 * is combined (case a67404ff1a6f, see ServiceInfoCombination.hh) unless mbsf.multiplexedServiceInfo says identical: then all of it is compared. What else a member gives
 * (the FSA identifier, the restricted membership flag, the application identifier) is not compared, see test_a67404ff1a6f_multiplex_members_differ.cc.
 */

/* Case 5a15efefd53f (the multiplexedServFlag of an MBS Distribution Session, and what the members of a multiplex have in common):
 * TS 29.580 V19.6.0 Table 6.2.6.2.3-1: "multiplexedServFlag | boolean | O | 0..1 | Represents an indication that this MBS Distribution Session belongs to a multiplex, i.e. forms part of a set of MBS Distribution Sessions under the same parent MBS User Data Ingest Session with identical or empty set(s) of target service areas and multiplexed onto the same MBS Session."
 */

#include "MultiplexSignature.hh"

#include "openapi/model/MbsServiceArea.h"
#include "openapi/model/MbsServiceInfo.h"

#include <cstdio>
#include <memory>
#include <string>

using namespace fiveg_mag_reftools;
using reftools::mbsf::MBSDistributionSessionInfo;
using reftools::mbsf::MbsServiceArea;
using reftools::mbsf::MbsServiceInfo;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *what)
{
    if (ok) { g_pass++; } else { g_fail++; std::printf("FAIL: %s\n", what); }
}

static std::shared_ptr<MbsServiceArea> area(const char *tac)
{
    CJson json = CJson::parse(std::string("{\"taiList\":[{\"plmnId\":{\"mcc\":\"001\",\"mnc\":\"01\"},\"tac\":\"") + tac + "\"}]}");
    return std::make_shared<MbsServiceArea>(json, true);
}

static std::shared_ptr<MbsServiceInfo> qos(const char *ambr)
{
    auto info = std::make_shared<MbsServiceInfo>();
    info->setMbsSessionAmbr(std::string(ambr));
    return info;
}

static std::shared_ptr<MBSDistributionSessionInfo> member()
{
    return std::make_shared<MBSDistributionSessionInfo>();
}

int main()
{
    {   /* the flag */
        auto m = member();
        check(!multiplexed(m), "5a15efefd53f no flag: not a member of a multiplex");
        m->setMultiplexedServFlag(false);
        check(!multiplexed(m), "5a15efefd53f flag false: not a member");
        m->setMultiplexedServFlag(true);
        check(multiplexed(m), "5a15efefd53f flag true: a member");
    }
    {   /* the same */
        auto a = member(), b = member();
        check(multiplex_signature(a) == multiplex_signature(b), "two empty members say the same");
        a->setTgtServAreas(area("000001")); b->setTgtServAreas(area("000001"));
        a->setMbsServInfo(qos("10 Mbps")); b->setMbsServInfo(qos("10 Mbps"));
        a->setMbsFSAId(std::string("00B001")); b->setMbsFSAId(std::string("00B001"));
        a->setLocationDependent(true); b->setLocationDependent(true);
        a->setRestrictedFlag(false); b->setRestrictedFlag(false);
        check(multiplex_signature(a) == multiplex_signature(b), "5a15efefd53f the same areas, QoS, FSA, location and restriction say the same");
        a->setMultiplexedServFlag(true);
        check(multiplex_signature(a) == multiplex_signature(b), "the flag itself is not part of what is compared");
    }
    {   /* different */
        auto base = [] {
            auto m = member();
            m->setTgtServAreas(area("000001"));
            m->setMbsServInfo(qos("10 Mbps"));
            m->setMbsFSAId(std::string("00B001"));
            return m;
        };
        auto a = base();
        { auto b = base(); b->setTgtServAreas(area("000002")); check(multiplex_signature(a) != multiplex_signature(b), "5a15efefd53f another target service area differs"); }
        namespace sic = com::fiveg_mag::ref_tools::mbsf::serviceinfocombination;
        sic::mode() = sic::Mode::IDENTICAL;
        { auto b = base(); b->setMbsServInfo(qos("20 Mbps")); check(multiplex_signature(a) != multiplex_signature(b), "identical mode: another QoS differs"); }
        { auto b = base(); b->setMbsServInfo(std::nullopt); check(multiplex_signature(a) != multiplex_signature(b), "identical mode: a missing QoS differs from one given"); }
        sic::mode() = sic::Mode::COMBINE;
        { auto b = base(); b->setMbsServInfo(qos("20 Mbps")); check(multiplex_signature(a) == multiplex_signature(b), "another QoS is combined, so it is the same"); }
        { auto b = base(); b->setMbsServInfo(std::nullopt); check(multiplex_signature(a) == multiplex_signature(b), "a missing QoS is combined, so it is the same"); }
        {
            auto c = base(); auto d = base();
            auto with_app = [](const char *app) { auto info = qos("10 Mbps"); info->setAfAppId(std::string(app)); return info; };
            c->setMbsServInfo(with_app("app-1")); d->setMbsServInfo(with_app("app-2"));
            check(multiplex_signature(c) == multiplex_signature(d), "another application identifier is the same multiplex, the MBS Session takes the first");
            d->setMbsServInfo(with_app("app-1"));
            check(multiplex_signature(c) == multiplex_signature(d), "the same application identifier is the same");
        }
        check(std::string(multiplex_must_share()).find("locationDependent") != std::string::npos && std::string(multiplex_must_share()).find("mbsServInfo") == std::string::npos,
              "combine mode: the refusal names the areas and the location dependence and not the QoS");
        sic::mode() = sic::Mode::IDENTICAL;
        check(std::string(multiplex_must_share()).find("service areas, mbsServInfo") != std::string::npos, "identical mode: the refusal names the whole QoS");
        sic::mode() = sic::Mode::COMBINE;
        { auto b = base(); b->setMbsFSAId(std::string("00B002")); check(multiplex_signature(a) == multiplex_signature(b), "another FSA id is the same multiplex"); }
        { auto b = base(); b->setLocationDependent(true); check(multiplex_signature(a) != multiplex_signature(b), "location dependence differs"); }
        { auto b = base(); b->setRestrictedFlag(true); check(multiplex_signature(a) == multiplex_signature(b), "restriction is the same multiplex"); }
        { auto b = base(); b->setLocationDependent(false); check(multiplex_signature(a) == multiplex_signature(b), "location dependence false is the same as absent"); }
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
