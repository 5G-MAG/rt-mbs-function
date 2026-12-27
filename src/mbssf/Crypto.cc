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

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>

#include <stdexcept>

#include "Crypto.hh"

MBSSF_NAMESPACE_START

namespace crypto {

Bytes randomBytes(std::size_t n)
{
    Bytes out(n);
    if (n > 0 && RAND_bytes(out.data(), static_cast<int>(n)) != 1) throw std::runtime_error("The random number generator failed");
    return out;
}

static Bytes digest(const EVP_MD *md, ByteView data)
{
    Bytes out(EVP_MAX_MD_SIZE);
    unsigned int len = 0;
    if (!md || EVP_Digest(data.data(), data.size(), out.data(), &len, md, nullptr) != 1) throw std::runtime_error("The digest failed");
    out.resize(len);
    return out;
}

Bytes sha1(ByteView data) { return digest(EVP_sha1(), data); }
Bytes sha256(ByteView data) { return digest(EVP_sha256(), data); }
Bytes md5(ByteView data) { return digest(EVP_md5(), data); }

static Bytes hmac(const EVP_MD *md, ByteView key, ByteView data)
{
    Bytes out(EVP_MAX_MD_SIZE);
    unsigned int len = 0;
    /* An empty key is a key of zero length for HMAC, and OpenSSL wants a non-null pointer for it. */
    static const std::uint8_t no_key = 0;
    if (!HMAC(md, key.empty() ? &no_key : key.data(), static_cast<int>(key.size()), data.data(), data.size(), out.data(), &len)) {
        throw std::runtime_error("The HMAC failed");
    }
    out.resize(len);
    return out;
}

Bytes hmacSha1(ByteView key, ByteView data) { return hmac(EVP_sha1(), key, data); }
Bytes hmacSha256(ByteView key, ByteView data) { return hmac(EVP_sha256(), key, data); }

Bytes aesCtr128(ByteView key, const std::array<std::uint8_t, 16> &iv, ByteView data)
{
    if (key.size() != 16) throw std::invalid_argument("AES-CM-128 needs a key of 16 octets");
    Bytes out(data.size() + 16);
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) throw std::runtime_error("No cipher context");
    int len = 0, total = 0;
    bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_128_ctr(), nullptr, key.data(), iv.data()) == 1
              && EVP_EncryptUpdate(ctx, out.data(), &len, data.data(), static_cast<int>(data.size())) == 1;
    total = len;
    if (ok) {
        ok = EVP_EncryptFinal_ex(ctx, out.data() + total, &len) == 1;
        total += len;
    }
    EVP_CIPHER_CTX_free(ctx);
    if (!ok) throw std::runtime_error("The AES counter mode encryption failed");
    out.resize(static_cast<std::size_t>(total));
    return out;
}

bool constantTimeEqual(ByteView a, ByteView b)
{
    if (a.size() != b.size()) return false;
    std::uint8_t diff = 0;
    for (std::size_t i = 0; i < a.size(); i++) diff |= static_cast<std::uint8_t>(a[i] ^ b[i]);
    return diff == 0;
}

std::string toHex(ByteView data)
{
    static const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(data.size() * 2);
    for (auto b : data) {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}

static int hexValue(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::optional<Bytes> fromHex(std::string_view hex)
{
    if (hex.size() % 2) return std::nullopt;
    Bytes out;
    out.reserve(hex.size() / 2);
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        int hi = hexValue(hex[i]), lo = hexValue(hex[i + 1]);
        if (hi < 0 || lo < 0) return std::nullopt;
        out.push_back(static_cast<std::uint8_t>(hi << 4 | lo));
    }
    return out;
}

std::string base64Encode(ByteView data)
{
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    std::size_t i = 0;
    for (; i + 2 < data.size(); i += 3) {
        std::uint32_t v = static_cast<std::uint32_t>(data[i]) << 16 | static_cast<std::uint32_t>(data[i + 1]) << 8 | data[i + 2];
        out += table[v >> 18 & 63]; out += table[v >> 12 & 63]; out += table[v >> 6 & 63]; out += table[v & 63];
    }
    if (i + 1 == data.size()) {
        std::uint32_t v = static_cast<std::uint32_t>(data[i]) << 16;
        out += table[v >> 18 & 63]; out += table[v >> 12 & 63]; out += "==";
    } else if (i + 2 == data.size()) {
        std::uint32_t v = static_cast<std::uint32_t>(data[i]) << 16 | static_cast<std::uint32_t>(data[i + 1]) << 8;
        out += table[v >> 18 & 63]; out += table[v >> 12 & 63]; out += table[v >> 6 & 63]; out += '=';
    }
    return out;
}

std::optional<Bytes> base64Decode(std::string_view text)
{
    if (text.size() % 4) return std::nullopt;
    Bytes out;
    out.reserve(text.size() / 4 * 3);
    for (std::size_t i = 0; i < text.size(); i += 4) {
        int v[4];
        int pad = 0;
        for (int j = 0; j < 4; j++) {
            char c = text[i + j];
            if (c >= 'A' && c <= 'Z') v[j] = c - 'A';
            else if (c >= 'a' && c <= 'z') v[j] = c - 'a' + 26;
            else if (c >= '0' && c <= '9') v[j] = c - '0' + 52;
            else if (c == '+') v[j] = 62;
            else if (c == '/') v[j] = 63;
            else if (c == '=' && i + 4 == text.size() && j >= 2) { v[j] = 0; pad++; }
            else return std::nullopt;
            /* Padding can only come last. */
            if (pad && j < 3 && text[i + j + 1] != '=') return std::nullopt;
        }
        std::uint32_t n = static_cast<std::uint32_t>(v[0]) << 18 | static_cast<std::uint32_t>(v[1]) << 12
                          | static_cast<std::uint32_t>(v[2]) << 6 | static_cast<std::uint32_t>(v[3]);
        out.push_back(static_cast<std::uint8_t>(n >> 16));
        if (pad < 2) out.push_back(static_cast<std::uint8_t>(n >> 8 & 255));
        if (pad < 1) out.push_back(static_cast<std::uint8_t>(n & 255));
    }
    return out;
}

} /* namespace crypto */

MBSSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
