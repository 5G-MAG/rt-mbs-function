#ifndef _MBS_F_PCF_FLOW_HH_
#define _MBS_F_PCF_FLOW_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function (MBSF): the procedures with the PCF for an MBS Session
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

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "common.hh"
#include "PcfRules.hh"

MBSF_NAMESPACE_START

/** The MBS Application Session Context of one MBS Session at the PCF: the steps that the MBSF takes to create it, modify it and delete it, in the order
 * of the procedures of TS 29.513 clause 5.7 and TS 23.247 clauses 7.1.1.3, 7.1.1.7 and 7.1.1.5.
 *
 * Nothing here sends a request: the Transport does, and the answers are given back through the member functions that are named after them. So the order
 * of the steps and what each answer leads to can be exercised without a PCF, a BSF or an NRF. One request is out at a time.
 */
namespace pcfflow {

/** What carries the requests of the procedures: the requests to the MB-SMF, the BSF and the PCF, whose NFs it discovers. */
class Transport {
public:
    virtual ~Transport() {}

    /** Ask the MB-SMF to allocate a TMGI for the MBS session (Nmbsmf_TMGI_Allocate), answered by Context::tmgiAllocated(). */
    virtual void tmgiAllocate() = 0;

    /** Ask the BSF for the PCF that serves the MBS session (Nbsf_Management_Discovery of the PCF for an MBS Session Binding, with the MbsSessionId as JSON
     * text), answered by Context::bindingAnswered(). */
    virtual void bsfBinding(const std::string &mbs_session_id) = 0;

    /** POST @p body to the "MBS Application Session Contexts" collection of the PCF (the one the BSF named by NF instance identifier, or one discovered
     * at the NRF where there is none), answered by Context::createAnswered(). */
    virtual void pcfCreate(const std::optional<std::string> &pcf_nf_instance_id, const std::string &body) = 0;

    /** PATCH the Individual MBS Application Session Context @p context_id with @p body at the PCF that holds it, answered by Context::patchAnswered(). */
    virtual void pcfPatch(const std::string &context_id, const std::string &body) = 0;

    /** DELETE the Individual MBS Application Session Context @p context_id at the PCF that holds it, answered by Context::deleteAnswered(). */
    virtual void pcfDelete(const std::string &context_id) = 0;
};

/** What the MBSF knows of the MBS Session when it creates its context at the PCF. */
struct CreateInput {
    std::string mbsSessionId;        /**< MbsSessionId as JSON text, empty when the Application Provider gave none (a TMGI is allocated first) */
    std::string mbsServInfo;         /**< MbsServiceInfo as JSON text, empty when there is none */
    std::string dnn;                 /**< empty when there is none */
    std::string snssai;              /**< Snssai as JSON text, empty when there is none */
    bool locationDependent = false;  /**< the MBS session is an instance of a location dependent MBS service */
    bool lookupBinding = true;       /**< the BSF is asked for the PCF of a location dependent MBS session; off for a deployment with a single PCF, where it is not needed */
};

/** The outcome of the creation of the context. */
struct CreateResult {
    bool ok = false;
    std::string mbsSessionId;                     /**< the MbsSessionId that the context was created for, with the TMGI that was allocated for it */
    std::optional<uint16_t> areaSessionPolicyId;  /**< the Area Session Policy ID that the PCF assigned, for a location dependent MBS session */
    int status = 0;                               /**< what the PCF answered, 0 for no answer or no PCF */
    std::optional<std::string> cause;             /**< the cause of the error of the PCF, when it gave one */
    bool tmgiAllocationFailed = false;            /**< the TMGI that the context needed could not be allocated */
};

/** The outcome of the modification of the context. */
struct UpdateResult {
    bool ok = false;
    bool contactPcfInd = false;       /**< the PCF has to be contacted by the MB-SMF, which the update to the MB-SMF then says */
    int status = 0;
    std::optional<std::string> cause;
};

class Context {
public:
    using CreateDone = std::function<void(const CreateResult &)>;
    using UpdateDone = std::function<void(const UpdateResult &)>;
    using DeleteDone = std::function<void(bool)>;

    explicit Context(Transport &transport) : m_transport(transport) {}
    Context(const Context &) = delete;
    Context &operator=(const Context &) = delete;

    /** The context exists at the PCF. */
    bool established() const { return !m_contextId.empty(); }

    /** The identifier of the Individual MBS Application Session Context at the PCF, empty before it is created. */
    const std::string &contextId() const { return m_contextId; }

    /** The SBA binding indication that the BSF gave with the PCF of the session, which the requests to that PCF carry.
     *  Basis: 3GPP TS 29.513 V19.7.0, clause 8.6.2.2. */
    const std::optional<std::string> &routingBinding() const { return m_routingBinding; }

    /** Where the creation, the modification or the deletion of the context waits for an answer. */
    bool busy() const { return m_phase != Phase::IDLE; }

    /** Create the context: the TMGI is allocated first where the Application Provider gave no MBS session identifier, then the BSF is asked for the PCF
     * that serves the MBS session where it is an instance of a location dependent MBS service, and the context is created at that PCF or at one that
     * the NRF is asked for.
     *
     * Basis: 3GPP TS 29.513 V19.7.0, clause 5.7.2.
     */
    void create(const CreateInput &input, CreateDone done)
    {
        m_input = input;
        m_createDone = std::move(done);
        if (m_input.mbsSessionId.empty()) {
            m_phase = Phase::TMGI;
            m_transport.tmgiAllocate();
        } else {
            askBsfOrCreate();
        }
    }

    /** The answer to tmgiAllocate(): the MbsSessionId of the TMGI as JSON text, none when the MB-SMF allocated none. */
    void tmgiAllocated(const std::optional<std::string> &mbs_session_id)
    {
        if (m_phase != Phase::TMGI) return;
        if (!mbs_session_id.has_value() || mbs_session_id->empty()) {
            CreateResult result;
            result.tmgiAllocationFailed = true;
            finishCreate(result);
            return;
        }
        m_input.mbsSessionId = *mbs_session_id;
        askBsfOrCreate();
    }

    /** The answer to bsfBinding(): the status the BSF answered with (0 for no answer) and its body. The PCF that is named serves the session; with none named,
     * or with the BSF not answering, the PCF is the one that the NRF gives. */
    void bindingAnswered(int status, const std::string &body)
    {
        if (m_phase != Phase::BSF) return;
        std::optional<std::string> pcf_id;
        if (status == 200) {
            pcf_id = pcfrules::bindingPcfId(body);
            m_routingBinding = pcfrules::routingBinding(body);
        }
        postContext(pcf_id);
    }

    /** The answer to pcfCreate(): the status of the PCF (0 for no answer), the Location header and the body. */
    void createAnswered(int status, const std::optional<std::string> &location, const std::string &body)
    {
        if (m_phase != Phase::CREATE) return;
        const pcfrules::CreateAnswer answer = pcfrules::createAnswer(status, location, body);
        CreateResult result;
        result.ok = answer.ok;
        result.status = answer.status;
        result.cause = answer.cause;
        result.mbsSessionId = m_input.mbsSessionId;
        result.areaSessionPolicyId = answer.areaSessionPolicyId;
        if (answer.ok) m_contextId = answer.contextId;
        /* A PCF that assigns no Area Session Policy ID for a location dependent MBS session leaves the MB-SMF to use its own Area Session ID in its place.
           Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.3. */
        finishCreate(result);
    }

    /** Modify the context with the MBS Service Information (as JSON text) of the update of the MBS session.
     *
     * Basis: 3GPP TS 29.513 V19.7.0, clause 5.7.3.2.
     */
    void update(const std::string &mbs_serv_info, UpdateDone done)
    {
        m_updateDone = std::move(done);
        if (!established()) {
            finishUpdate(UpdateResult());
            return;
        }
        m_phase = Phase::PATCH;
        m_transport.pcfPatch(m_contextId, pcfrules::appSessionPatch(mbs_serv_info));
    }

    /** The answer to pcfPatch(): the status of the PCF (0 for no answer) and its body. */
    void patchAnswered(int status, const std::string &body)
    {
        if (m_phase != Phase::PATCH) return;
        const pcfrules::PatchAnswer answer = pcfrules::patchAnswer(status, body);
        UpdateResult result;
        result.ok = answer.ok;
        result.contactPcfInd = answer.contactPcfInd;
        result.status = answer.status;
        result.cause = answer.cause;
        finishUpdate(result);
    }

    /** Delete the context at the PCF that holds it, as the MBS session is deleted; @p done is told whether the PCF removed it (a session whose context was
     * never created has nothing to delete).
     *
     * Basis: 3GPP TS 23.247 V19.3.0, clause 7.1.1.5.
     */
    void release(DeleteDone done)
    {
        m_deleteDone = std::move(done);
        if (!established()) {
            finishDelete(true);
            return;
        }
        m_phase = Phase::DELETE;
        m_transport.pcfDelete(m_contextId);
    }

    /** The answer to pcfDelete(): the status of the PCF, 0 for no answer. A context that is no longer there (404) is as good as deleted. */
    void deleteAnswered(int status)
    {
        if (m_phase != Phase::DELETE) return;
        const bool gone = (status == 204 || status == 404);
        if (gone) m_contextId.clear();
        finishDelete(gone);
    }

private:
    enum class Phase { IDLE, TMGI, BSF, CREATE, PATCH, DELETE };

    void askBsfOrCreate()
    {
        /* The BSF is asked only for an MBS session of a location dependent MBS service (the sessions of one service are to be served by the same PCF),
           and it has an identifier to be asked for. */
        if (m_input.locationDependent && m_input.lookupBinding && !m_input.mbsSessionId.empty()) {
            m_phase = Phase::BSF;
            m_transport.bsfBinding(m_input.mbsSessionId);
        } else {
            postContext(std::nullopt);
        }
    }

    void postContext(const std::optional<std::string> &pcf_id)
    {
        m_phase = Phase::CREATE;
        m_transport.pcfCreate(pcf_id, pcfrules::appSessionContext(m_input.mbsSessionId, m_input.mbsServInfo, m_input.dnn, m_input.snssai,
                                                                  m_input.locationDependent));
    }

    void finishCreate(const CreateResult &result)
    {
        m_phase = Phase::IDLE;
        CreateDone done(std::move(m_createDone));
        m_createDone = nullptr;
        if (done) done(result);
    }

    void finishUpdate(const UpdateResult &result)
    {
        m_phase = Phase::IDLE;
        UpdateDone done(std::move(m_updateDone));
        m_updateDone = nullptr;
        if (done) done(result);
    }

    void finishDelete(bool deleted)
    {
        m_phase = Phase::IDLE;
        DeleteDone done(std::move(m_deleteDone));
        m_deleteDone = nullptr;
        if (done) done(deleted);
    }

    Transport &m_transport;
    Phase m_phase = Phase::IDLE;
    CreateInput m_input;
    std::string m_contextId;
    std::optional<std::string> m_routingBinding;
    CreateDone m_createDone;
    UpdateDone m_updateDone;
    DeleteDone m_deleteDone;
};

} // namespace pcfflow

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBS_F_PCF_FLOW_HH_ */
