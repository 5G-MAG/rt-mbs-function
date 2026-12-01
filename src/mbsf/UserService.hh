#ifndef _MBSF_USER_SERVICE_HH_
#define _MBSF_USER_SERVICE_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: MBS USER SERVICE class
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

#include "ogs-app.h"
#include "ogs-proto.h"
#include "ogs-sbi.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "openapi/model/MBSUserService.h"
#include "common.hh"
#include "UserServiceDesc.hh"

namespace fiveg_mag_reftools {
    class CJson;
}

MBSF_NAMESPACE_START

class DistributionSessionDesc;
class Open5GSEvent;
class UserServiceDesc;
class UserDataIngSession;

class UserService {
public:
    using SysTimeMS = std::chrono::system_clock::time_point;

    enum {
        LOCAL_REMOVE_EVENT = OGS_MAX_NUM_OF_PROTO_EVENT + 1700
    };

    /** Which MBS User Services resource a request path names.
     *
     * TS 29.580 defines two: the collection and an individual MBS User Service. A path with a
     * component after the identifier names neither.
     */
    enum class Route {
        Collection,   //!< /mbs-user-services
        Individual,   //!< /mbs-user-services/{mbsUserServId}
        NoSuchResource //!< a component after the identifier, which no resource of this API defines
    };

    /** Decide the resource from the path components after the service and version.
     *
     * A named rule, taking the components rather than a message, so the decision can be tested
     * without a live SBI stream: the dispatcher that uses it needs one and the tests do not.
     *
     * \param resource1 the component after "mbs-user-services", or nullptr when absent.
     * \param resource2 the component after that, or nullptr when absent.
     */
    static Route route(const char *resource1, const char *resource2) {
        if (resource2) return Route::NoSuchResource;
        return resource1 ? Route::Individual : Route::Collection;
    };

    UserService(fiveg_mag_reftools::CJson &json, bool as_request);
    UserService(const std::shared_ptr<reftools::mbsf::MBSUserService> &mbs_user_service);
    UserService() = delete;
    UserService(UserService &&other) = delete;
    UserService(const UserService &other) = delete;
    UserService &operator=(UserService &&other) = delete;
    UserService &operator=(const UserService &other) = delete;

    virtual ~UserService();

    fiveg_mag_reftools::CJson json(bool as_request) const;

    static const std::shared_ptr<UserService> &find(const std::string &id); // throws std::out_of_range if id does not exist
    void update(fiveg_mag_reftools::CJson &json, bool as_request);

    /** Apply a merge patch to this MBS User Service.
     *
     * TS 29.580 V18.8.0 table 6.1.3.3.3.3-2 gives the PATCH request body as MBSUserServicePatch,
     * and clause 6.1.2.2 requires it to be a JSON Merge Patch. Only the attributes that type
     * defines can be modified; servType is not among them, and is not settable here for the same
     * reason it cannot change on a PUT.
     */
    void modify(fiveg_mag_reftools::CJson &json, bool as_request);
    const std::string &userServiceId() const { return m_UserServiceId; };
    const std::shared_ptr<reftools::mbsf::MBSUserService> &getMBSUserService() const {return m_MBSUserService;};
    const reftools::mbsf::MBSUserService::ExtServiceIdsType &serviceIds() const {return m_MBSUserService->getExtServiceIds();};
    const std::string &serviceClass() const {return m_MBSUserService->getServClass();};
    const reftools::mbsf::MBSUserService::ServAnnModesType &serviceAnnModes() const {return m_MBSUserService->getServAnnModes();};
    const std::optional<std::string> &mainServiceLanguage() const { return m_MBSUserService->getMainServLang(); };
    const std::string &getMBSUserServiceType() const;
    const SysTimeMS &generated() const {return m_generated;};
    const std::string &hash() const {return m_hash;};

    bool isServiceAnnModePassedBack();
    // True when VIA_MBS_5 is among the Service announcement modes: the announcement is advertised at
    // MBS-5, so the User Service Description retrieval API may return this service. Safe to call from
    // any thread: it reads the snapshot described at m_viaMbs5.
    bool isServiceAnnModeViaMbs5() const { return m_viaMbs5; }


    static bool processEvent(Open5GSEvent &event);

    void remove(const std::shared_ptr<Open5GSEvent> &post_remove_event);

    void addUserDataIngSession(const std::shared_ptr<UserDataIngSession> &userIngSession);
    void deleteUserDataIngSession(const std::string &userIngSessionId);
    const std::shared_ptr<UserDataIngSession> &findUserDataIngSession(const std::string &id) const;
    // MBS-5 (TS 26.517 cl.9.2) needs to enumerate every active Ingest Session of a matching
    // UserService to assemble a complete User Service Descriptions Bundle -- m_userDataIngSessions
    // itself stays private (callers must not mutate the map directly), this is a read-only
    // snapshot of its values.
    std::vector<std::shared_ptr<UserDataIngSession>> userDataIngSessions() const;
    void removeUserDataIngSession(const std::string &userIngSessionId);
    void removeAllUserDataIngSessions();
    std::list<std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription>> UserServiceDescriptionDescs();
    std::list<std::shared_ptr<UserServiceDesc::serviceNameLanguageDescription>> UserServiceDescriptionNames();

    // True when VIA_MBS_DISTRIBUTION_SESSION is among the Service announcement modes. Safe to call from
    // any thread: it reads the snapshot described at m_viaMbs5.
    bool requiresUserServiceAnnouncement() const { return m_viaDistributionSession; }
    // Broader than requiresUserServiceAnnouncement() above (which checks VIA_MBS_DISTRIBUTION_SESSION
    // only -- correctly, for its own callers, which gate the MBS-4-MC carousel channel specifically).
    // This checks whether an on-disk UserServiceAnnBundle needs to exist for VIA_MBS_5 (this MBSF's
    // own co-located MBS AF, UserServiceDiscoveryHandler) or VIA_MBS_DISTRIBUTION_SESSION (MBS-4-MC
    // carousel). PASSED_BACK is deliberately excluded here -- see the .cc file's own comment at this
    // function's PASSED_BACK case for why.
    bool requiresUserServiceAnnouncementBundle();
    static bool canMbsfHandleServiceAnnouncementModes(const fiveg_mag_reftools::CJson &json, bool as_request);
    static bool checkAndSetUserServiceAnnouncementChannel(const fiveg_mag_reftools::CJson &json, bool as_request);

private:
    // Publish the paths the Service announcement modes select, and tell each Ingest Session whether it is
    // on the Announcement Channel. Called wherever m_MBSUserService changes, on the Open5GS event thread.
    void refreshServAnnPaths();

    std::shared_ptr<reftools::mbsf::MBSUserService> m_MBSUserService;
    // A snapshot of servAnnPaths(m_MBSUserService->getServAnnModes()), kept in step with it by
    // refreshServAnnPaths(). m_MBSUserService is replaced by a PUT and edited in place by a PATCH on the
    // event thread, while the MBS-5 handler runs on the HTTP server's own thread, so a reader on another
    // thread must not walk its list of modes; it reads these instead.
    std::atomic_bool m_viaMbs5{false};
    std::atomic_bool m_viaDistributionSession{false};
    SysTimeMS m_generated;
    SysTimeMS m_lastUsed;
    std::string m_hash;
    std::string m_UserServiceId;

    std::shared_ptr<std::recursive_mutex> m_userDataIngSessMutex;
    std::map<std::string, std::shared_ptr<UserDataIngSession> > m_userDataIngSessions;

    std::shared_ptr<Open5GSEvent> m_postDeleteEvent;
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_USER_SERVICE_HH_ */
