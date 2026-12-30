#ifndef _MBS_F_ASSOCIATED_PROCEDURE_RULES_HH_
#define _MBS_F_ASSOCIATED_PROCEDURE_RULES_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the Associated Delivery Procedure Description of a download session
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

#include <optional>
#include <string>
#include <vector>

#include "common.hh"
#include "LocatorName.hh"

MBSF_NAMESPACE_START

/** The Associated Delivery Procedure Description (ADPD) of an Object Distribution Session, the XML of TS 26.346 clause 9.5.1 (media type
 * application/mbms-associated-procedure-description+xml), made from the MBS Distribution Session parameters of the object repair, which the MBSF announces as JSON in the
 * Distribution Session Description. The ADPD is for the download session in which it is sent in-band, and a new one sent later overwrites the parameters of the earlier one.
 *
 * What the parameters of the MBS Distribution Session say, and what they leave out:
 * - the file repair after the session (postFileRepair): the object repair base URL as the serviceURI, and the object repair back-off parameters of the post-session repair
 *   (offsetTime, absent when not given, which is 0 after the session; randomTimePeriod, assumed 0 when omitted, and a required attribute of the schema);
 * - the file repair during the session (inSessionRepair of the Release 19 extension): the object distribution base URL, the object repair base URL, the back-off
 *   parameters of the in-session repair and the repair limit percentage;
 * - the reception reporting and the consumption reporting have no parameter of the MBS Distribution Session (reception reporting for MBS User Services is for future study,
 *   and the Nmbsf API has no attribute for a consumption reporting configuration), so the ADPD has neither postReceptionReport nor consumptionReport.
 *
 * Pure functions, so the rules can be exercised without a live Open5GS.
 */
namespace adpd {

/** The file repair after the session. */
struct PostSessionRepair {
    std::optional<unsigned long> offsetTime;           //!< absent: 0 after the session
    unsigned long randomTimePeriod = 0;                //!< assumed 0 when the parameters omit it
    std::vector<std::string> serviceUris;              //!< the object repair base URL
};

/** The file repair during the session. */
struct InSessionRepair {
    std::optional<std::string> objectDistributionBaseLocator;
    std::vector<std::string> objectRepairBaseLocators;
    std::optional<unsigned long> offsetTime;           //!< absent: determined by the in-band parameters of the session
    std::optional<unsigned long> randomTimePeriod;
    std::optional<unsigned long> repairLimitPercentage;
};

struct Description {
    std::optional<PostSessionRepair> postFileRepair;
    std::optional<InSessionRepair> inSessionRepair;
};

/** The media type of an Associated Delivery Procedure Description.
 * Basis: 3GPP TS 26.346 V19.3.0, clause 9.2. */
inline const char *mediaType() { return "application/mbms-associated-procedure-description+xml"; }

/** The URL that identifies the ADPD of the Distribution Session in the FLUTE session: the key of the Distribution Session as a segment of a URL and .adpd.xml, relative to the base of the session. */
inline std::string location(const std::string &dist_session_info_key)
{
    return locatorname::segment(dist_session_info_key) + ".adpd.xml";
}

namespace detail {

inline std::string escape(const std::string &text)
{
    std::string out;
    for (const char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out += c; break;
        }
    }
    return out;
}

inline std::string attribute(const char *name, const std::optional<unsigned long> &value)
{
    return value ? std::string(" ") + name + "=\"" + std::to_string(*value) + "\"" : std::string();
}

} // namespace detail

/** The ADPD of @p description as XML. The elements follow the sequence of the schema: postFileRepair, the schema version, the delimiter, the Release 19 inSessionRepair
 * and the delimiter. The network sets the content of schemaVersion to 3 in this version of the specification.
 * Basis: 3GPP TS 26.346 V19.3.0, clause 9.5.1. */
inline std::string generate(const Description &description)
{
    std::string xml("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                    "<associatedProcedureDescription xmlns=\"urn:3gpp:metadata:2005:MBMS:associatedProcedure\" xmlns:sv=\"urn:3gpp:metadata:2009:MBMS:schemaVersion\""
                    " xmlns:r19=\"urn:3gpp:metadata:2005:MBMS:associatedProcedure-rel-19-extension\">\n");
    if (description.postFileRepair && !description.postFileRepair->serviceUris.empty()) {
        const PostSessionRepair &post = *description.postFileRepair;
        xml += "  <postFileRepair" + detail::attribute("offsetTime", post.offsetTime) + detail::attribute("randomTimePeriod", post.randomTimePeriod) + ">\n";
        for (const auto &uri : post.serviceUris) xml += "    <serviceURI>" + detail::escape(uri) + "</serviceURI>\n";
        xml += "  </postFileRepair>\n";
    }
    xml += "  <sv:schemaVersion>3</sv:schemaVersion>\n  <sv:delimiter>1</sv:delimiter>\n";
    if (description.inSessionRepair) {
        const InSessionRepair &in_session = *description.inSessionRepair;
        xml += "  <r19:inSessionRepair" + detail::attribute("offsetTime", in_session.offsetTime) + detail::attribute("randomTimePeriod", in_session.randomTimePeriod) +
               detail::attribute("repairLimitPercentage", in_session.repairLimitPercentage) + ">\n";
        if (in_session.objectDistributionBaseLocator) {
            xml += "    <r19:objectDistributionBaseLocator>" + detail::escape(*in_session.objectDistributionBaseLocator) + "</r19:objectDistributionBaseLocator>\n";
        }
        for (const auto &locator : in_session.objectRepairBaseLocators) xml += "    <r19:objectRepairBaseLocator>" + detail::escape(locator) + "</r19:objectRepairBaseLocator>\n";
        xml += "  </r19:inSessionRepair>\n";
    }
    xml += "  <sv:delimiter>1</sv:delimiter>\n</associatedProcedureDescription>\n";
    return xml;
}

/** Whether the ADPD @p now is to be sent in-band: the Distribution Session is a download session whose replica is ACTIVE at the MBSTF (the session that is sending), and what
 * the parameters say is not what the clients were given (@p sent is what the announcement or the last ADPD said; empty when none has been made yet, so that the first one is
 * the baseline and is not sent).
 * Basis: 3GPP TS 26.346 V19.3.0, clause 9.2. */
inline bool toSend(bool object_distribution, bool replica_active, const std::string &sent, const std::string &now)
{
    return object_distribution && replica_active && !sent.empty() && sent != now;
}

} // namespace adpd

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_ASSOCIATED_PROCEDURE_RULES_HH_ */
