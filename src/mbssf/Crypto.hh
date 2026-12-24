#ifndef _MBSSF_CRYPTO_HH_
#define _MBSSF_CRYPTO_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBSSF: the cryptographic primitives of the module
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
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "common.hh"

MBSSF_NAMESPACE_START

/** The primitives that MIKEY (RFC 3830), HTTP Digest (RFC 7616) and the GBA and AKMA key derivations need, over OpenSSL. */
namespace crypto {

using ByteView = std::span<const std::uint8_t>;

/** \p n octets from the random number generator of the TLS library (a CSPRNG). Throws std::runtime_error if it fails. */
Bytes randomBytes(std::size_t n);

Bytes sha1(ByteView data);
Bytes sha256(ByteView data);
Bytes md5(ByteView data);

/** HMAC-SHA-1 (RFC 2104): the 160-bit MAC of MIKEY (RFC 3830 clause 4.2.4) and the core of its PRF (clause 4.1.2). */
Bytes hmacSha1(ByteView key, ByteView data);

/** HMAC-SHA-256: the key derivation function of TS 33.220 Annex B. */
Bytes hmacSha256(ByteView key, ByteView data);

/** AES in counter mode with a 128-bit key, the key data transport encryption of MIKEY (RFC 3830 clause 4.2.3) and AES-CM of SRTP
 *  (RFC 3711 clause 4.1.1): \p iv is the 128 bit initial counter block, the counter being the whole block, incremented big endian. */
Bytes aesCtr128(ByteView key, const std::array<std::uint8_t, 16> &iv, ByteView data);

/** Whether the two strings are equal, the time taken not depending on where they differ. */
bool constantTimeEqual(ByteView a, ByteView b);

/** Lower case hexadecimal, and its reverse (nullopt for an odd length or a character that is not a hexadecimal digit). */
std::string toHex(ByteView data);
std::optional<Bytes> fromHex(std::string_view hex);

/** Base64 of RFC 4648 clause 4 (with padding): the "byte" format of OpenAPI, the form of the key identifiers in TS 26.346 clause 11 and
 *  TS 29.571 clauses 5.9.4.12 and 5.9.4.13. The decoder refuses a string that is not valid base64 (nullopt). */
std::string base64Encode(ByteView data);
std::optional<Bytes> base64Decode(std::string_view text);

inline ByteView view(const std::string &s) { return ByteView(reinterpret_cast<const std::uint8_t *>(s.data()), s.size()); }
inline ByteView view(std::string_view s) { return ByteView(reinterpret_cast<const std::uint8_t *>(s.data()), s.size()); }
inline std::string text(ByteView b) { return std::string(reinterpret_cast<const char *>(b.data()), b.size()); }

} /* namespace crypto */

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSSF_CRYPTO_HH_ */
