#ifndef _MBSF_NMB2_BUILD_HH_
#define _MBSF_NMB2_BUILD_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Nmb2 DistSession Build class
 ******************************************************************************
 * Copyright: (C)2025 British Broadcasting Corporation
 * Author(s): Dev Audsin <dev.audsin@bbc.co.uk>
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

#include <string>
#include <utility>

#include "ogs-sbi.h"

#include "common.hh"

MBSF_NAMESPACE_START

class Nmb2Build {
public:
    Nmb2Build();
    Nmb2Build(Nmb2Build &&other) = delete;
    Nmb2Build(const Nmb2Build &other) = delete;
    Nmb2Build &operator=(Nmb2Build &&other) = delete;
    Nmb2Build &operator=(const Nmb2Build &other) = delete;

    static ogs_sbi_request_t *buildNmb2DistSession(void *context, void *data);
    static ogs_sbi_request_t *buildNmb2DistSessionDelete(void *context, void *data);
    static ogs_sbi_request_t *buildNmb2DistSessionPatch(void *context, void *data);

    /** What the requests next to the Distribution Session are built from, passed as the data of the build function. The build function reads it and keeps
     *  nothing of it. */
    struct AsideArgs {
        /** The Ingest Session identifier and the key of the Distribution Session in it. */
        std::pair<std::string, std::string> ids;
        /** The identifier that the MBSF gave the Distribution Session at the MBSTF. */
        std::string distSessionId;
        /** The identifier of the subscription, for its removal or its update. */
        std::string subscriptionId;
        /** The new expiration time that the update of the subscription asks for. */
        std::string expiryTime;
        /** The file that the in-band metadata request gives the MBSTF to send in the FLUTE session: its media type, the URL that identifies it in the session, and its content. */
        std::string contentType;
        std::string contentLocation;
        std::string content;
    };
    /** The in-band metadata of the Distribution Session: a POST of a file (a new version of the Session Description) that the MBSTF sends in the FLUTE session of the download session.
     *  The operation is the MBSTF's, TS 29.581 has none: see InBandMetadataRules.hh.
     *  Basis: 3GPP TS 26.346 V19.3.0, clause 9.3.7.3. */
    static ogs_sbi_request_t *buildNmb2InBandMetadata(void *context, void *data);
    /** Nmbstf_MBSDistributionSession_StatusSubscribe: a POST of the StatusSubscribeReqData to the subscriptions of the Distribution Session.
     *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.2. */
    static ogs_sbi_request_t *buildNmb2DistSessionStatusSubscribe(void *context, void *data);
    /** Nmbstf_MBSDistributionSession_StatusSubscribe to update a subscription: a PATCH of the individual subscription, which asks for a new expiration time.
     *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.6.3. */
    static ogs_sbi_request_t *buildNmb2DistSessionStatusUpdate(void *context, void *data);
    /** Nmbstf_MBSDistributionSession_StatusUnsubscribe: a DELETE of the subscription.
     *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.7.1. */
    static ogs_sbi_request_t *buildNmb2DistSessionStatusUnsubscribe(void *context, void *data);
    /** Nmbstf_MBSDistributionSession_Retrieve: a GET of the Distribution Session.
     *  Basis: 3GPP TS 29.581 V19.3.0, clause 5.2.2.5.1. */
    static ogs_sbi_request_t *buildNmb2DistSessionRetrieve(void *context, void *data);

private:
    ogs_sbi_request_t *m_request;
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_NMB2_BUILD_HH_ */
