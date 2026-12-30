/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the Application Service Entry Point documents of an announced Distribution Session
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

/* Case 70dea6ff521f (which Distribution Sessions have entry points) and case 197d5219279a (the format of an entry point).
 *
 * TS 26.517 V19.3.0 clause 5.2.4: “All members of the applicationServiceDescription array shall reference an Application Service Entry Point document (see clause 5.2.6A) that describes an MBS Distribution Session using the Object Distribution Method as specified in clause 6.”
 *
 * TS 26.502 V19.6.0 clause B.2.1: “OBJECT_STREAMING: Object acquisition identifiers contains the URL paths of one or more Application Service Entry Point documents (e.g., a DASH MPD).”
 *
 * TS 26.502 V19.6.0 clause B.2.1: “OBJECT_COLLECTION: Object acquisition identifiers contains the URL path of an object manifest describing a set of objects to be distributed once.”
 *
 * TS 26.502 V19.6.0 clause B.2.1: “OBJECT_SINGLE: Object acquisition identifiers contains a list of object URL paths that are pulled by the MBSTF relative to the provisioned Object ingest base URL and each distributed once on the MBS Distribution Session.”
 *
 * TS 26.517 V19.3.0 clause 5.2.6A: “The Application Service Entry Point document shall follow a format consistent with the value of contentType indicated as specified in clause 5.2.6.”
 *
 * TS 26.517 V19.3.0 clause 5.2.6: “Format of the document referenced by entryPointLocator. This shall be a MIME content type, for example application/dash+xml.”
 *
 * The identifiers of an OBJECT_STREAMING session are the entry point documents, those of the other operating modes are an object manifest or objects, so only a
 * streaming session has members of the array. The content type of a document is given by the format that the MBSF knows for its extension, not by the types
 * that the host has registered, and a document that no entry point format describes is not announced as an entry point of the type application/octet-stream. */

#include <cstdio>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "ApplicationServiceDesc.hh"
#include "ApplicationServiceEntryPointRules.hh"

#include "openapi/model/CJson.hh"

using namespace com::fiveg_mag::ref_tools::mbsf;
using fiveg_mag_reftools::CJson;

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

static std::string type_of(const std::string &locator)
{
    const auto type = entrypoint::contentType(locator);
    return type ? *type : std::string("(none)");
}

int main()
{
    /* 197d5219279a: the format of the document */
    check(type_of("manifest.mpd") == "application/dash+xml", "197d5219279a a DASH MPD is application/dash+xml");
    check(type_of("live/MANIFEST.MPD") == "application/dash+xml", "197d5219279a the extension is taken in any case");
    check(type_of("live/manifest.mpd?token=a.b#c") == "application/dash+xml", "197d5219279a a query or a fragment is not part of the extension");
    check(type_of("master.m3u8") == "application/vnd.apple.mpegurl", "197d5219279a an HLS playlist is application/vnd.apple.mpegurl");
    check(type_of("index.html") == "text/html", "197d5219279a an HTML page is text/html");
    check(type_of("index.htm") == "text/html", "197d5219279a an .htm page is text/html");
    check(type_of("segment-1.m4s") == "(none)", "197d5219279a a media segment is not an entry point format");
    check(type_of("data.bin") == "(none)", "197d5219279a an unknown extension has no format, not application/octet-stream");
    check(type_of("README") == "(none)", "197d5219279a a path without an extension has no format");
    check(type_of("dir.mpd/file") == "(none)", "197d5219279a a dot in a directory is not an extension");

    /* the member of the array carries the type, and does not take it from the host */
    {
        ApplicationServiceDesc mpd("http://mbstf.example/live/manifest.mpd");
        const CJson json(mpd.json(false));
        check(json.getObjectItemCaseSensitive("entryPointLocator").isString() &&
                  std::string(json.getObjectItemCaseSensitive("entryPointLocator")) == "http://mbstf.example/live/manifest.mpd",
              "197d5219279a the member names the locator of the document");
        check(json.getObjectItemCaseSensitive("contentType").isString() && std::string(json.getObjectItemCaseSensitive("contentType")) == "application/dash+xml",
              "197d5219279a the member of an MPD carries application/dash+xml");
    }
    {
        bool refused = false;
        try {
            ApplicationServiceDesc unknown("http://mbstf.example/live/data.xyz");
        } catch (const std::invalid_argument &) {
            refused = true;
        }
        check(refused, "197d5219279a a document of a format that is not known is not made into a member of the array");
    }
    {
        ApplicationServiceDesc given("http://mbstf.example/live/manifest.mpd", std::string("application/dash+xml"));
        const CJson json(given.json(false));
        check(json.getObjectItemCaseSensitive("contentType").isString() && std::string(json.getObjectItemCaseSensitive("contentType")) == "application/dash+xml",
              "197d5219279a a content type that is given is announced as it is");
    }

    /* 70dea6ff521f: which sessions */
    const std::vector<std::string> ids{"manifest.mpd", "alt/master.m3u8", "extra.bin"};
    const std::string prefix = "http://mbstf.example/live/";
    {
        /* This release permits one Application Service Description for each Distribution Session Description (case cf253ebc0ef1), so of the two documents the first is the member. */
        const auto members = entrypoint::announced(true, prefix, ids);
        check(members.size() == 1, "70dea6ff521f an OBJECT_STREAMING session has a member for its entry point document, one in this release");
        check(members.size() == 1 && members[0].locator == prefix + "manifest.mpd" && members[0].contentType == "application/dash+xml",
              "70dea6ff521f the member has the locator and the type of the first document of the identifiers");
    }
    {
        const auto members = entrypoint::announced(false, prefix, ids);
        check(members.empty(), "70dea6ff521f a session of another operating mode has no members, as its identifiers name an object manifest or objects");
    }
    {
        const auto members = entrypoint::announced(true, prefix, {"data.bin"});
        check(members.empty(), "70dea6ff521f a streaming session with no document of a known format has no members");
    }

    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
