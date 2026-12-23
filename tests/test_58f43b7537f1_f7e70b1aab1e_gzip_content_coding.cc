/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the gzip content coding of the bundle responses and of the requests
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

/* Covers contentcoding:: (ContentCodingRules.hh) and the answer of bundleresponse::make() and bundleresponse::represent() in the gzip coding. The parts
 * of a bundle are written to a temporary directory, as test_188ae59142c0_announcement_bundle_http_caching.cc does, and the answer is read from the
 * response the handler's server makes; the body of the coded answer is read from represent(), as HTTPResponse gives no access to its body. The handlers
 * need a provisioned Ingest Session and are exercised against a running MBSF.
 *
 * Case 58f43b7537f1. The bundle of the Discover operation.
 *
 * TS 26.517 V19.3.0 clause 9.2.3.1: “The MBS AF may apply GZip [41] encoding to individual body parts of the User Service Descriptions Bundle Entity, or to the entity as a whole, subject to the provisions of clause 8.2.2.”
 *
 * Case f7e70b1aab1e. The bundle of the Retrieve operation, which is made by the same code.
 *
 * TS 26.517 V19.3.0 clause 9.2.3.2: “The MBS AF may apply GZip [41] encoding to individual body parts of the User Service Descriptions Bundle Entity, or to the entity as a whole, subject to the provisions of clause 8.2.2.”
 *
 * The provisions of clause 8.2.2 are that the client indicates that the coding is acceptable, and that the coding is indicated in the response.
 *
 * TS 26.517 V19.3.0 clause 8.2.2: “Message bodies compressed using GZip [41] content encoding may be returned by HTTP servers if the client indicates that this is acceptable per clause 12.5.3 of RFC 9110 [19].”
 *
 * TS 26.517 V19.3.0 clause 8.2.2: “In this case the content encoding is indicated as specified in clause 8.4 of RFC 9110 [19].”
 *
 * The coded answer is another representation of the bundle, so it has a strong entity tag of its own, and the answer varies by Accept-Encoding.
 *
 * TS 26.517 V19.3.0 clause 8.2.1.4: “All responses from the MBS AF that carry a message body shall include a strong entity tag in the form of an ETag response header field and a modification timestamp in the form of a Last-Modified response header per clause 8.8 of RFC 9110 [19].”
 *
 * The requests: the MBSF may read a body in the gzip coding, up to the largest body it takes, and refuses the codings it does not read.
 *
 * TS 29.500 V19.7.1 clause 6.9.2.1: “Gzip coding (see IETF RFC 1952 [34]) may be supported to optimally reduce the content size of HTTP requests in this case.”
 *
 * TS 29.500 V19.7.1 clause 6.9.2.1: “A NF Service Producer that receives an HTTP request with a content-encoding that it does not support shall reject the request with the status code”
 *
 * (415 Unsupported Media Type, with an Accept-Encoding header in the response that names the supported encodings.)
 */

#include <netinet/in.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <HTTPRequestHandler.hh>
#include <HTTPResponse.hh>
#include <HTTPServer.hh>
#include <SockAddr.hh>

#include "AnnouncementBundleResponse.hh"
#include "ContentCodingRules.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
HTTPXPP_USING_NAMESPACE;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) {
        g_pass++;
        std::printf("INFO: %s passed.\n", what.c_str());
    } else {
        g_fail++;
        std::printf("ERROR: %s failed.\n", what.c_str());
    }
}

static const std::optional<std::string> NONE;
static std::optional<std::string> some(const std::string &value) { return std::optional<std::string>(value); }

static void writePart(const std::filesystem::path &dir, const std::string &name, const std::string &text, long long unix_seconds)
{
    {
        std::ofstream out(dir / name, std::ios::binary);
        out << text;
    }
    const auto sys = std::chrono::sys_time<std::chrono::seconds>(std::chrono::seconds(unix_seconds));
    std::filesystem::last_write_time(dir / name, std::chrono::clock_cast<std::filesystem::file_time_type::clock>(sys));
}

static std::vector<char> bytes(const std::string &text) { return std::vector<char>(text.begin(), text.end()); }

int main(int, char *[])
{
    /* ---- Which Accept-Encoding answers are in gzip. ---- */
    check(!contentcoding::gzipPreferred(NONE), "8.2.2 a request without Accept-Encoding has not said that gzip is acceptable, so it is answered uncoded");
    check(contentcoding::gzipPreferred(some("gzip")), "8.2.2 Accept-Encoding gzip is answered in gzip");
    check(contentcoding::gzipPreferred(some("GZip")), "8.2.2 the name of the coding is read without regard to case");
    check(contentcoding::gzipPreferred(some("x-gzip")), "8.2.2 x-gzip is the same coding as gzip");
    check(contentcoding::gzipPreferred(some("br, gzip;q=0.8, deflate")), "8.2.2 gzip in a list of codings is found");
    check(contentcoding::gzipPreferred(some("gzip;q=1.0, identity;q=0.5, *;q=0")), "8.2.2 gzip weighted above identity is answered in gzip");
    check(!contentcoding::gzipPreferred(some("gzip;q=0")), "8.2.2 gzip with the weight 0 is not acceptable");
    check(!contentcoding::gzipPreferred(some("gzip;q=0.5, identity")), "8.2.2 a client that prefers identity to gzip is answered uncoded");
    check(!contentcoding::gzipPreferred(some("br, deflate")), "8.2.2 a client that does not name gzip is answered uncoded");
    check(!contentcoding::gzipPreferred(some("identity")), "8.2.2 a client that names only identity is answered uncoded");
    check(contentcoding::gzipPreferred(some("*")), "8.2.2 the wildcard accepts gzip");
    check(!contentcoding::gzipPreferred(some("*;q=0")), "8.2.2 the wildcard with the weight 0 does not");
    check(!contentcoding::gzipPreferred(some("gzip;q=abc")), "8.2.2 a weight that cannot be read makes the coding unacceptable");
    check(!contentcoding::gzipPreferred(some("")), "8.2.2 an empty Accept-Encoding names no coding");

    /* ---- The coding itself. ---- */
    const std::string text(2000, 'a');
    {
        const auto coded = contentcoding::gzip(bytes(text));
        check(coded.has_value() && coded->size() > 2 && static_cast<unsigned char>((*coded)[0]) == 0x1f && static_cast<unsigned char>((*coded)[1]) == 0x8b,
              "8.2.2 the coded body is a gzip stream, which begins with the octets 1f 8b");
        check(coded.has_value() && coded->size() < text.size(), "8.2.2 and it is smaller than the body");
        std::string decoded;
        check(coded.has_value() && contentcoding::gunzip(coded->data(), coded->size(), 100000, decoded) == contentcoding::Inflated::Ok && decoded == text,
              "8.2.2 and decodes to the body");
    }

    /* ---- The bundle in gzip, from bundleresponse. ---- */
    SockAddr addr(sockaddr_in{.sin_family = AF_INET, .sin_port = 0, .sin_addr = {htonl(INADDR_LOOPBACK)}});
    auto handler = std::shared_ptr<HTTPRequestHandler>();
    HTTPServer server(addr, handler);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("bundle-gzip-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const long long FIRST = 1796119200;
    writePart(dir, "announcement.json", "{\"userServiceDescriptions\":[" + std::string(400, ' ') + "]}", FIRST);
    writePart(dir, "manifest.json", "{\"objects\":[" + std::string(400, ' ') + "]}", FIRST);
    const std::list<std::string> parts{"announcement.json", "manifest.json"};
    const std::string cache_control("max-age=120");

    const auto answer = [&](const std::optional<std::string> &if_none_match, const std::optional<std::string> &accept_encoding) {
        return bundleresponse::make(server, dir, parts, cache_control, if_none_match, NONE, accept_encoding);
    };

    const HTTPResponse plain = answer(NONE, NONE);
    const HTTPResponse zipped = answer(NONE, some("gzip"));

    check(plain.statusCode() == 200 && !plain.getHeader("Content-Encoding").has_value(),
          "58f43b7537f1 f7e70b1aab1e a client that has not accepted gzip gets the bundle without a Content-Encoding");
    check(zipped.statusCode() == 200 && zipped.getHeader("Content-Encoding") == some("gzip"),
          "58f43b7537f1 f7e70b1aab1e a client that accepts gzip gets the bundle with Content-Encoding gzip");
    check(zipped.getHeader("Content-Type").value_or("").starts_with("multipart/related"),
          "58f43b7537f1 f7e70b1aab1e the Content-Type of the coded bundle is still that of the bundle, multipart/related");
    check(plain.getHeader("Vary") == some("Accept-Encoding") && zipped.getHeader("Vary") == some("Accept-Encoding"),
          "58f43b7537f1 f7e70b1aab1e the answer varies by Accept-Encoding, coded or not");
    check(!answer(NONE, some("gzip;q=0")).getHeader("Content-Encoding").has_value(), "58f43b7537f1 f7e70b1aab1e gzip with the weight 0 is not used");

    {
        MultipartMime bundle(MultipartMime::RELATED, USER_SERVICE_DESCRIPTIONS_MEDIA_TYPE);
        std::vector<char> tag_input;
        for (const auto &name : parts) {
            bundle.addFile(dir, name);
            std::ifstream part(dir / name, std::ios::binary);
            tag_input.insert(tag_input.end(), name.begin(), name.end());
            tag_input.insert(tag_input.end(), std::istreambuf_iterator<char>(part), std::istreambuf_iterator<char>());
        }
        const auto coded = bundleresponse::represent(bundle, tag_input, some("gzip"));
        const auto uncoded = bundleresponse::represent(bundle, tag_input, NONE);
        std::string decoded;
        check(coded.coded.has_value() && contentcoding::gunzip(coded.coded->data(), coded.coded->size(), 1000000, decoded) == contentcoding::Inflated::Ok &&
              decoded == std::string(bundle.body().begin(), bundle.body().end()),
              "58f43b7537f1 f7e70b1aab1e the coded body decodes to the body of the bundle, octet for octet");
        check(coded.coded.has_value() && coded.coded->size() < bundle.body().size(), "58f43b7537f1 f7e70b1aab1e and is smaller");
        check(!uncoded.coded.has_value(), "58f43b7537f1 f7e70b1aab1e the representation for a client that has not accepted gzip is not coded");
        check(coded.etag != uncoded.etag, "58f43b7537f1 f7e70b1aab1e the two representations have different entity tags");
        check(coded.etag == zipped.getHeader("ETag").value_or("") && uncoded.etag == plain.getHeader("ETag").value_or(""),
              "58f43b7537f1 f7e70b1aab1e and they are the ones the answers carry");
    }

    const std::string etag_plain = plain.getHeader("ETag").value_or("");
    const std::string etag_gzip = zipped.getHeader("ETag").value_or("");
    check(etag_gzip == etag_plain.substr(0, etag_plain.size() - 1) + "-gzip\"", "58f43b7537f1 f7e70b1aab1e the entity tag of the coded representation is the other tag with a coding suffix");
    check(!etag_gzip.starts_with("W/") && etag_gzip.front() == '"' && etag_gzip.back() == '"', "58f43b7537f1 f7e70b1aab1e and is a strong tag");
    check(answer(NONE, some("gzip")).getHeader("ETag") == zipped.getHeader("ETag"), "58f43b7537f1 f7e70b1aab1e the coded tag is the same for every request, whatever the multipart boundary");

    /* A client revalidates the representation it holds: the 304 is for the tag of the coding it asks for. */
    {
        const HTTPResponse revalidated = answer(some(etag_gzip), some("gzip"));
        check(revalidated.statusCode() == 304 && revalidated.getHeader("ETag") == some(etag_gzip) && revalidated.getHeader("Vary") == some("Accept-Encoding"),
              "58f43b7537f1 f7e70b1aab1e the coded tag in If-None-Match is answered 304, with the tag and Vary");
        check(answer(some(etag_plain), some("gzip")).statusCode() == 200, "58f43b7537f1 f7e70b1aab1e the uncoded tag does not match the coded representation");
        check(answer(some(etag_gzip), NONE).statusCode() == 200, "58f43b7537f1 f7e70b1aab1e nor the coded tag the uncoded one");
        check(answer(some(etag_plain), NONE).statusCode() == 304, "58f43b7537f1 f7e70b1aab1e the uncoded tag in If-None-Match is still answered 304 for the uncoded one");
    }

    /* ---- The requests. ---- */
    {
        std::string decoded;
        const std::string json("{\"a\":1}");
        const auto coded = contentcoding::gzip(bytes(json));
        using contentcoding::RequestBody;
        check(contentcoding::readRequestBody("", "x", 1, 100, decoded) == RequestBody::AsSent, "29.500 6.9.2.1 a request without Content-Encoding is read as it is");
        check(contentcoding::readRequestBody("identity", "x", 1, 100, decoded) == RequestBody::AsSent, "29.500 6.9.2.1 the identity coding is read as it is");
        check(coded.has_value() && contentcoding::readRequestBody("gzip", coded->data(), coded->size(), 100, decoded) == RequestBody::Decoded && decoded == json,
              "29.500 6.9.2.1 a body in gzip is decoded");
        check(coded.has_value() && contentcoding::readRequestBody(" GZip ", coded->data(), coded->size(), 100, decoded) == RequestBody::Decoded && decoded == json,
              "29.500 6.9.2.1 the coding is read without regard to case or spaces");
        check(coded.has_value() && contentcoding::readRequestBody("x-gzip", coded->data(), coded->size(), 100, decoded) == RequestBody::Decoded,
              "29.500 6.9.2.1 x-gzip is the same coding");
        check(contentcoding::readRequestBody("br", "x", 1, 100, decoded) == RequestBody::UnsupportedCoding, "29.500 6.9.2.1 br is not decoded: the request is refused");
        check(contentcoding::readRequestBody("deflate", "x", 1, 100, decoded) == RequestBody::UnsupportedCoding, "29.500 6.9.2.1 nor is deflate");
        check(coded.has_value() && contentcoding::readRequestBody("gzip, br", coded->data(), coded->size(), 100, decoded) == RequestBody::UnsupportedCoding,
              "29.500 6.9.2.1 a list of codings is not decoded");
        check(contentcoding::readRequestBody("gzip", "not gzip at all", 15, 100, decoded) == RequestBody::Corrupt, "29.500 6.9.2.1 octets that are not a gzip stream are corrupt");
        check(coded.has_value() && contentcoding::readRequestBody("gzip", coded->data(), coded->size() - 4, 100, decoded) == RequestBody::Corrupt,
              "29.500 6.9.2.1 a gzip stream that stops short is corrupt");
        check(contentcoding::readRequestBody("gzip", "", 0, 100, decoded) == RequestBody::Corrupt, "29.500 6.9.2.1 an empty body in gzip is corrupt");
        if (coded) {
            std::vector<char> trailing(*coded);
            trailing.push_back('x');
            check(contentcoding::readRequestBody("gzip", trailing.data(), trailing.size(), 100, decoded) == RequestBody::Corrupt,
                  "29.500 6.9.2.1 octets after the gzip stream are corrupt");
        }

        /* A small coded body that stands for a large one is stopped at the largest body that is taken. */
        const auto bomb = contentcoding::gzip(std::vector<char>(20 * 1000 * 1000, '\0'));
        check(bomb.has_value() && bomb->size() < 100000, "29.500 6.9.2.1 twenty million octets of zeros are coded in under a hundred thousand");
        check(bomb.has_value() && contentcoding::readRequestBody("gzip", bomb->data(), bomb->size(), 16000000, decoded) == RequestBody::TooLarge && decoded.empty(),
              "29.500 6.9.2.1 a gzip body that decodes to more than the largest body taken is refused, and nothing is kept");
        check(bomb.has_value() && contentcoding::readRequestBody("gzip", bomb->data(), bomb->size(), 20 * 1000 * 1000, decoded) == RequestBody::Decoded &&
              decoded.size() == 20 * 1000 * 1000, "29.500 6.9.2.1 and one that decodes to the largest body taken is read");
    }

    std::filesystem::remove_all(dir);
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
