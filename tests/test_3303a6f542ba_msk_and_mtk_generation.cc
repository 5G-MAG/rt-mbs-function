/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: generation and rotation of the MSK and the MTK, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Case 3303a6f542ba (and 0a6439b11b51), the MBS Security Function of the MBSF: it creates the keys of an MBS session.
 *
 * TS 33.501 V19.7.0 clause W.4.1.2: “If security protection to be applied, then the MBSF shall create the multicast session security context by generating the MSK and its key ID for a MBS session.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1: “Key Domain ID = MCC || MNC and is 3 bytes long.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1: “MSK ID is 4 bytes long and with byte 0 and 1 containing the Key Group part, and byte 2 and 3 containing the Key Number part.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1: “The Key Number part value zero (0x0) is reserved for special use to denote the current MSK.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1: “The Key Group part value zero (0x0) is not allowed as it is reserved for future use.”
 *
 * TS 33.246 V19.0.0 clause 6.3.3.1: “MTK ID is 2 bytes long sequence number and is used to distinguish MTKs that have the same Key Domain ID and MSK ID.”
 *
 * TS 33.246 V19.0.0 clause 6.3.3.1: “Every time a MSK with a new MSK ID is taken into use by the BM-SC, the MTK ID of the first MTK sent by the BM-SC protected by that MSK shall be set to an initial value greater than zero chosen by the BM-SC.”
 *
 * TS 33.246 V19.0.0 clause 6.3.3.1: “The MTK ID that will be used in a next MTK update needs to be greater than the previously used MTK-ID.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The BM-SC shall never set SEQu to its maximum possible value.”
 *
 * TS 29.571 V19.8.0 clause 5.9.4.13: “It shall be encoded as a string with format "byte" as defined in OpenAPI Specification [3], i.e. base64-encoded characters, representing the MSK ID (encoded in 4 bytes).”
 *
 * TS 33.246 V19.0.0 clause 6.4.3: “The counter shall be increased by one for each new MTK message created in the BM-SC.”
 *
 * TS 33.246 V19.0.0 clause 6.4.3: “The counter in the TS field shall be reset for MTK transport messages when the MSK is updated.”
 *
 * TS 29.571 V19.8.0 clause 5.9.4.13: “representing the MSK (encoded in 16 bytes)”
 *
 * TS 33.246 V19.0.0 clause 6.5.3: “If the MGV-F receives an MSK and already contains two other MSKs under the same Key Domain ID and Key Group part, then the UE shall keep the newer and delete the older of these two MSKs.”
 *
 * The module did not exist: there was no key, no key identifier and no rotation anywhere in the MBSF (git grep of mssf, msk, mtk gave nothing).
 * The MSK of 16 octets and the MTK of 16 octets are those of TS 29.571 clause 5.9.4.13, and the two newest MSKs of a Key Group are the two that a UE keeps. */

#include <chrono>
#include <cstdio>
#include <set>
#include <string>

#include "Crypto.hh"
#include "KeyStore.hh"

using namespace com::fiveg_mag::ref_tools::mbssf;
using std::chrono::seconds;
using Clock = std::chrono::system_clock;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        std::printf("FAIL: %s\n", what.c_str());
    }
}

int main()
{
    const auto t0 = Clock::time_point(seconds(1'800'000'000));

    /* Key Domain ID = MCC || MNC, three octets. */
    const auto dom = KeyDomainId::fromPlmn("001", "01");
    check(dom.has_value() && dom->bytes().size() == 3, "the Key Domain ID of 001 01 is three octets");
    check(dom && crypto::toHex(dom->bytes()) == "00f110", "MCC 001, MNC 01 is coded as the PLMN identity: 00 f1 10");
    const auto dom3 = KeyDomainId::fromPlmn("262", "123");
    check(dom3 && crypto::toHex(dom3->bytes()) == "623221", "a three digit MNC is coded in full: 262 123 is 62 32 21");
    check(!KeyDomainId::fromPlmn("26", "01") && !KeyDomainId::fromPlmn("2621", "01") && !KeyDomainId::fromPlmn("262", "1")
          && !KeyDomainId::fromPlmn("262", "1234") && !KeyDomainId::fromPlmn("26a", "01"),
          "an MCC is three digits and an MNC two or three, all of them digits");
    check(KeyDomainId::fromBytes(crypto::view(std::string("abc"))).has_value() && !KeyDomainId::fromBytes(crypto::view(std::string("ab"))).has_value(),
          "a Key Domain ID read from octets has to be three of them");

    /* MSK ID = Key Group part (octets 0 and 1) and Key Number part (octets 2 and 3). */
    const MskId id{0x1234, 0x0007};
    check(crypto::toHex(id.bytes()) == "12340007", "the MSK ID is the Key Group then the Key Number, big endian");
    const auto back = MskId::fromBytes(id.bytes());
    check(back && back->keyGroup == 0x1234 && back->keyNumber == 7, "the MSK ID is read back");
    check(!MskId::fromBytes(crypto::view(std::string("abc"))), "an MSK ID is four octets");
    check(!MskId::fromBytes(*crypto::fromHex("00000001")), "a Key Group of zero is not allowed");
    check(MskId{0x1234, 0}.isCurrent() && !id.isCurrent(), "a Key Number of zero denotes the current MSK");
    check(crypto::base64Encode(id.bytes()) == "EjQABw==", "its base64 form, as TS 29.571 and TS 26.346 carry it");

    /* The keys of one MBS session. */
    KeyStore store;
    KeyPolicy policy;
    policy.mskLifetime = seconds(3600);
    policy.mtkLifetime = seconds(60);
    KeyContext &ctx = store.create("tmgi-0001", *dom, policy, t0);

    const Msk msk1 = ctx.currentMsk();
    check(msk1.key.size() == 16, "an MSK is 16 octets");
    check(msk1.id.keyGroup != 0, "the key group of the session is not zero");
    check(msk1.id.keyNumber != 0, "a stored MSK has a key number of its own, not the 'current' number zero");
    check(msk1.domain.bytes() == dom->bytes(), "the key domain of the session is the one it was created with");
    check(msk1.rand.size() == 16, "the MIKEY-RAND kept with the MSK is 128 bits");
    check(msk1.expiresAt && *msk1.expiresAt == t0 + seconds(3600), "the MSK expires at the end of its lifetime");
    check(msk1.seqUpper != 0xFFFF && msk1.seqLower < policy.firstMtkId && policy.firstMtkId <= msk1.seqUpper,
          "the key validity data admits the first MTK ID and never has SEQu at its maximum");

    const Mtk mtk1 = ctx.currentMtk();
    check(mtk1.key.size() == 16 && mtk1.salt.size() == 14, "an MTK is 16 octets, with the 112 bit salt that streaming needs");
    check(mtk1.id == policy.firstMtkId && mtk1.id > 0, "the first MTK ID is greater than zero");
    check(mtk1.msk.bytes() == msk1.id.bytes(), "the MTK is protected by the current MSK");

    check(ctx.findMsk(MskId{msk1.id.keyGroup, 0}) && ctx.findMsk(MskId{msk1.id.keyGroup, 0})->id.bytes() == msk1.id.bytes(),
          "a request for the Key Number zero gets the current MSK");
    check(!ctx.findMsk(MskId{static_cast<std::uint16_t>(msk1.id.keyGroup + 1), 0}), "another key group is not this session's");

    /* The MSK is rotated: a new key number, a new key, a new MIKEY-RAND, and the MTK ID starts again. */
    const Msk first = msk1;
    ctx.rotateMtk(t0 + seconds(10));
    const Msk &msk2 = ctx.rotateMsk(t0 + seconds(20));
    check(msk2.id.keyGroup == first.id.keyGroup, "an MSK of a session stays in its key group");
    check(msk2.id.keyNumber == first.id.keyNumber + 1, "the key number goes up by one");
    check(msk2.key != first.key && msk2.rand != first.rand, "a new MSK has its own key and its own MIKEY-RAND");
    check(ctx.currentMtk().id == policy.firstMtkId && ctx.currentMtk().msk.bytes() == msk2.id.bytes(),
          "the first MTK under a new MSK has the initial MTK ID");
    check(ctx.currentMtk().key != mtk1.key, "and a key of its own");
    check(ctx.currentMtk().counter == 1, "the counter of the MIKEY messages of the MTK starts again with the new MSK");
    check(ctx.findMsk(first.id) && ctx.findMsk(first.id)->key == first.key, "the previous MSK can still be requested by its number");
    ctx.rotateMsk(t0 + seconds(30));
    check(!ctx.findMsk(first.id), "only the two newest MSKs are kept, as many as a UE keeps");

    /* The MTK is rotated: the MTK ID goes up, and the key is new. */
    KeyContext &ctx2 = store.create("tmgi-0002", *dom, policy, t0);
    check(ctx2.currentMsk().id.keyGroup != ctx.currentMsk().id.keyGroup, "two sessions do not share a key group");
    const Mtk a = ctx2.currentMtk();
    const bool msk_rotated = ctx2.rotateMtk(t0 + seconds(60));
    const Mtk &b = ctx2.currentMtk();
    check(!msk_rotated, "an MTK is rotated without rotating the MSK");
    check(b.id > a.id && b.id == a.id + 1, "the MTK ID is greater than the previous one");
    check(b.key != a.key && b.salt != a.salt, "the MTK key and salt are new");
    check(b.msk.bytes() == a.msk.bytes(), "under the same MSK");
    check(a.counter == 1 && b.counter == a.counter + 1, "the counter of the MIKEY message goes up by one for each new MTK, from one");

    std::set<std::string> keys;
    for (int i = 0; i < 50; i++) { ctx2.rotateMtk(t0 + seconds(61 + i)); keys.insert(crypto::toHex(ctx2.currentMtk().key)); }
    check(keys.size() == 50, "the generated keys do not repeat");

    /* An MTK ID of at most 0xFFFE: the MSK is rotated when they are used up, so that the MTK ID stays below SEQu. */
    KeyPolicy tight;
    tight.firstMtkId = 0xFFFC;
    KeyContext &ctx3 = store.create("tmgi-0003", *dom, tight, t0);
    check(ctx3.currentMtk().id == 0xFFFC && ctx3.currentMsk().seqUpper == 0xFFFE, "an MTK ID up to 0xFFFE is admitted");
    check(!ctx3.rotateMtk(t0) && ctx3.currentMtk().id == 0xFFFD, "the next MTK ID under the same MSK");
    check(!ctx3.rotateMtk(t0) && ctx3.currentMtk().id == 0xFFFE, "the last MTK ID that SEQu admits");
    const std::uint16_t number_before = ctx3.currentMsk().id.keyNumber;
    check(ctx3.rotateMtk(t0) && ctx3.currentMsk().id.keyNumber == number_before + 1 && ctx3.currentMtk().id == 0xFFFC,
          "when the MTK IDs are used up a new MSK is taken into use and the MTK ID starts again");

    /* When the keys are due. */
    check(!ctx.mskDue(t0 + seconds(30)) && ctx.mskDue(t0 + seconds(30) + seconds(3600)), "the MSK is due at the end of its lifetime");
    check(!ctx2.mtkDue(t0 + seconds(60)) && ctx2.mtkDue(ctx2.currentMtk().createdAt + seconds(60)), "the MTK is due at the end of its lifetime");
    KeyPolicy forever;
    KeyContext &ctx4 = store.create("tmgi-0004", *dom, forever, t0);
    check(!ctx4.mskDue(t0 + seconds(1'000'000'000)) && !ctx4.mtkDue(t0 + seconds(1'000'000'000)), "without a lifetime a key is never due");

    /* A session by its identifier, and by the key it uses. */
    check(store.find("tmgi-0001") == &ctx && !store.find("tmgi-9999"), "a session is found by its identifier");
    check(store.findByMsk(*dom, ctx.currentMsk().id.keyGroup) == &ctx, "and by the Key Domain ID and the Key Group of an MSK");
    check(!store.findByMsk(*dom, 0), "key group zero belongs to nobody");
    check(store.erase("tmgi-0001") && !store.find("tmgi-0001") && !store.erase("tmgi-0001"), "a session's keys are deleted with it");

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
