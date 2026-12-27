#ifndef _MBSSF_MIKEY_HH_
#define _MBSSF_MIKEY_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the MIKEY messages that carry the MSK and the MTK
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "Crypto.hh"
#include "KeyStore.hh"

MBSSF_NAMESPACE_START

/** MIKEY (RFC 3830) in the pre-shared key mode, as TS 33.246 clause 6.4 uses it: the MSK message (key: the MUK), the MTK message (key: the
 *  MSK), the verification message of the UE, and the BM-SC solicited pull message. The messages are built and read here; the transport
 *  (UDP towards the UE, the MBMS bearer for the MTK) is not.
 */
namespace mikey {

/** Next payload values of RFC 3830 table 6.1.b. */
enum Payload : std::uint8_t {
    PAYLOAD_LAST = 0, PAYLOAD_KEMAC = 1, PAYLOAD_T = 5, PAYLOAD_ID = 6, PAYLOAD_V = 9, PAYLOAD_SP = 10, PAYLOAD_RAND = 11,
    PAYLOAD_GENERAL_EXTENSION = 21
};

/** Data type of the common header (RFC 3830 table 6.1.a). */
enum DataType : std::uint8_t { DATA_PSK_INIT = 0, DATA_PSK_VERIFICATION = 1, DATA_ERROR = 6 };

/** CS ID map types of the common header: SRTP-ID (RFC 3830 clause 6.1) and Empty map (RFC 4563 clause 5). */
enum CsIdMapType : std::uint8_t { CS_MAP_SRTP_ID = 0, CS_MAP_EMPTY = 1 };

/** Timestamp types of RFC 3830 table 6.6. */
enum TimestampType : std::uint8_t { TS_NTP_UTC = 0, TS_NTP = 1, TS_COUNTER = 2 };

/** The key types of the Key data sub-payload (RFC 3830 table 6.13.a) and the key validity types (table 6.13.b). */
enum KeyType : std::uint8_t { KEY_TGK = 0, KEY_TGK_SALT = 1, KEY_TEK = 2, KEY_TEK_SALT = 3 };
enum KeyValidity : std::uint8_t { KV_NULL = 0, KV_SPI = 1, KV_INTERVAL = 2 };

/** The algorithms that TS 33.246 clause 6.4.5 allows (NULL is not allowed for either of them). */
constexpr std::uint8_t ENCR_AES_CM_128 = 1;
constexpr std::uint8_t MAC_HMAC_SHA_1_160 = 1;

/** The Key ID types of the Key ID Information extension (RFC 4563 table 2). */
enum KeyIdType : std::uint8_t { KEY_ID_DOMAIN = 0, KEY_ID_MSK = 1, KEY_ID_MTK = 2 };

/** SRTP parameter types of RFC 3830 table 6.10.1.a and RFC 4771 table 2. */
enum SrtpParam : std::uint8_t {
    SRTP_ENCR_ALG = 0, SRTP_ENCR_KEY_LEN = 1, SRTP_AUTH_ALG = 2, SRTP_AUTH_KEY_LEN = 3, SRTP_SALT_KEY_LEN = 4, SRTP_PRF = 5,
    SRTP_KEY_DERIVATION_RATE = 6, SRTP_ENCRYPTION = 7, SRTCP_ENCRYPTION = 8, SRTP_AUTHENTICATION = 10, SRTP_AUTH_TAG_LEN = 11,
    SRTP_ROC_TRANSMISSION_RATE = 13
};

/** The SRTP policy of the SP payload, one list of type, length and value fields (RFC 3830 clause 6.10.1). */
struct SrtpPolicy {
    std::uint8_t policyNo = 0;
    std::vector<std::pair<std::uint8_t, Bytes>> params;

    /** The policy that streaming under TS 33.246 clause 6.4.5.1 and 6.6.2.1 needs: AES-CM with 128 bit keys and a 112 bit salt, an
     *  authentication transform of RFC 4771 (RCCm2, every packet protected, the ROC sent every \p roc_rate packets, signalled
     *  explicitly), key derivation rate zero, SRTP and SRTCP encrypted. */
    static SrtpPolicy streamingDefault(std::uint16_t roc_rate = 1);
};

/** The crypto session of a streaming service: the CS ID map info of the common header, SRTP-ID (RFC 3830 clause 6.1.1). */
struct SrtpSession {
    std::uint8_t policyNo = 0;
    std::uint32_t ssrc = 0;   //!< zero when the sender of the stream is not known to the BM-SC, RFC 3830 clause 6.1.1
    std::uint32_t roc = 0;
};

/** The content of an MSK message (TS 33.246 figure 6.5) or of the solicited pull message (the same, without a key). */
struct MskMessage {
    std::uint32_t csbId = 0;
    bool ackRequested = false;               //!< the V bit of the common header
    std::uint32_t counter = 0;               //!< the TS payload, type COUNTER
    KeyDomainId domain;
    MskId mskId;                             //!< a Key Number of zero is the solicited pull message
    Bytes rand;                              //!< MIKEY-RAND
    std::string idInitiator;                 //!< IDi: the FQDN of the BM-SC
    std::string idResponder;                 //!< IDr: the B-TID (GBA) or the A-KID (AKMA) of the UE
    Bytes msk;                               //!< 16 octets; empty for the solicited pull message
    MtkId seqLower = 0;                      //!< SEQl and SEQu: the Key Validity Data of the key
    MtkId seqUpper = kMaxSeqUpper;
    std::optional<SrtpSession> streaming;    //!< set for a streaming service, not for a download service
    std::optional<SrtpPolicy> policy;        //!< the SP payload: only with a streaming service
};

/** The content of an MTK message (TS 33.246 figure 6.7). */
struct MtkMessage {
    std::uint32_t csbId = 0;
    std::uint32_t counter = 0;
    KeyDomainId domain;
    MskId mskId;                             //!< the MSK that protects the message, with its own Key Number
    MtkId mtkId = 0;
    Bytes mtk;                               //!< 16 octets
    std::optional<Bytes> salt;               //!< 14 octets, for a streaming service: the master salt of SRTP
};

/** The keys that RFC 3830 clause 4.1.4 derives from the pre-shared key, for one message. */
struct MessageKeys {
    Bytes encryption;     //!< 128 bits
    Bytes authentication; //!< 160 bits
    Bytes salt;           //!< 112 bits
};

/** The default PRF of RFC 3830 clause 4.1.2: the first \p out_len octets of PRF(inkey, label). */
Bytes prf(crypto::ByteView inkey, crypto::ByteView label, std::size_t out_len);

/** RFC 3830 clause 4.1.4, with the label: constant || 0xFF || csb_id || RAND. */
MessageKeys deriveKeys(crypto::ByteView pre_shared_key, std::uint32_t csb_id, crypto::ByteView rand);

/** The MSK message. \p muk is the key that protects the message. Returns nothing when a field does not fit (a key that is not 16 octets, a
 *  RAND that is not 16, SEQl above SEQu, an identity of more than 65535 octets). */
std::optional<Bytes> buildMskMessage(const MskMessage &message, crypto::ByteView muk);

/** The MTK message. \p msk and \p rand are the MSK that protects the message and its MIKEY-RAND. */
std::optional<Bytes> buildMtkMessage(const MtkMessage &message, crypto::ByteView msk, crypto::ByteView rand);

/** The verification message of a UE for the MSK message it has received (TS 33.246 clause 6.4.5.2). */
std::optional<Bytes> buildVerificationMessage(const MskMessage &received, crypto::ByteView muk);

/** The MSK message as the UE reads it: the MAC is verified and the key decrypted. Nothing when it fails (\p why says what). */
std::optional<MskMessage> openMskMessage(crypto::ByteView message, crypto::ByteView muk, std::string *why = nullptr);

/** The MTK message as the UE reads it. */
std::optional<MtkMessage> openMtkMessage(crypto::ByteView message, crypto::ByteView msk, crypto::ByteView rand, std::string *why = nullptr);

/** The identification that a message carries before the key is known: the data type and the CSB ID of the common header, the Key Domain
 *  ID and the key identifiers of the extension, the identity of the responder, the MIKEY-RAND and the counter. */
struct Peek {
    std::uint8_t dataType = 0;
    bool ackRequested = false;
    std::uint32_t csbId = 0;
    std::optional<KeyDomainId> domain;
    std::optional<MskId> mskId;
    std::optional<MtkId> mtkId;
    std::optional<std::string> idInitiator;
    std::optional<std::string> idResponder;
    std::optional<Bytes> rand;
    std::optional<std::uint32_t> counter;
};
std::optional<Peek> peek(crypto::ByteView message, std::string *why = nullptr);

/** Whether the verification message \p reply answers the MSK message \p sent: the same CSB ID and counter, a V payload that is the MAC
 *  under the MUK over the message, IDi, IDr and the timestamp (RFC 3830 clause 5.2). */
bool checkVerification(crypto::ByteView reply, const MskMessage &sent, crypto::ByteView muk, std::string *why = nullptr);

} /* namespace mikey */

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_MIKEY_HH_ */
