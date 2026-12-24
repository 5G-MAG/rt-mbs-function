/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the multicast session security context given to the MB-SMF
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

/* Cases 684141351170, 6a5b8688d346, 7c9ddae96bdb, d727e1f7203e, dde3676feebc, fab5a1a8ca6a, 5bf4a5c95948 and 67ff2a12e218, the MBSF as the MBS security function for
 * multicast, which produces the MbsSecurityContext of an MBS Session.
 *
 * TS 23.247 V19.3.0 clause 6.13: “MBSF distributes the multicast session security context to the MB-SMF via the Nmbsmf_MBSSession_Create Request or Nmbsmf_MBSSession_Update Request message.”
 *
 * TS 23.247 V19.3.0 clause 6.13: “When the MSK needs to be updated, MBSF shall send the updated multicast session security context to the MB-SMF, and then the MB-SMF shall trigger the session update as specified in clause 7.2.6 to provide the updated multicast session security context to the UEs in the related MBS session.”
 *
 * TS 23.247 V19.3.0 clause 6.13: “The updated multicast session security context shall contain an updated MSK and may contain an updated MTK in addition.”
 *
 * TS 23.247 V19.3.0 clause 7.1.1.6: “If the MBSF acts as the MBS security function for multicast as defined in TS 33.501 [20], it may provide an updated multicast session security context for the MBS session in the Nmbsmf_MBSSession_Update Request.”
 *
 * TS 29.571 V19.8.0 clause 5.9.4.13: “MTK as defined in TS 33.246 [45]. Shall be present if available.”
 *
 * The MSK and the MTK are those that the MBSSF module has made, the Key Domain ID, the MSK ID and the MTK ID are its identifiers, and the context is given to the
 * MB-SMF as the key information of the current MSK under a name that identifies the MSK. The Create request of the session carries it, and the keys that are
 * another MSK or another MTK are given again, which the library sends as the Update of the context. A session of another service type than multicast takes none.
 *
 * The functions here are those of MbsSecurityContextRules.hh and MBSMFMBSSession::setSecurityKeys(), which hands them to the library. That the Create and the
 * Update carry them is tested in the library (the unit tests of rt-5gc-service-consumers). The timer that looks for new keys and the call at the MBS Session
 * creation (UserDataIngSession.cc) are covered by the compile and by the regression of the suite only, no test runs them with a live MB-SMF. */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <chrono>
#include <cstdio>
#include <string>

#include "mb-smf-service-consumer.h"

#include "MBSMFMBSSession.hh"
#include "MbsSecurityContextRules.hh"

namespace msc = com::fiveg_mag::ref_tools::mbsf::mbssecuritycontext;
namespace mbssf = com::fiveg_mag::ref_tools::mbssf;

/* Link seam, not test behaviour: see test_mbsmf_tmgi.cc, which explains why these five stand in for UserDataIngSession.cc here. */
MBSF_NAMESPACE_START
bool UserDataIngSession::tmgi(mb_smf_sc_tmgi_t *, const UserDataIngDistSessId &) { return true; }
void UserDataIngSession::setMBSSessionFlag(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionDeleted(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionFailureFlag(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
void UserDataIngSession::setMBSSessionUpdateResult(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
MBSF_NAMESPACE_STOP

static mbssf::Msk make_msk(std::uint16_t group, std::uint16_t number, std::uint8_t fill, std::optional<std::chrono::system_clock::time_point> expires = std::nullopt)
{
    mbssf::Msk msk;
    msk.domain = *mbssf::KeyDomainId::fromPlmn("001", "01");
    msk.id = mbssf::MskId{group, number};
    msk.key = mbssf::Bytes(16, fill);
    msk.rand = mbssf::Bytes(16, 0x77);
    msk.createdAt = std::chrono::system_clock::time_point(std::chrono::seconds(1767225600));
    msk.expiresAt = expires;
    return msk;
}

static mbssf::Mtk make_mtk(const mbssf::MskId &msk, std::uint16_t id, std::uint8_t fill)
{
    mbssf::Mtk mtk;
    mtk.id = id;
    mtk.msk = msk;
    mtk.key = mbssf::Bytes(16, fill);
    mtk.salt = mbssf::Bytes(14, 0x55);
    mtk.createdAt = std::chrono::system_clock::time_point(std::chrono::seconds(1767225700));
    return mtk;
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");

    size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

    /* The key information of the MSK and the MTK */
    const mbssf::Msk msk = make_msk(0x0102, 0x0003, 0xA1);
    const mbssf::Mtk mtk = make_mtk(msk.id, 0x0005, 0xB2);
    const auto info = msc::makeKeyInfo(msk, mtk);
    CHECK(info.has_value(), "the keys of an MSK with its MTK make a key information");
    CHECK(info->keyDomainId == msk.domain.octets, "the Key Domain ID is MCC || MNC as the MBSSF coded it");
    CHECK(info->mskId == (std::array<std::uint8_t, 4>{0x01, 0x02, 0x00, 0x03}), "the MSK ID is the Key Group and the Key Number, four bytes");
    CHECK(info->msk[0] == 0xA1 && info->msk[15] == 0xA1, "the MSK is the 16 bytes of the key");
    CHECK(info->mtkId.has_value() && *info->mtkId == (std::array<std::uint8_t, 2>{0x00, 0x05}), "the MTK ID is two bytes");
    CHECK(info->mtk.has_value() && (*info->mtk)[0] == 0xB2, "the MTK is the 16 bytes of its key");
    CHECK(!info->mskLifetime.has_value(), "an MSK that does not expire has no lifetime");

    const auto expiring = msc::makeKeyInfo(make_msk(1, 1, 1, std::chrono::system_clock::time_point(std::chrono::seconds(1767312000))), std::nullopt);
    CHECK(expiring && expiring->mskLifetime && *expiring->mskLifetime == std::chrono::system_clock::time_point(std::chrono::seconds(1767312000)), "the MSK lifetime is the end of the lifetime of the MSK");
    CHECK(expiring && !expiring->mtkId && !expiring->mtk, "with no MTK the key information has neither the MTK nor its ID, as they are present if available");

    CHECK(!msc::makeKeyInfo(msk, make_mtk(mbssf::MskId{9, 9}, 1, 1))->mtk.has_value(), "an MTK of another MSK is not given with this one");
    mbssf::Mtk short_mtk = mtk;
    short_mtk.key.resize(8);
    CHECK(!msc::makeKeyInfo(msk, short_mtk)->mtk.has_value(), "an MTK that has not the size of an MTK is not given");
    mbssf::Msk short_msk = msk;
    short_msk.key.resize(8);
    CHECK(!msc::makeKeyInfo(short_msk, mtk).has_value(), "an MSK that has not the size of an MSK gives no key information");

    /* The name in the keyList */
    CHECK(msc::keyName(*info) == "msk-01020003", "the key of the keyList is msk- and the MSK ID in hexadecimal");
    CHECK(msc::keyName(*info).size() <= 32, "and has at most the 32 characters of the key of the map");
    CHECK(msc::keyName(*msc::makeKeyInfo(make_msk(0x0102, 0x0004, 1), std::nullopt)) != msc::keyName(*info), "another MSK has another name");

    /* When the MB-SMF has to be given the keys */
    CHECK(msc::mustGive(std::nullopt, *info), "the MB-SMF that has none is given the keys");
    CHECK(!msc::mustGive(info, *info), "keys that it has are not given again");
    const auto next_mtk = msc::makeKeyInfo(msk, make_mtk(msk.id, 0x0006, 0xC3));
    CHECK(msc::mustGive(info, *next_mtk), "another MTK of the same MSK is given");
    const auto next_msk = msc::makeKeyInfo(make_msk(0x0102, 0x0004, 0xD4), make_mtk(mbssf::MskId{0x0102, 0x0004}, 1, 0xE5));
    CHECK(msc::mustGive(info, *next_msk), "another MSK, with an MTK of its own, is given");

    /* When the keys change by themselves */
    mbssf::KeyPolicy policy;
    CHECK(!msc::nextChange(msk, mtk, policy).has_value(), "keys that do not expire have no next change");
    policy.mtkLifetime = std::chrono::seconds(600);
    CHECK(msc::nextChange(msk, mtk, policy) == mtk.createdAt + std::chrono::seconds(600), "the MTK lifetime gives the next change");
    const auto msk_due = std::chrono::system_clock::time_point(std::chrono::seconds(1767225800));
    CHECK(msc::nextChange(make_msk(1, 1, 1, msk_due), mtk, policy) == msk_due, "the end of the MSK lifetime is the next change when it is earlier");
    CHECK(msc::nextChange(make_msk(1, 1, 1, std::chrono::system_clock::time_point(std::chrono::seconds(1767999999))), mtk, policy) == mtk.createdAt + std::chrono::seconds(600), "and the MTK lifetime when that is");

    /* The session that is given to the MB-SMF: a multicast session takes the keys, a broadcast session does not */
    mb_smf_sc_mbs_session_t *raw = mb_smf_sc_mbs_session_new();
    raw->service_type = MBS_SERVICE_TYPE_MULTICAST;
    /* Never destroyed, as in test_mbsmf_tmgi.cc: the destructor releases the session at the MB-SMF, which needs a running SBI client stack. */
    auto *session = new MBSF_NAMESPACE::MBSMFMBSSession(raw);
    CHECK(raw->mbs_security_context == nullptr, "precondition: a session of the library has no security context");

    CHECK(session->setSecurityKeys(*info), "a multicast session takes the keys");
    CHECK(raw->mbs_security_context && ogs_list_count(&raw->mbs_security_context->key_list) == 1, "and its context has one key information");
    auto *key = raw->mbs_security_context ? static_cast<mb_smf_sc_mbs_key_info_t*>(ogs_list_first(&raw->mbs_security_context->key_list)) : nullptr;
    CHECK(key && std::string(key->name) == "msk-01020003", "named after the MSK");
    CHECK(key && key->key_domain_id[0] == info->keyDomainId[0] && key->msk_id[1] == 0x02 && key->msk[0] == 0xA1, "with the Key Domain ID, the MSK ID and the MSK");
    CHECK(key && key->mtk_id && key->mtk_id[1] == 0x05 && key->mtk && key->mtk[0] == 0xB2, "and the MTK and its ID");
    CHECK(session->securityKeys().has_value() && *session->securityKeys() == *info, "the session knows the keys it has given");

    CHECK(!session->setSecurityKeys(*info), "the same keys are not given again");
    CHECK(session->setSecurityKeys(*next_mtk), "another MTK is given");
    key = static_cast<mb_smf_sc_mbs_key_info_t*>(ogs_list_first(&raw->mbs_security_context->key_list));
    CHECK(ogs_list_count(&raw->mbs_security_context->key_list) == 1 && key->mtk_id[1] == 0x06 && key->mtk[0] == 0xC3, "which replaces the one of before");
    CHECK(session->setSecurityKeys(*next_msk), "another MSK is given");
    key = static_cast<mb_smf_sc_mbs_key_info_t*>(ogs_list_first(&raw->mbs_security_context->key_list));
    CHECK(ogs_list_count(&raw->mbs_security_context->key_list) == 1 && std::string(key->name) == "msk-01020004" && key->msk[0] == 0xD4, "and takes the place of the MSK of before, with an MTK of its own");

    mb_smf_sc_mbs_session_t *raw_broadcast = mb_smf_sc_mbs_session_new();
    raw_broadcast->service_type = MBS_SERVICE_TYPE_BROADCAST;
    auto *broadcast = new MBSF_NAMESPACE::MBSMFMBSSession(raw_broadcast);
    CHECK(!broadcast->setSecurityKeys(*info) && raw_broadcast->mbs_security_context == nullptr, "a broadcast session has no security context to give");

    std::fprintf(stderr, "%zu/%zu checks passed\n", total - failed, total);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
