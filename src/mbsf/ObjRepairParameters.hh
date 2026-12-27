#ifndef _MBSF_OBJ_REPAIR_PARAMETERS_HH_
#define _MBSF_OBJ_REPAIR_PARAMETERS_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: MBS Obj Repair Parameters class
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


#include "openapi/model/BackOffParameters.h"
#include "openapi/model/ObjectRepairParameters.h"
#include "common.hh"

#include "ObjectRepairLocator.hh"

MBSF_NAMESPACE_START

namespace objectrepair {

/** The Object Repair Parameters object of the repair during the session, as the specification has it.
 *
 * At least one of the parameters of backOffParameters has to be present when it is, so it is left out when the operator gave none.
 *
 * Basis: 3GPP TS 26.517 V19.3.0, clause 5.2.8.
 */
inline std::shared_ptr<reftools::mbsf::ObjectRepairParameters> model(const InSession &in_session)
{
    std::shared_ptr<reftools::mbsf::ObjectRepairParameters> object_repair_parameters(new reftools::mbsf::ObjectRepairParameters());
    object_repair_parameters->setObjectRepairBaseLocator(in_session.repairBaseLocator);
    object_repair_parameters->setObjectDistributionBaseLocator(in_session.distributionBaseLocator);
    object_repair_parameters->setRepairLimitPercentage(in_session.settings.repairLimitPercentage);
    if (in_session.settings.offsetTime || in_session.settings.randomTimePeriod) {
        std::shared_ptr<reftools::mbsf::BackOffParameters> back_off_params(new reftools::mbsf::BackOffParameters());
        back_off_params->setOffsetTime(in_session.settings.offsetTime);
        back_off_params->setRandomTimePeriod(in_session.settings.randomTimePeriod);
        object_repair_parameters->setBackOffParameters(back_off_params);
    }
    return object_repair_parameters;
}

} // namespace objectrepair

class ObjRepairParameters {
public:

    ObjRepairParameters(fiveg_mag_reftools::CJson &json, bool as_request);
    ObjRepairParameters(const std::shared_ptr<reftools::mbsf::ObjectRepairParameters> &object_repair_parameters);
    ObjRepairParameters(const std::optional<std::string > &object_distribution_base_locator, const std::optional<std::string > &object_repair_base_locator);
    ObjRepairParameters(const objectrepair::InSession &in_session);
    ObjRepairParameters(const std::string &user_data_ing_session_id, const std::string &distribution_session_info_key, const std::optional<std::string > &object_distribution_base_locator = std::nullopt, const std::string &mbstf_distribution_session_id = std::string());
    ObjRepairParameters() = delete;
    ObjRepairParameters(ObjRepairParameters &&other) = delete;
    ObjRepairParameters(const ObjRepairParameters &other) = delete;
    ObjRepairParameters &operator=(ObjRepairParameters &&other) = delete;
    ObjRepairParameters &operator=(const ObjRepairParameters &other) = delete;

    virtual ~ObjRepairParameters();

    fiveg_mag_reftools::CJson json(bool as_request) const;

    const std::shared_ptr<reftools::mbsf::ObjectRepairParameters> &objectRepairParameters() const {return m_objectRepairParameters;};
    const std::optional<std::string > &objectDistributionBaseLocator() const {return m_objectRepairParameters->getObjectDistributionBaseLocator();};
    const std::optional<std::string > &objectRepairBaseLocator() const {return m_objectRepairParameters->getObjectRepairBaseLocator();};

private:

    std::shared_ptr<reftools::mbsf::ObjectRepairParameters> m_objectRepairParameters;
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_OBJ_REPAIR_PARAMETERS_HH_ */
