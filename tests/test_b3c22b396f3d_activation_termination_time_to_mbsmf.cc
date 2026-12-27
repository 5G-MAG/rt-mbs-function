/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: the MBS activation time and termination time of an MBS Session given to the MB-SMF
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

/* Case b3c22b396f3d, the MBSF as the function that populates the Nmbsmf_MBSSession_Create parameters at the MB-SMF.
 *
 * TS 26.502 V19.6.0 clause 4.5.9: “In addition, the following parameters to the Nmbsmf_MBSSession_Create service operation defined in clause 9.1.3.6 of TS
 * 23.247 [5] shall be populated as indicated in table 4.5.9-2 below.”
 * TS 26.502 V19.6.0 table 4.5.9-2: “MBS activation time | MBS User Data Ingest Session | 4.5.5 | Active period”
 * TS 26.502 V19.6.0 table 4.5.9-2: “MBS termination time | MBS User Data Ingest Session | 4.5.5 | Active period”
 * The Active periods of the MBS User Data Ingest Session are those the Application Provider gives (actPeriods or actPeriodsRepRule); an Ingest Session without
 * them is active until further notice and has neither time. What the library carries to the MB-SMF is start_time and termination_time of its session (the
 * Create request has them as activationTime and terminationTime; the library sends them in the Create only), which the MBSF has to set from the range of the
 * Active periods: MBSMFMBSSession::setActiveTimeRange(). The MBS Session stays the same one over all the active periods, so it is the range from the first
 * start to the last end.
 *
 * This is that setter: both times, one of them, none (which takes a time away, as when the periods end up open), and the value in the unit of the library
 * (microseconds since the epoch, as ogs_time_now()).
 *
 * The same table gives two more parameters, which the MBSF selects from its configuration (mbsf.mbsSessionDnn and mbsf.mbsSessionSnssai):
 * TS 26.502 V19.6.0 table 4.5.9-2: “Data Network Name (DNN) | Selected by MBSF based on MBS Application Provider authorisation. | N/A | Not applicable.”
 * TS 26.502 V19.6.0 table 4.5.9-2: “Single-Network Slice Selection Assistance Information (S-NSSAI) | Selected by MBSF based on MBS Application Provider authorisation. | N/A | Not applicable.”
 * What a value of the configuration has to be:
 * TS 23.003 V19.9.0 clause 9.1.1: “The APN Network Identifier shall contain at least one label and shall have, after encoding as defined in clause 9.1 above, a maximum length of 63 octets.”
 * TS 23.003 V19.9.0 clause 9.1.1: “An APN Network Identifier shall not start with any of the strings "rac", "lac", "sgsn" or "rnc", and it shall not end in ".gprs", i.e. the last label of the APN Network Identifier shall not be "gprs".”
 * TS 23.003 V19.9.0 clause 28.4.2: “The SD field has a reserved value "no SD value associated with the SST" defined as hexadecimal FFFFFF.” */

#include "ogs-app.h"
#include "ogs-core.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"
#include "openapi/model/nf_type.h"

#include <chrono>
#include <cstdio>
#include <optional>
#include <string>

#include "mb-smf-service-consumer.h"

#include "MBSMFMBSSession.hh"

/* Link seam, not test behaviour: see test_mbsmf_tmgi.cc, which explains why these five stand in for UserDataIngSession.cc here. */
MBSF_NAMESPACE_START
bool UserDataIngSession::tmgi(mb_smf_sc_tmgi_t *, const UserDataIngDistSessId &) { return true; }
void UserDataIngSession::setMBSSessionFlag(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionDeleted(const UserDataIngDistSessId &) {}
void UserDataIngSession::setMBSSessionFailureFlag(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
void UserDataIngSession::setMBSSessionUpdateResult(const UserDataIngDistSessId &,
        const std::optional<fiveg_mag_reftools::ProblemCause> &,
        const std::optional<fiveg_mag_reftools::CJson> &) {}
MBSF_NAMESPACE_STOP

using TimePoint = std::chrono::system_clock::time_point;

static TimePoint at_second(long long seconds_since_epoch)
{
    return TimePoint(std::chrono::seconds(seconds_since_epoch));
}

int main(int argc, char *argv[])
{
    ogs_app_initialize("1.0.0", "test_mbsmf_tmgi.yaml", (const char* const*)argv);
    ogs_sbi_context_init(OpenAPI_nf_type_AF);
    mb_smf_sc_parse_config("mbsmfsc");

    size_t total = 0, failed = 0;

#define CHECK(cond, msg) do { \
    total++; \
    if (!(cond)) { failed++; std::fprintf(stderr, "FAILED: %s\n", msg); } \
    else { std::fprintf(stderr, "OK: %s\n", msg); } \
} while (0)

    /* Never destroyed, as in test_mbsmf_tmgi.cc: the destructor releases the session at the MB-SMF, which needs a running SBI client stack. */
    mb_smf_sc_mbs_session_t *raw = mb_smf_sc_mbs_session_new();
    auto *session = new MBSF_NAMESPACE::MBSMFMBSSession(raw);

    CHECK(raw->start_time == nullptr && raw->termination_time == nullptr,
          "precondition: a session of the library has neither an activation time nor a termination time");

    const TimePoint first_start = at_second(1767225600);   /* 2026-01-01T00:00:00Z */
    const TimePoint last_end = at_second(1767229200);      /* 2026-01-01T01:00:00Z */

    session->setActiveTimeRange(first_start, last_end);
    CHECK(raw->start_time != nullptr && *raw->start_time == ogs_time_from_sec(1767225600),
          "the start of the first active period is the activation time, in microseconds since the epoch");
    CHECK(raw->termination_time != nullptr && *raw->termination_time == ogs_time_from_sec(1767229200),
          "the end of the last active period is the termination time, in microseconds since the epoch");

    const TimePoint later_end = at_second(1767232800);
    session->setActiveTimeRange(first_start, later_end);
    CHECK(raw->start_time != nullptr && *raw->start_time == ogs_time_from_sec(1767225600) &&
          raw->termination_time != nullptr && *raw->termination_time == ogs_time_from_sec(1767232800),
          "a second range replaces the times of the first");

    session->setActiveTimeRange(first_start, std::nullopt);
    CHECK(raw->start_time != nullptr && raw->termination_time == nullptr,
          "a range with a start and no end gives an activation time and no termination time");

    session->setActiveTimeRange(std::nullopt, last_end);
    CHECK(raw->start_time == nullptr && raw->termination_time != nullptr && *raw->termination_time == ogs_time_from_sec(1767229200),
          "a range with an end and no start gives a termination time and no activation time");

    session->setActiveTimeRange(std::nullopt, std::nullopt);
    CHECK(raw->start_time == nullptr && raw->termination_time == nullptr,
          "an Ingest Session without active periods gives no time: it is active until further notice");

    /* A sub-second part of the instant is kept in the value given to the library. */
    session->setActiveTimeRange(first_start + std::chrono::milliseconds(250), last_end);
    CHECK(raw->start_time != nullptr && *raw->start_time == ogs_time_from_sec(1767225600) + 250000,
          "the part of a second of an instant is kept");

    /* The Data Network Name and the S-NSSAI */
    namespace net = com::fiveg_mag::ref_tools::mbsf::mbssessionnetwork;
    CHECK(net::parseDnn("mbs.example") == std::optional<std::string>("mbs.example") && net::parseDnn("internet") && net::parseDnn("mbs-1.operator.com"),
          "a Data Network Name is one or more labels of letters, digits and hyphens");
    CHECK(!net::parseDnn("") && !net::parseDnn("*") && !net::parseDnn("a..b") && !net::parseDnn(".a") && !net::parseDnn("a b") && !net::parseDnn("a_b"),
          "an empty name, the wildcard, an empty label and characters that are no label's are no name");
    CHECK(!net::parseDnn(std::string(63, 'a')) && net::parseDnn(std::string(62, 'a')),
          "the name has at most 63 octets once encoded");
    CHECK(!net::parseDnn("rac1.example") && !net::parseDnn("lac") && !net::parseDnn("sgsn.example") && !net::parseDnn("rnc2") && !net::parseDnn("race.example") && net::parseDnn("trac.example"),
          "a name does not start with the strings rac, lac, sgsn or rnc (race starts with rac, trac does not)");
    CHECK(!net::parseDnn("mbs.gprs") && !net::parseDnn("gprs") && net::parseDnn("gprs.mbs") && net::parseDnn("mbsgprs"),
          "and does not end in the label gprs");
    CHECK(net::parseSnssai("1", "") && net::parseSnssai("1", "")->sst == 1 && !net::parseSnssai("1", "")->sd, "an S-NSSAI of the SST alone has no SD");
    CHECK(net::parseSnssai("128", "00007b") && *net::parseSnssai("128", "00007b")->sd == "00007B", "the SD is six hexadecimal digits, kept in upper case");
    CHECK(!net::parseSnssai("256", "") && !net::parseSnssai("", "") && !net::parseSnssai("-1", "") && !net::parseSnssai("1a", ""), "the SST is a number from 0 to 255");
    CHECK(!net::parseSnssai("1", "12345") && !net::parseSnssai("1", "1234567") && !net::parseSnssai("1", "00007G") && !net::parseSnssai("1", "FFFFFF"),
          "the SD is six hexadecimal digits, and not the value that stands for none");
    CHECK(net::snssaiJson(*net::parseSnssai("1", "00007B")) == "{\"sst\":1,\"sd\":\"00007B\"}" && net::snssaiJson(*net::parseSnssai("2", "")) == "{\"sst\":2}",
          "the Snssai of the context at the PCF has sst and, where there is one, sd");

    CHECK(raw->dnn == nullptr && raw->snssai == nullptr, "precondition: a session of the library has neither a DNN nor an S-NSSAI");
    session->setNetwork(std::string("mbs.example"), net::parseSnssai("1", "00007B"));
    CHECK(raw->dnn != nullptr && std::string(raw->dnn) == "mbs.example", "the DNN of the configuration is the DNN of the MBS Session");
    CHECK(raw->snssai != nullptr && raw->snssai->sst == 1 && raw->snssai->sd.v == 0x00007B, "and the S-NSSAI of the configuration is its S-NSSAI");
    session->setNetwork(std::string("other.example"), net::parseSnssai("5", ""));
    CHECK(raw->dnn != nullptr && std::string(raw->dnn) == "other.example" && raw->snssai != nullptr && raw->snssai->sst == 5 &&
          raw->snssai->sd.v == OGS_S_NSSAI_NO_SD_VALUE, "a second selection replaces the first, an S-NSSAI without SD has the value for none");
    session->setNetwork(std::nullopt, std::nullopt);
    CHECK(raw->dnn == nullptr && raw->snssai == nullptr, "no configuration gives the MB-SMF neither, which selects them itself");

    std::fprintf(stderr, "%zu/%zu checks passed\n", total - failed, total);
    return failed == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
