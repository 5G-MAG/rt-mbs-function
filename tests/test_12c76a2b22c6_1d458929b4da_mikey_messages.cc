/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the MIKEY messages of the MSK and the MTK, unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Cases 12c76a2b22c6 and 1d458929b4da, the MBS Security Function takes the role of the BM-SC: the MSK reaches the UE in a MIKEY message under the MUK, and the
 * MTK reaches the UE in a MIKEY message under the MSK.
 *
 * TS 33.501 V19.7.0 clause W.4.1.3: “MBSSF takes the role of the BM-SC in TS 33.246 [102].”
 *
 * TS 33.246 V19.0.0 clause 6.4.2: “MSKs shall be carried in MIKEY messages.”
 *
 * TS 33.246 V19.0.0 clause 6.4.2: “The messages use the MUK shared between the BM-SC and the UE as the pre-shared secret in MIKEY.”
 *
 * TS 33.246 V19.0.0 clause 6.4.2: “Once the MSK is in place in the UE, the UE can make use of the MTK messages sent by the BM-SC over MBMS bearer. The MTK is carried in messages conforming to the structure defined by MIKEY and use the MSK as the pre-shared secret.”
 *
 * TS 33.246 V19.0.0 clause 6.4.3: “The counter shall be increased by one for each MSK message sent from the BM-SC to the UE even in case BM-SC retransmits a previously sent MSK message.”
 *
 * TS 33.246 V19.0.0 clause 6.4.4: “For MSK delivery the EXT includes the Key Domain ID and a Key Type ID sub-payload.”
 *
 * TS 33.246 V19.0.0 clause 6.4.4: “For MTK delivery the EXT includes the Key Domain ID and two Key Type ID sub-payloads.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “Only one MSK key shall be transported in the KEMAC payload.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “For a specific MSK (identified by the MSK ID including the Key Number part) within an MBMS streaming or download session, the same MIKEY-RAND shall be used in MSK delivery messages for all UEs.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “IDi is the ID (i.e. FQDN) of the BM-SC (i.e. NAF-ID without the Ua security protocol identifier) and IDr is the ID of the UE's username (i.e. B-TID).”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The Type subfield shall be set to value 2 (=TEK) in the KEMAC payload in all MSK delivery messages.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The KV (Key validity period) subfield shall be set to value 2 (=Interval) in the KEMAC payload in all MSK delivery messages.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The BM-SC shall never set SEQu to its maximum possible value.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The use of NULL algorithm in the MAC alg field is not allowed.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The #CS field shall be set to one, and CS ID map info shall be present in the MSK message.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The CS ID map type subfield shall be set to “SRTP-ID” as defined in RFC 4563 [16].”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The SP payload shall be used only with streaming services.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The #CS field shall be set to zero, and no CS ID map info shall be present in the MSK message.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “The SP payload shall not be included in the MSK messages.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.1: “An SRTP key derivation rate of zero shall be used.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.2: “The UE shall use the same CSB ID in the verification messages as received in the MSK delivery message.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.3: “The #CS field shall be set to zero, and no CS ID map info shall be present in the MTK message.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.3: “Neither shall the SP payload be included in MTK messages.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.3: “The KV (Key validity period) subfield shall be set to NULL in the KEMAC payload when MTK is transported.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.3: “The Type subfield shall be set to value 3 (=TEK + salt) in the KEMAC payload in all MTK delivery messages for streaming services.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.3: “A 112 bit salt shall be added to the KEMAC payload in addition to the MTK.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.3: “The Type subfield shall be set to value 0 (=TGK) in the KEMAC payload in all MTK delivery messages for download services.”
 *
 * TS 33.246 V19.0.0 clause 6.4.5.3: “No salt shall be added to the KEMAC payload.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.1B: “The BM-SC Key Distribution function performs this by running MSK delivery procedure for each MSK, where the Key Validity data is set to invalid value (see clause 6.3.2.3), i.e. SEQl is greater than SEQu.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.2.4: “The Key Number part of the MSK ID in the extension payload of the MIKEY message shall be set to 0x0 to indicate that the UE should request for current MSK from the BM-SC.”
 *
 * TS 33.246 V19.0.0 clause 6.3.2.2.4: “The BM-SC shall not set the V-bit in the common header when initiating the BM-SC solicited pull procedure.”
 *
 * There is no official test vector for these messages. The expected octets below were built by tests/data/mikey_known_answers.py, which writes the
 * payloads of RFC 3830 and RFC 4563 byte by byte with struct, derives the keys with hashlib and hmac (the PRF and the key derivation of RFC 3830, sections 4.1.2
 * and 4.1.4) and encrypts the key data with the openssl tool in AES counter mode (section 4.2.3), so that no line of the module is shared with them. The module did not have a MIKEY
 * message before (git grep of mikey gave nothing). */

#include <cstdio>
#include <string>

#include "Crypto.hh"
#include "KeyStore.hh"
#include "Mikey.hh"

using namespace com::fiveg_mag::ref_tools::mbssf;
using namespace com::fiveg_mag::ref_tools::mbssf::mikey;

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

static Bytes hex(const char *text) { return crypto::fromHex(text).value(); }

static const char *const k_msk_streaming =
    "010015800102030401000011223344000000000503000b000300f1100104123400070b02000000050610a0a1a2a3a4a5"
    "a6a7a8a9aaabacadaeaf06000010626d73632e6578616d706c652e6f72670a000019627469642d31323334406273662e"
    "6578616d706c652e6f7267010000002200010101011002010303011404010e0501000601000701010801010a01010d02"
    "00010001001a7de53a72bc799654e5b04900c5641718a258c0e5760406623eb8019074fe43c8f7c0c4f23ef2a20e60b4"
    "cf0c974eaa";
static const char *const k_msk_download =
    "010015000102030400010503000b000300f1100104123400070b02000000050610a0a1a2a3a4a5a6a7a8a9aaabacadae"
    "af06000010626d73632e6578616d706c652e6f726701000019627469642d31323334406273662e6578616d706c652e6f"
    "72670001001a7de53a72bc799654e5b04900c5641718a258c0e5760406623eb801c029d92a60e6ae9b20b3f5ae6e8c1c"
    "a35f325a6e";
static const char *const k_pull =
    "010015000102030400010503000b000300f1100104123400000b02000000050610a0a1a2a3a4a5a6a7a8a9aaabacadae"
    "af06000010626d73632e6578616d706c652e6f726701000019627469642d31323334406273662e6578616d706c652e6f"
    "72670001000001db2710d611d13391a6b6ef46bc4a8b9875e98c86";
static const char *const k_mtk_streaming =
    "010015000a0b0c0d00010503000f000300f11001041234000702020009010200000003000100246e74a034dfd5772749"
    "9c7025d09285c6756fca182efdae186e94c1048659642ed9cdfa7801f324367518d2a1bee718bf5f887881053a5d32de";
static const char *const k_mtk_download =
    "010015000a0b0c0d00010503000f000300f11001041234000702020009010200000003000100146e44a034dfd5772749"
    "9c7025d09285c6756fca1801ba205ed358bd41cda6953e226bd0dbf22d9a6506";
static const char *const k_verification =
    "0101050001020304000106020000000509000019627469642d31323334406273662e6578616d706c652e6f72670001f0"
    "e410be4c747d1bd7dc8ef3140e00d31f2f2996";
static const char *const k_prf_40 =
    "34a68ab4b86e94317ac2b16b48c26097c1e43ad7e8414091f984852daecff350";
static const char *const k_keys_muk =
    "b765e64855e12512ab58736f3ebdbafd1cdc73d9618792cb64bcae2b1ac5ed2dda2cb6b618f4b0fb26f65f38310e9e54"
    "4ae3";

static Bytes seq(int from, std::size_t n)
{
    Bytes b(n);
    for (std::size_t i = 0; i < n; i++) b[i] = static_cast<std::uint8_t>(from + i);
    return b;
}

static MskMessage mskMessage(bool streaming)
{
    MskMessage m;
    m.csbId = 0x01020304;
    m.ackRequested = streaming;
    m.counter = 5;
    m.domain = KeyDomainId::fromBytes(hex("00f110")).value();
    m.mskId = MskId{0x1234, 7};
    m.rand = seq(0xa0, 16);
    m.idInitiator = "bmsc.example.org";
    m.idResponder = "btid-1234@bsf.example.org";
    m.msk = seq(0x10, 16);
    m.seqLower = 0;
    m.seqUpper = 0xFFFE;
    if (streaming) {
        m.streaming = SrtpSession{0, 0x11223344, 0};
        SrtpPolicy policy;
        policy.policyNo = 0;
        policy.params = {{0, {1}}, {1, {0x10}}, {2, {3}}, {3, {0x14}}, {4, {0x0e}}, {5, {0}}, {6, {0}}, {7, {1}}, {8, {1}}, {10, {1}}, {13, {0, 1}}};
        m.policy = policy;
    }
    return m;
}

static MtkMessage mtkMessage(bool streaming)
{
    MtkMessage m;
    m.csbId = 0x0a0b0c0d;
    m.counter = 3;
    m.domain = KeyDomainId::fromBytes(hex("00f110")).value();
    m.mskId = MskId{0x1234, 7};
    m.mtkId = 9;
    m.mtk = seq(0x30, 16);
    if (streaming) m.salt = seq(0x50, 14);
    return m;
}

int main()
{
    const Bytes muk = seq(0x40, 32);
    const Bytes msk = seq(0x10, 16);
    const Bytes rand = seq(0xa0, 16);

    /* The key derivation: the PRF over a key of two blocks, and the three keys of a message. */
    check(crypto::toHex(prf(seq(0, 40), crypto::view(std::string("label-of-the-prf")), 32)) == k_prf_40, "the default PRF of MIKEY over a key of two 256 bit blocks");
    const MessageKeys keys = deriveKeys(muk, 0x01020304, rand);
    check(crypto::toHex(keys.encryption) + crypto::toHex(keys.authentication) + crypto::toHex(keys.salt) == k_keys_muk,
          "the encryption key, the authentication key and the salt that MIKEY derives from the pre-shared key");

    /* The MSK message of a streaming service. */
    const auto streaming = buildMskMessage(mskMessage(true), muk);
    check(streaming.has_value() && crypto::toHex(*streaming) == k_msk_streaming, "the MSK message of a streaming service, octet for octet");
    if (streaming) {
        check((*streaming)[0] == 1 && (*streaming)[1] == 0 && ((*streaming)[3] & 0x80) != 0, "version 1, data type 0, the V bit set when an answer is wanted");
        check((*streaming)[2] == PAYLOAD_GENERAL_EXTENSION, "the EXT payload follows the common header");
        check((*streaming)[8] == 1 && (*streaming)[9] == CS_MAP_SRTP_ID, "one crypto session, and the CS ID map type SRTP-ID");
        /* HDR 8+2+9, EXT 4+5+6, TS 6, RAND 18, IDi 4+16, IDr 4+25, SP 5+34, KEMAC 4+26+1+20 */
        check(streaming->size() == 19 + 15 + 6 + 18 + 20 + 29 + 39 + 51, "HDR, EXT, TS, RAND, IDi, IDr, SP and KEMAC, and nothing else");
        std::string why;
        const auto opened = openMskMessage(*streaming, muk, &why);
        check(opened.has_value(), "the UE reads the MSK message: " + why);
        if (opened) {
            check(opened->msk == msk && opened->seqLower == 0 && opened->seqUpper == 0xFFFE, "with the MSK, SEQl and SEQu that were sent");
            check(opened->domain.bytes() == hex("00f110") && opened->mskId.keyGroup == 0x1234 && opened->mskId.keyNumber == 7, "the Key Domain ID and the MSK ID");
            check(opened->rand == rand && opened->csbId == 0x01020304 && opened->counter == 5, "the MIKEY-RAND, the CSB ID and the counter");
            check(opened->idInitiator == "bmsc.example.org" && opened->idResponder == "btid-1234@bsf.example.org", "IDi is the FQDN of the BM-SC and IDr the B-TID");
            check(opened->streaming && opened->streaming->ssrc == 0x11223344 && opened->policy && opened->policy->params.size() == 11, "the crypto session and the SRTP policy");
            check(opened->ackRequested, "and the wish for an answer");
        }
        const auto wrong_key = openMskMessage(*streaming, seq(0x41, 32));
        check(!wrong_key.has_value(), "another MUK does not open it");
        bool any_flip_accepted = false;
        for (std::size_t i = 0; i < streaming->size(); i++) {
            Bytes bad = *streaming;
            bad[i] ^= 0x01;
            if (openMskMessage(bad, muk).has_value()) any_flip_accepted = true;
        }
        check(!any_flip_accepted, "no message with one bit changed is accepted");
        Bytes cut(streaming->begin(), streaming->end() - 1);
        check(!openMskMessage(cut, muk).has_value() && !openMskMessage(Bytes(), muk).has_value(), "a message that is cut short is not accepted");
        const auto peeked = peek(*streaming);
        check(peeked && peeked->dataType == 0 && peeked->csbId == 0x01020304 && peeked->idResponder == "btid-1234@bsf.example.org" && peeked->mskId &&
              peeked->mskId->keyNumber == 7 && peeked->counter == 5, "the identity of the UE and the keys are read before the MUK is looked up");
    }

    /* The MSK message of a download service. */
    const auto download = buildMskMessage(mskMessage(false), muk);
    check(download.has_value() && crypto::toHex(*download) == k_msk_download, "the MSK message of a download service, octet for octet");
    if (download) {
        check((*download)[8] == 0 && (*download)[9] == CS_MAP_EMPTY && ((*download)[3] & 0x80) == 0, "no crypto session, the Empty map, no wish for an answer");
        const auto opened = openMskMessage(*download, muk);
        check(opened && opened->msk == msk && !opened->streaming && !opened->policy, "read back, without a crypto session and without an SP payload");
    }

    /* What the builder refuses. */
    {
        MskMessage m = mskMessage(true);
        m.seqUpper = 0xFFFF;
        check(!buildMskMessage(m, muk), "SEQu is never the largest value");
        m = mskMessage(true); m.seqLower = 1; m.seqUpper = 0;
        const auto invalid = buildMskMessage(m, muk);
        const auto invalid_read = invalid ? openMskMessage(*invalid, muk) : std::nullopt;
        check(invalid_read && invalid_read->seqLower == 1 && invalid_read->seqUpper == 0, "SEQl above SEQu is allowed: it is how a key is made invalid");
        m = mskMessage(true); m.msk = seq(0, 15);
        check(!buildMskMessage(m, muk), "an MSK has 16 octets");
        m = mskMessage(true); m.rand = seq(0, 8);
        check(!buildMskMessage(m, muk), "a MIKEY-RAND has 16 octets");
        m = mskMessage(false); m.policy = SrtpPolicy::streamingDefault();
        check(!buildMskMessage(m, muk), "no SP payload for a download service");
        m = mskMessage(true); m.mskId = MskId{0x1234, 0}; m.msk.clear(); m.ackRequested = true;
        check(!buildMskMessage(m, muk), "no V bit in a solicited pull message");
        m = mskMessage(true); m.mskId = MskId{0x1234, 0};
        check(!buildMskMessage(m, muk), "no key in a solicited pull message");
    }

    /* The BM-SC solicited pull message: the Key Number zero and a KEMAC payload without a key. */
    {
        MskMessage m = mskMessage(false);
        m.mskId = MskId{0x1234, 0};
        m.msk.clear();
        m.ackRequested = false;
        const auto pull = buildMskMessage(m, muk);
        check(pull.has_value() && crypto::toHex(*pull) == k_pull, "the solicited pull message, octet for octet");
        if (pull) {
            const auto opened = openMskMessage(*pull, muk);
            check(opened && opened->mskId.isCurrent() && opened->msk.empty() && !opened->ackRequested, "read back: the current MSK is asked for, and there is no key");
        }
    }

    /* The MTK messages. */
    const auto mtk_streaming = buildMtkMessage(mtkMessage(true), msk, rand);
    check(mtk_streaming.has_value() && crypto::toHex(*mtk_streaming) == k_mtk_streaming, "the MTK message of a streaming service, octet for octet");
    if (mtk_streaming) {
        check((*mtk_streaming)[8] == 0 && (*mtk_streaming)[9] == CS_MAP_EMPTY, "no crypto session and the Empty map");
        const auto opened = openMtkMessage(*mtk_streaming, msk, rand);
        check(opened && opened->mtk == seq(0x30, 16) && opened->salt && *opened->salt == seq(0x50, 14), "the UE reads the MTK and its 112 bit salt");
        check(opened && opened->mtkId == 9 && opened->mskId.keyGroup == 0x1234 && opened->mskId.keyNumber == 7 && opened->counter == 3 && opened->csbId == 0x0a0b0c0d,
              "with the MTK ID, the MSK ID that protects it, and the counter");
        check(!openMtkMessage(*mtk_streaming, seq(0x11, 16), rand) && !openMtkMessage(*mtk_streaming, msk, seq(0xa1, 16)), "another MSK, or another MIKEY-RAND, does not open it");
        check(!openMskMessage(*mtk_streaming, msk), "and it is not an MSK message");
        const auto peeked = peek(*mtk_streaming);
        check(peeked && peeked->mtkId == 9 && peeked->mskId && peeked->mskId->keyNumber == 7 && !peeked->rand && !peeked->idResponder, "an MTK message has no RAND and no identity");
        bool any_flip_accepted = false;
        for (std::size_t i = 0; i < mtk_streaming->size(); i++) {
            Bytes bad = *mtk_streaming;
            bad[i] ^= 0x80;
            if (openMtkMessage(bad, msk, rand).has_value()) any_flip_accepted = true;
        }
        check(!any_flip_accepted, "no MTK message with one bit changed is accepted");
    }
    const auto mtk_download = buildMtkMessage(mtkMessage(false), msk, rand);
    check(mtk_download.has_value() && crypto::toHex(*mtk_download) == k_mtk_download, "the MTK message of a download service, octet for octet");
    if (mtk_download) {
        const auto opened = openMtkMessage(*mtk_download, msk, rand);
        check(opened && opened->mtk == seq(0x30, 16) && !opened->salt, "the MTK without a salt");
        check(mtk_download->size() + 16 == mtk_streaming->size(), "a streaming MTK message is the 2 octet salt length and the 14 octet salt longer");
    }
    {
        MtkMessage m = mtkMessage(true);
        m.salt = seq(0, 13);
        check(!buildMtkMessage(m, msk, rand), "the salt has 112 bits");
        m = mtkMessage(true); m.mtk = seq(0, 17);
        check(!buildMtkMessage(m, msk, rand), "an MTK has 16 octets");
    }

    /* The verification message of the UE: the same CSB ID, no crypto session, the MAC over the message and the identities and the timestamp. */
    {
        const MskMessage sent = mskMessage(true);
        const auto reply = buildVerificationMessage(sent, muk);
        check(reply.has_value() && crypto::toHex(*reply) == k_verification, "the verification message, octet for octet");
        if (reply) {
            std::string why;
            check(checkVerification(*reply, sent, muk, &why), "the BM-SC accepts it: " + why);
            check((*reply)[1] == DATA_PSK_VERIFICATION && (*reply)[8] == 0 && (*reply)[9] == CS_MAP_EMPTY, "data type 1, no crypto session, the Empty map");
            MskMessage other = sent;
            other.counter = 6;
            check(!checkVerification(*reply, other, muk), "not for another message (another counter)");
            other = sent; other.csbId = 0x01020305;
            check(!checkVerification(*reply, other, muk), "not for another CSB ID");
            check(!checkVerification(*reply, sent, seq(0x41, 32)), "not under another MUK");
            other = sent; other.idInitiator = "other.example.org";
            check(!checkVerification(*reply, other, muk), "and the MAC covers the identity of the BM-SC");
            bool any_flip_accepted = false;
            for (std::size_t i = 0; i < reply->size(); i++) {
                Bytes bad = *reply;
                bad[i] ^= 0x01;
                if (checkVerification(bad, sent, muk)) any_flip_accepted = true;
            }
            check(!any_flip_accepted, "no verification message with one bit changed is accepted");
        }
    }

    /* The policy of a streaming service. */
    {
        const SrtpPolicy policy = SrtpPolicy::streamingDefault(4);
        bool rate_zero = false, roc_rate = false;
        for (const auto &[type, value] : policy.params) {
            if (type == SRTP_KEY_DERIVATION_RATE && value == Bytes{0}) rate_zero = true;
            if (type == SRTP_ROC_TRANSMISSION_RATE && value == Bytes{0, 4}) roc_rate = true;
        }
        check(rate_zero, "the default policy signals a key derivation rate of zero");
        check(roc_rate, "and the ROC transmission rate explicitly");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
