/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: HTTP caching of the announcement bundle (MBS-1 and MBS-11) unit test
 ******************************************************************************
 * Copyright: (C)2026 British Broadcasting Corporation
 * License: 5G-MAG Public License v1
 *
 * Licensed under the License terms and conditions for use, reproduction, and
 * distribution of 5G-MAG software (the "License").  You may not use this file
 * except in compliance with the License.  You may obtain a copy of the License at
 * https://www.5g-mag.com/reference-tools.  Unless required by applicable law or
 * agreed to in writing, software distributed under the License is distributed on
 * an "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express
 * or implied.
 *
 * See the License for the specific language governing permissions and limitations
 * under the License.
 */

/* Covers bundleresponse::make() and bundleresponse::addCacheControlIfMissing(), which make the answer for the User Service Description bundle of an
 * Ingest Session that the co-located MBS AF serves at MBS-11 and the MBSF at MBS-1 (ProjectTrackers card 535). The parts of a bundle are written to a
 * temporary directory with known modification times, and the answer is read from the response the handler's server makes. The handlers themselves
 * need a provisioned Ingest Session and the MBSF application context and are exercised against a running MBSF. The other files of the docroot are
 * answered by the docroot handler of rt-common-shared, which this repository does not hold, and are not covered here.
 *
 * Case 188ae59142c0.
 *
 * TS 26.517 V19.3.0 clause 8.2.1.4: "All responses from the MBS AF that carry a message body shall include a strong entity tag in the form of an ETag response header field and a modification timestamp in the form of a Last-Modified response header per clause 8.8 of RFC 9110 [19]."
 *
 * Case d3347eb51ddf.
 *
 * TS 26.517 V19.3.0 clause 8.2.1.4: "All endpoints exposed by the MBS AF shall support conditional HTTP requests using the header fields If-none-Match and If-Modified-Since per clause 13 of RFC 9110 [19]."
 *
 * Case fb218994bb39. A strong tag has no weakness indicator, and it is an opaque tag in double quotes.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.4: "a strong entity tag for the resource, conveyed in an ETag response header per clause 8.8.3 of RFC 9110 [19],"
 *
 * Case 5dfc4fb35c32. The value is an HTTP date, here of the newest of the parts.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.4: "a resource modification timestamp, conveyed in a Last-Modified response header per clause 8.8.2 of RFC 9110 [19], and"
 *
 * Case f240c281b011.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.4: "a predicted time-to-live period for the resource, conveyed in a Cache-Control: max-age response header per clause 5.2 of RFC 9111 [20]."
 *
 * Case 68379ce8962a. The conditions are those of RFC 9110 clauses 13.1.2 and 13.1.3: a matching entity tag in the list, or the wildcard, or a weak form of
 * the tag (the comparison for If-None-Match is weak), is answered 304; a date at or after the modification time is answered 304 when the request has no
 * If-None-Match; a date that cannot be read is no condition.
 *
 * TS 26.517 V19.3.0 clause 8.2.3.4: "All API endpoints on the MBS AF that expose the HTTP GET method shall support conditional requests using the If-None-Match and If-Modified-Since request headers per clause 13.1.2 and 13.1.3 respectively of RFC 9110 [19]."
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
#include <regex>
#include <string>

#include <HTTPRequestHandler.hh>
#include <HTTPResponse.hh>
#include <HTTPServer.hh>
#include <SockAddr.hh>

#include "AnnouncementBundleResponse.hh"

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

/** Writes @p text to @p name in @p dir and gives the file the modification time @p unix_seconds plus @p millis. */
static void writePart(const std::filesystem::path &dir, const std::string &name, const std::string &text, long long unix_seconds, int millis = 0)
{
    {
        std::ofstream out(dir / name, std::ios::binary);
        out << text;
    }
    const auto sys = std::chrono::sys_time<std::chrono::milliseconds>(std::chrono::seconds(unix_seconds) + std::chrono::milliseconds(millis));
    std::filesystem::last_write_time(dir / name, std::chrono::clock_cast<std::filesystem::file_time_type::clock>(sys));
}

static const std::optional<std::string> NONE;
static std::optional<std::string> some(const std::string &value) { return std::optional<std::string>(value); }

int main(int argc, char *argv[])
{
    SockAddr addr(sockaddr_in{.sin_family = AF_INET, .sin_port = 0, .sin_addr = {htonl(INADDR_LOOPBACK)}});
    auto handler = std::shared_ptr<HTTPRequestHandler>();
    HTTPServer server(addr, handler);

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("bundle-caching-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    /* 2026-12-01 10:00:00 UTC, and 2026-12-02 12:34:56.789 UTC, the newer of the two. */
    const long long FIRST = 1796119200;
    const long long SECOND = 1796214896;
    writePart(dir, "announcement.json", "{\"userServiceDescriptions\":[]}", FIRST);
    writePart(dir, "manifest.json", "{\"objects\":[]}", SECOND, 789);
    const std::list<std::string> parts{"announcement.json", "manifest.json"};
    const std::string cache_control("max-age=120");
    const std::string newest_date("Wed, 02 Dec 2026 12:34:56 GMT");

    const auto answer = [&](const std::optional<std::string> &if_none_match, const std::optional<std::string> &if_modified_since) {
        return bundleresponse::make(server, dir, parts, cache_control, if_none_match, if_modified_since);
    };

    const HTTPResponse plain = answer(NONE, NONE);
    const std::string etag = plain.getHeader("ETag").value_or("");

    /* ---- Case 188ae59142c0: a response that carries a message body has a strong entity tag and a modification timestamp. ---- */
    check(plain.statusCode() == 200, "188ae59142c0 the bundle is answered 200");
    check(plain.getHeader("Content-Type").value_or("").starts_with("multipart/related"),
          "188ae59142c0 the 200 carries a message body, the multipart bundle");
    check(plain.getHeader("ETag").has_value() && !etag.empty(), "188ae59142c0 the 200 includes an ETag response header field");
    check(plain.getHeader("Last-Modified").has_value(), "188ae59142c0 the 200 includes a Last-Modified response header field");
    {
        const HTTPResponse not_modified = answer(some(etag), NONE);
        check(not_modified.getHeader("ETag") == plain.getHeader("ETag") && not_modified.getHeader("Last-Modified") == plain.getHeader("Last-Modified"),
              "188ae59142c0 the 304 carries the same ETag and Last-Modified as the 200 it stands in for");
    }

    /* ---- Case fb218994bb39: the entity tag is strong. ---- */
    check(std::regex_match(etag, std::regex("\"[\\x21\\x23-\\x7e]*\"")),
          "fb218994bb39 the ETag is an opaque tag in double quotes, with no double quote inside it");
    check(!etag.starts_with("W/"), "fb218994bb39 the ETag has no weakness indicator");
    {
        const HTTPResponse again = answer(NONE, NONE);
        check(again.getHeader("Content-Type") != plain.getHeader("Content-Type"),
              "fb218994bb39 two responses for the same bundle differ in the multipart boundary");
        check(again.getHeader("ETag") == plain.getHeader("ETag"),
              "fb218994bb39 and still have the same ETag, so a client can revalidate with it");
    }
    {
        writePart(dir, "manifest.json", "{\"objects\":[1]}", SECOND, 789);
        const HTTPResponse changed = answer(NONE, NONE);
        check(changed.getHeader("ETag").has_value() && changed.getHeader("ETag") != plain.getHeader("ETag"),
              "fb218994bb39 the ETag changes when the content of a part changes");
        writePart(dir, "manifest.json", "{\"objects\":[]}", SECOND, 789);
        check(answer(NONE, NONE).getHeader("ETag") == plain.getHeader("ETag"),
              "fb218994bb39 and is the same again when the content is the same again");
    }

    /* ---- Case 5dfc4fb35c32: the modification timestamp is a Last-Modified HTTP date, the newest of the parts. ---- */
    check(std::regex_match(plain.getHeader("Last-Modified").value_or(""),
                           std::regex("(Mon|Tue|Wed|Thu|Fri|Sat|Sun), [0-9]{2} (Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) [0-9]{4} [0-9]{2}:[0-9]{2}:[0-9]{2} GMT")),
          "5dfc4fb35c32 the Last-Modified value is an HTTP date in the preferred fixed-length form");
    check(plain.getHeader("Last-Modified") == some(newest_date),
          "5dfc4fb35c32 the Last-Modified value is the modification time of the newest part, to the second");
    {
        writePart(dir, "announcement.json", "{\"userServiceDescriptions\":[]}", SECOND + 86400);
        check(answer(NONE, NONE).getHeader("Last-Modified") == some("Thu, 03 Dec 2026 12:34:56 GMT"),
              "5dfc4fb35c32 the Last-Modified value follows a part that becomes the newest");
        writePart(dir, "announcement.json", "{\"userServiceDescriptions\":[]}", FIRST);
    }

    /* ---- Case f240c281b011: the predicted time-to-live is a Cache-Control max-age. ---- */
    check(plain.getHeader("Cache-Control") == some(cache_control), "f240c281b011 the 200 states the time-to-live in Cache-Control max-age");
    check(answer(some(etag), NONE).getHeader("Cache-Control") == some(cache_control), "f240c281b011 and so does the 304");
    {
        HTTPResponse file = server.makeResponse().statusCode(200);
        bundleresponse::addCacheControlIfMissing(file, cache_control);
        check(file.getHeader("Cache-Control") == some(cache_control), "f240c281b011 a 200 for a file of the docroot that has no Cache-Control is given one");
        HTTPResponse file_304 = server.makeResponse().statusCode(304);
        bundleresponse::addCacheControlIfMissing(file_304, cache_control);
        check(file_304.getHeader("Cache-Control") == some(cache_control), "f240c281b011 a 304 for such a file is given one too");
        HTTPResponse own = server.makeResponse().statusCode(200).setHeader("Cache-Control", "max-age=5");
        bundleresponse::addCacheControlIfMissing(own, cache_control);
        check(own.getHeader("Cache-Control") == some("max-age=5"), "f240c281b011 a lifetime the response already states is kept");
        HTTPResponse missing = server.makeResponse().statusCode(404);
        bundleresponse::addCacheControlIfMissing(missing, cache_control);
        check(!missing.getHeader("Cache-Control").has_value(), "f240c281b011 a 404, which carries no resource, is given none");
    }

    /* ---- Cases d3347eb51ddf and 68379ce8962a: conditional requests with If-None-Match and If-Modified-Since. ---- */
    check(answer(NONE, NONE).statusCode() == 200, "d3347eb51ddf a request with no condition is answered 200");
    check(answer(some(etag), NONE).statusCode() == 304, "d3347eb51ddf a request with the current entity tag in If-None-Match is answered 304");
    check(answer(some("\"stale\""), NONE).statusCode() == 200, "d3347eb51ddf a request with another entity tag in If-None-Match is answered 200");
    check(answer(NONE, some(newest_date)).statusCode() == 304, "d3347eb51ddf a request with If-Modified-Since the modification time is answered 304");
    check(answer(NONE, some("Tue, 01 Dec 2026 00:00:00 GMT")).statusCode() == 200,
          "d3347eb51ddf a request with If-Modified-Since a time before the modification is answered 200");

    check(answer(some("\"stale\", " + etag + ", \"other\""), NONE).statusCode() == 304,
          "68379ce8962a an If-None-Match list that includes the current entity tag is answered 304");
    check(answer(some("*"), NONE).statusCode() == 304, "68379ce8962a If-None-Match with the wildcard is answered 304");
    check(answer(some("W/" + etag), NONE).statusCode() == 304,
          "68379ce8962a the weak form of the current entity tag matches, the comparison for If-None-Match being weak");
    check(answer(NONE, some("Thu, 03 Dec 2026 00:00:00 GMT")).statusCode() == 304,
          "68379ce8962a If-Modified-Since a time after the modification is answered 304");
    check(answer(NONE, some("Wednesday, 02-Dec-26 12:34:56 GMT")).statusCode() == 304,
          "68379ce8962a If-Modified-Since in the obsolete RFC 850 date form is read and answered 304");
    check(answer(NONE, some("Wed Dec  2 12:34:56 2026")).statusCode() == 304,
          "68379ce8962a If-Modified-Since in the obsolete asctime date form is read and answered 304");
    check(answer(NONE, some("not a date")).statusCode() == 200, "68379ce8962a an If-Modified-Since that is not a date is no condition");
    check(answer(some("\"stale\""), some("Thu, 03 Dec 2026 00:00:00 GMT")).statusCode() == 200,
          "68379ce8962a If-Modified-Since is not looked at when the request has an If-None-Match, which here does not match");
    check(answer(some(etag), some("Tue, 01 Dec 2026 00:00:00 GMT")).statusCode() == 304,
          "68379ce8962a and the matching If-None-Match decides, whatever the If-Modified-Since says");

    std::filesystem::remove_all(dir);
    std::printf("Test: AnnouncementBundleResponse Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
