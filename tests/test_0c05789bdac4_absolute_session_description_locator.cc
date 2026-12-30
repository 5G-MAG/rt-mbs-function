/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the absolute URL of a Session Description and the Content-Location of its body part, unit test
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

/* Case 0c05789bdac4. The sessionDescriptionLocator of a Distribution Session Description is an absolute http or https URL, and the body part of the Session Description in
 * the bundle has that URL as its Content-Location. The MBSF gave the relative path "<key>.sdp" for both. The URL is the one under which the co-located server serves the
 * Session Description: the bundle URL of the Ingest Session at MBS-1 with the name of the document below it.
 *
 * TS 26.517 V19.3.0 Table 5.2.4-1: “sessionDescriptionLocator | AbsoluteUrl | M | 1 | URL to a Session Description document carrying the Session Description parameters for this MBS Distribution Session as defined in table 4.5.8-1 of TS 26.502 [6]. For details, refer to clause 5.2.5.”
 * TS 26.510 V19.2.0 Table 7.3.2-1: “AbsoluteUrl | string | Absolute Uniform Resource Locator, conforming with the absolute-URI production of the URI Generic Syntax in which the scheme part is http or https. The query suffix is permitted but the fragment suffix is not. | RFC 3986 [35], section 4.3”
 * TS 26.517 V19.3.0 clause 5.3.1A: “- Every other body part in the entity shall have a URI indicated in its Content-Location header per RFC 2557 [39] so that it may be cross-referenced by other resources in the same entity. The value of this header may be an absolute URI, or it may be expressed as a path that can be resolved relative to the base URI of the enclosing body part using the rules specified in clause 5 of [39].”
 *
 * The OpenAPI of annex A.2.1 types the property as Uri, which an absolute URL satisfies as well. The daemon test of the same case (..._at_daemon) shows the URL in the
 * announcement and in the bundle that the real server answers; this one covers the functions behind it: bundleurl::sessionDescriptionLocator() and the Content-Location of
 * a part whose file says where it is (MultipartMime::addFile()). */

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "AnnouncementBundleUrl.hh"
#include "MultipartMime.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;

static size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

static size_t count_of(const std::string &text, const std::string &needle)
{
    size_t n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size())) n++;
    return n;
}

int main()
{
    const std::string base = "http://127.0.0.1:7777/x-5gmag-service-announcements/v1/mbs-1/user-data-ingest-session/ing-1/";

    /* The URL of the Session Description. */
    {
        const std::string locator = bundleurl::sessionDescriptionLocator("127.0.0.1:7777", "ing-1", "K1");
        CHECK(locator == base + "K1.sdp", "0c05789bdac4 the locator is the bundle URL of the Ingest Session at MBS-1 and the name of the Session Description below it");
        CHECK(locator.starts_with("http://") && locator.find('#') == std::string::npos, "0c05789bdac4 the locator is an absolute http URL without a fragment");
    }
    {
        const std::string locator = bundleurl::sessionDescriptionLocator("mbsf.example:8443", "ing-1", "K1", true);
        CHECK(locator.starts_with("https://mbsf.example:8443/") && locator.ends_with("/ing-1/K1.sdp"), "0c05789bdac4 the scheme is https where the co-located server is served with TLS");
    }
    {
        /* A key that is not one segment of a URL is written as one, so the locator is still one absolute URL with no query and no fragment. */
        const std::string locator = bundleurl::sessionDescriptionLocator("127.0.0.1:7777", "ing-1", "a?b#c/d e");
        const std::string name = locator.substr(base.size());
        CHECK(locator.starts_with(base) && name == "a%3Fb%23c%2Fd%20e.sdp", "0c05789bdac4 a key with a '?', a '#', a '/' and a space is one segment of the URL");
        CHECK(locator.find('#') == std::string::npos && locator.find('?') == std::string::npos && locator.find(' ') == std::string::npos,
              "0c05789bdac4 the locator of such a key has no fragment, no query and no space");
    }
    {
        /* Without a co-located server there is no URL to be absolute against: the name stands, as the files of the document root are named. */
        CHECK(bundleurl::sessionDescriptionLocator(std::string(), "ing-1", "K1") == "K1.sdp", "0c05789bdac4 without the authority of a co-located server the locator is the name of the document");
    }

    /* The Content-Location of the body part of a file that says where it is. */
    {
        const std::filesystem::path dir = std::filesystem::temp_directory_path() / "mbsf_0c05789bdac4_test";
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        std::filesystem::create_directories(dir / ".metadata");
        { std::ofstream out(dir / "K1.sdp", std::ios::binary); out << "v=0\r\ns=session\r\n"; }
        { std::ofstream out(dir / ".metadata" / "K1.sdp", std::ios::binary); out << "Content-Type: application/sdp\r\nContent-Location: " << base << "K1.sdp\r\n"; }
        { std::ofstream out(dir / "K2.sdp", std::ios::binary); out << "v=0\r\ns=other\r\n"; }
        { std::ofstream out(dir / ".metadata" / "K2.sdp", std::ios::binary); out << "Content-Type: application/sdp\r\n"; }

        MultipartMime bundle(MultipartMime::RELATED);
        bundle.addFile(dir, "K1.sdp");
        bundle.addFile(dir, "K2.sdp");
        const std::string text(bundle.body().begin(), bundle.body().end());
        CHECK(text.find("Content-Location: " + base + "K1.sdp\r\n") != std::string::npos, "0c05789bdac4 the body part of a Session Description has its absolute URL as Content-Location");
        CHECK(text.find("Content-Location: K1.sdp\r\n") == std::string::npos && count_of(text, "Content-Location: ") == 2,
              "0c05789bdac4 and no second Content-Location with the name of the file, one for each part");
        CHECK(text.find("Content-Location: K2.sdp\r\n") != std::string::npos, "0c05789bdac4 a file that does not say where it is has the name of the file as Content-Location, as it had");
        std::filesystem::remove_all(dir, ec);
    }

    std::fprintf(stderr, "%zu checks, %zu failed\n", total, failed);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
