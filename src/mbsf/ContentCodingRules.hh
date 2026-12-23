#ifndef _MBS_F_CONTENT_CODING_RULES_HH_
#define _MBS_F_CONTENT_CODING_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the gzip content coding of HTTP messages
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

#include <zlib.h>

#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common.hh"

MBSF_NAMESPACE_START

/** The gzip content coding (RFC 1952) of the bodies that the MBSF sends and receives over HTTP.
 *
 * A response is coded when the client's Accept-Encoding (RFC 9110 clause 12.5.3) accepts gzip at least as much as the identity coding. A coded response is
 * another representation of the resource, so it has an entity tag of its own and the response varies by Accept-Encoding. A request in gzip is decoded
 * up to the largest body that the MBSF takes, so that a small coded body cannot stand for an unbounded one.
 */
namespace contentcoding {

/** Whether @p token is the gzip coding: gzip, or x-gzip, which RFC 9110 clause 8.4.1.3 says to treat as the same, without regard to case. */
inline bool isGzip(std::string_view token)
{
    auto lower = [](std::string_view text) {
        std::string result;
        for (char ch : text) result.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
        return result;
    };
    const std::string coding = lower(token);
    return coding == "gzip" || coding == "x-gzip";
}

/** Whether a response to a request with the Accept-Encoding field value @p accept_encoding is sent in the gzip coding.
 *
 * It is when the client gives gzip, or the wildcard when gzip is not named, a weight above 0, and no lower than the weight it gives the identity coding
 * (named, or by the wildcard): a client that has not weighed identity has not said that it prefers it. A request without the field has not said that any
 * coding is acceptable, so it is answered without one. A weight that cannot be read makes the member unacceptable.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.2.
 */
inline bool gzipPreferred(const std::optional<std::string> &accept_encoding)
{
    if (!accept_encoding) return false;

    std::optional<double> gzip_weight, identity_weight, wildcard_weight;
    size_t start = 0;
    const std::string &field = *accept_encoding;
    while (start <= field.size()) {
        size_t end = field.find(',', start);
        if (end == std::string::npos) end = field.size();
        std::string_view member(field.data() + start, end - start);
        start = end + 1;

        auto trim = [](std::string_view text) {
            while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
            while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
            return text;
        };
        member = trim(member);
        if (member.empty()) continue;

        std::string_view coding = member;
        double weight = 1.0;
        const size_t semicolon = member.find(';');
        if (semicolon != std::string_view::npos) {
            coding = trim(member.substr(0, semicolon));
            std::string_view parameter = trim(member.substr(semicolon + 1));
            if (parameter.size() >= 2 && (parameter[0] == 'q' || parameter[0] == 'Q')) {
                std::string_view rest = trim(parameter.substr(1));
                if (!rest.empty() && rest.front() == '=') {
                    const std::string number(trim(rest.substr(1)));
                    char *after = nullptr;
                    const double parsed = std::strtod(number.c_str(), &after);
                    weight = (!number.empty() && after == number.c_str() + number.size() && parsed >= 0.0 && parsed <= 1.0) ? parsed : 0.0;
                } else {
                    weight = 0.0;
                }
            }
        }

        if (isGzip(coding)) {
            if (!gzip_weight || weight > *gzip_weight) gzip_weight = weight;
        } else if (coding == "*") {
            wildcard_weight = weight;
        } else {
            std::string lowered;
            for (char ch : coding) lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
            if (lowered == "identity") identity_weight = weight;
        }
    }

    const double gzip = gzip_weight ? *gzip_weight : (wildcard_weight ? *wildcard_weight : 0.0);
    const double identity = identity_weight ? *identity_weight : (wildcard_weight ? *wildcard_weight : 0.0);
    return gzip > 0.0 && gzip >= identity;
}

/** The entity tag of the gzip representation of the resource whose identity representation has the entity tag @p etag.
 *
 * The two representations have different octets, so they cannot share a strong entity tag.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 8.2.1.4.
 */
inline std::string gzipEntityTag(const std::string &etag)
{
    if (!etag.empty() && etag.back() == '"') return etag.substr(0, etag.size() - 1) + "-gzip\"";
    return etag + "-gzip";
}

/** @p body in the gzip coding, or nothing when it cannot be compressed. */
inline std::optional<std::vector<char>> gzip(const std::vector<char> &body)
{
    z_stream stream{};
    /* A windowBits of 15 plus 16 makes zlib write the gzip format rather than the zlib one. */
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) return std::nullopt;

    std::vector<char> coded(deflateBound(&stream, static_cast<uLong>(body.size())) + 32);
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(body.data()));
    stream.avail_in = static_cast<uInt>(body.size());
    stream.next_out = reinterpret_cast<Bytef *>(coded.data());
    stream.avail_out = static_cast<uInt>(coded.size());

    const int result = deflate(&stream, Z_FINISH);
    const size_t written = coded.size() - stream.avail_out;
    deflateEnd(&stream);
    if (result != Z_STREAM_END) return std::nullopt;
    coded.resize(written);
    return coded;
}

/** The outcome of reading a gzip body. */
enum class Inflated {
    Ok,        //!< The body was decoded.
    TooLarge,  //!< The decoded body is larger than the largest that is taken.
    Corrupt    //!< The octets are not one gzip stream.
};

/** Decodes the gzip body @p coded into @p decoded, giving up as soon as the decoded octets exceed @p max_size.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.9.2.1.
 */
inline Inflated gunzip(const char *coded, size_t coded_size, size_t max_size, std::string &decoded)
{
    decoded.clear();
    z_stream stream{};
    if (inflateInit2(&stream, 15 + 16) != Z_OK) return Inflated::Corrupt;

    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(coded));
    stream.avail_in = static_cast<uInt>(coded_size);

    char chunk[16384];
    int result = Z_OK;
    Inflated outcome = Inflated::Ok;
    while (result != Z_STREAM_END) {
        stream.next_out = reinterpret_cast<Bytef *>(chunk);
        stream.avail_out = sizeof(chunk);
        result = inflate(&stream, Z_NO_FLUSH);
        if (result != Z_OK && result != Z_STREAM_END) {
            outcome = Inflated::Corrupt;
            break;
        }
        const size_t produced = sizeof(chunk) - stream.avail_out;
        if (decoded.size() + produced > max_size) {
            outcome = Inflated::TooLarge;
            break;
        }
        decoded.append(chunk, produced);
        if (result == Z_OK && stream.avail_in == 0 && produced == 0) {
            /* The input ended before the stream did. */
            outcome = Inflated::Corrupt;
            break;
        }
    }
    /* Octets after the end of the one gzip stream are not part of a gzip body. */
    if (outcome == Inflated::Ok && stream.avail_in != 0) outcome = Inflated::Corrupt;
    inflateEnd(&stream);
    if (outcome != Inflated::Ok) decoded.clear();
    return outcome;
}

/** What the body of a request is, given its Content-Encoding field value. */
enum class RequestBody {
    AsSent,             //!< No coding, or the identity coding: the body is read as it is.
    Decoded,            //!< The gzip coding: the body was decoded.
    UnsupportedCoding,  //!< A coding that is not decoded: the request is refused.
    TooLarge,           //!< The gzip body decodes to more than the largest body that is taken.
    Corrupt             //!< The gzip body is not a gzip stream.
};

/** Reads the body @p body of a request whose Content-Encoding field value is @p content_encoding (empty when it has none), into @p decoded when it is in
 * the gzip coding. Only gzip is decoded, and only alone: a list of codings, or any other coding, is not supported.
 *
 * Basis: 3GPP TS 29.500 V19.7.1, clause 6.9.2.1.
 */
inline RequestBody readRequestBody(const std::string &content_encoding, const char *body, size_t body_size, size_t max_size, std::string &decoded)
{
    std::string trimmed;
    for (char ch : content_encoding) {
        if (ch != ' ' && ch != '\t') trimmed.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    if (trimmed.empty() || trimmed == "identity") return RequestBody::AsSent;
    if (!isGzip(trimmed)) return RequestBody::UnsupportedCoding;
    switch (gunzip(body, body_size, max_size, decoded)) {
    case Inflated::Ok:       return RequestBody::Decoded;
    case Inflated::TooLarge: return RequestBody::TooLarge;
    default:                 return RequestBody::Corrupt;
    }
}

} // namespace contentcoding

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_CONTENT_CODING_RULES_HH_ */
