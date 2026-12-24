#ifndef _MBS_F_PCF_CLIENT_HH_
#define _MBS_F_PCF_CLIENT_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: the MBSF as the NF service consumer of the PCF and the BSF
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

#include "ogs-sbi.h"

#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "common.hh"
#include "Open5GSEvent.hh"
#include "Open5GSSBIObject.hh"
#include "PcfFlow.hh"
#include "PcfRules.hh"

MBSF_NAMESPACE_START

/** The requests of the MBSF to the BSF (Nbsf_Management) and to the PCF (Npcf_MBSPolicyAuthorization) for the MBS Application Session Context of one MBS
 * Session, which the NF service consumer side of TS 29.513 clause 5.7 sends.
 *
 * pcfflow::Context decides what is asked and in which order; this class sends it as the transport of the context: the BSF and the PCF are discovered at the NRF
 * (the PCF that the BSF named by its NF instance identifier, if it named one), the request is made with pcfrules::Request, and the answer, or the lack of it,
 * is given back to the context. Every request goes through the SBI client of Open5GS, whose events are given to the static member functions below by the
 * event handler of the MBSF.
 *
 * The TMGI is not allocated here: the MBSF allocates it with the MB-SMF before it starts the context, so the identifier of the MBS session is known.
 */
class PcfClient : public pcfflow::Transport, public std::enable_shared_from_this<PcfClient> {
public:
    static std::shared_ptr<PcfClient> create() { return std::shared_ptr<PcfClient>(new PcfClient()); }
    PcfClient(const PcfClient &) = delete;
    PcfClient &operator=(const PcfClient &) = delete;
    virtual ~PcfClient();

    pcfflow::Context &flow() { return m_flow; }
    const pcfflow::Context &flow() const { return m_flow; }

    /* pcfflow::Transport */
    void tmgiAllocate() override;
    void bsfBinding(const std::string &mbs_session_id) override;
    void pcfCreate(const std::optional<std::string> &pcf_nf_instance_id, const std::string &body) override;
    void pcfPatch(const std::string &context_id, const std::string &body) override;
    void pcfDelete(const std::string &context_id) override;

    /** An answer of the BSF or of the PCF to a request of a client: the event of the SBI client for it. True when the event was the answer to one of those
     * requests, which is then handled. */
    static bool processEvent(Open5GSEvent &event);
    /** The NRF has answered the discovery that a request of a client waits for: the request goes to the instance that it found, or fails with no instance.
     * True when the transaction is a request of a client (and then @p consumed says whether the transaction is the SBI client's from here on). */
    static bool handleDiscover(ogs_sbi_nf_instance_t *nf_instance, ogs_sbi_xact_t *xact, bool &consumed);
    /** The NRF could not give an instance for the discovery that a request of a client waits for, or answered it with an error. True when the transaction
     * is a request of a client: the context is told there is no answer. */
    static bool discoveryFailed(ogs_sbi_xact_t *xact);
    /** The request of a client got no answer in time. True when the transaction is a request of a client: the context is told there is no answer, and the
     * transaction is removed. */
    static bool requestTimedOut(ogs_sbi_xact_t *xact, ogs_pool_id_t xact_id);

private:
    enum class Step { BSF, CREATE, PATCH, DELETE };
    struct Pending {
        std::shared_ptr<PcfClient> client;
        Step step;
    };

    PcfClient();

    void send(Step step, const pcfrules::Request &request);
    void answered(Step step, int status, const std::optional<std::string> &location, const std::string &content);
    static ogs_sbi_request_t *buildRequest(void *context, void *data);
    static std::optional<Pending> take(ogs_sbi_xact_t *xact);

    pcfflow::Context m_flow;
    std::unique_ptr<Open5GSSBIObject> m_sbiObject;
    /* the instance of the PCF that holds the context, once a request has been sent to it */
    std::string m_pcfNfInstanceId;

    static std::recursive_mutex s_mutex;
    static std::map<ogs_sbi_xact_t*, Pending> s_pending;
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_PCF_CLIENT_HH_ */
