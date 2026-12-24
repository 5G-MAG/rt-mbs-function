# License: 5G-MAG Public License (v1.0)
# Author(s): David Waring <david.waring@bbc.co.uk>
# Copyright: (C) 2025 British Broadcasting Corporation
#
# Licensed under the License terms and conditions for use, reproduction, and
# distribution of 5G-MAG software (the “License”).  You may not use this file
# except in compliance with the License.  You may obtain a copy of the License
# at https://www.5g-mag.com/reference-tools.  Unless required by applicable
# law or agreed to in writing, software distributed under the License is
# distributed on an “AS IS” BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
# KIND, either express or implied.
#
# See the License for the specific language governing permissions and
# limitations under the License.

libuuid_dep=dependency('uuid', required:true)

#test_object_store_exe = executable('test_ObjectStore', 'test_ObjectStore.cc', test_source_object_store, install:false, include_directories:[libmbsf_libinc, libinc])
#test('test_object_store', test_object_store_exe, verbose: true, timeout: 600, protocol: 'exitcode')

#test_http_server = executable('test_http_server', 'test_http_server.cc', dependencies : [libhttpxpp_dep], install:false)
#test('test_http_server', test_http_server, verbose: true, timeout: 600, protocol: 'exitcode')

# MBSMFMBSSession::setTmgi() AF-supplied-TMGI passthrough, see the test's own file comment.
test_mbsmf_tmgi_exe = executable('test_mbsmf_tmgi', 'test_mbsmf_tmgi.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_mbsmf_tmgi', test_mbsmf_tmgi_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# MultipartMime's own body assembly (RFC 2045/2387/2557 boundary, ordering, filename/Content-
# Location escaping), see the test's own file comment.
test_multipart_mime_exe = executable('test_multipart_mime', 'test_multipart_mime.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_multipart_mime', test_multipart_mime_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# ServiceArea::fromServiceArea() and MBSMFMBSSession::getReducedServiceArea(), the direction that
# reads an MBS Service Area back out of the mb-smf-service-consumer types, see the test's own
# file comment.
test_service_area_from_exe = executable('test_service_area_from', 'test_service_area_from.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_service_area_from', test_service_area_from_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# UserServiceAnnBundle::sdpBandwidthBitRate(), the transport-overhead adjustment the SDP bandwidth
# line needs, see the test's own file comment.
test_sdp_bandwidth_exe = executable('test_sdp_bandwidth', 'test_sdp_bandwidth.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_sdp_bandwidth', test_sdp_bandwidth_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# NfServer::acceptsMediaType(), the Accept header matching behind the 406 answer, see the test's own
# file comment.
test_accepts_media_type_exe = executable('test_accepts_media_type', 'test_accepts_media_type.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_accepts_media_type', test_accepts_media_type_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# UserService::route(), the path decision made before any method branch runs, see the test's own
# file comment.
test_user_service_route_exe = executable('test_user_service_route', 'test_user_service_route.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_user_service_route', test_user_service_route_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# servTypeViolations(), which attributes and which identifier type each MBS service type permits,
# see the test's own file comment.
test_serv_type_attribute_rules_exe = executable('test_serv_type_attribute_rules', 'test_serv_type_attribute_rules.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_serv_type_attribute_rules', test_serv_type_attribute_rules_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# UserServiceAnnBundle::announcedAttributes(), which session description attributes each
# distribution method announces, see the test's own file comment.
test_sdp_announced_attributes_exe = executable('test_sdp_announced_attributes', 'test_sdp_announced_attributes.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_sdp_announced_attributes', test_sdp_announced_attributes_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# evaluatePreconditions(), If-Match and If-None-Match handling, see the test's own file comment.
test_conditional_request_exe = executable('test_conditional_request', 'test_conditional_request.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_conditional_request', test_conditional_request_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBS5 User Service Description retrieval handler: allowed methods, the query-parameter rule and
# the Cache-Control value, see the test's own file comment.
test_user_service_discovery_handler_exe = executable('test_user_service_discovery_handler', 'test_user_service_discovery_handler.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_user_service_discovery_handler', test_user_service_discovery_handler_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# timerDurationMs(), the duration the active periods timer is started with, see the test's own file comment.
test_timer_duration_exe = executable('test_timer_duration', 'test_timer_duration.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_timer_duration', test_timer_duration_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The media type of a User Service Descriptions document, see the test's own file comment.
test_service_announcement_media_types_exe = executable('test_service_announcement_media_types', 'test_service_announcement_media_types.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_service_announcement_media_types', test_service_announcement_media_types_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The GeographicArea model, an anyOf of seven shapes, see the test's own file comment.
test_geographic_area_exe = executable('test_geographic_area', 'test_geographic_area.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_geographic_area', test_geographic_area_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MultiplexMembers, which keeps who shares one MB-SMF MBS Session, see the test's own file comment.
test_multiplex_members_exe = executable('test_multiplex_members', 'test_multiplex_members.cc',
    include_directories : [libmbsf_libinc, libinc],
    install : false)
test('test_multiplex_members', test_multiplex_members_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# RefCountedSet, which holds the MBS Session Identifiers in use, see the test's own file comment.
test_ref_counted_set_exe = executable('test_ref_counted_set', 'test_ref_counted_set.cc',
    include_directories : [libmbsf_libinc, libinc],
    install : false)
test('test_ref_counted_set', test_ref_counted_set_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# multiplex_signature(), what the members of a multiplex are compared on, see the test's own file comment.
test_multiplex_signature_exe = executable('test_multiplex_signature', 'test_multiplex_signature.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_multiplex_signature', test_multiplex_signature_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# AvailabilityInfo: the target service areas of the announcement (TS 26.517 V19.2.0 tables 5.2.9-1 and 5.2.9-1a), see the test's own file comment.
test_availability_info_exe = executable('test_availability_info', 'test_availability_info.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_availability_info', test_availability_info_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# serverident::productIdentifier() and headerValue(), the Server response header of the co-located MBS AF, see the test's own
# file comment.
test_server_identification_exe = executable('test_server_identification', 'test_server_identification.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_server_identification', test_server_identification_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# AnnouncementBundleRequestHandler::bundleSessionId(), which URL the bundle handler answers itself, see the test's own file comment.
test_announcement_bundle_request_handler_exe = executable('test_announcement_bundle_request_handler', 'test_announcement_bundle_request_handler.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_announcement_bundle_request_handler', test_announcement_bundle_request_handler_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# bundleurl::mbs1UrlFromObjectLocator() and the object locator, the two URLs of an announcement bundle, see the test's own file comment.
test_announcement_bundle_url_exe = executable('test_announcement_bundle_url', 'test_announcement_bundle_url.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_announcement_bundle_url', test_announcement_bundle_url_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# Which announcement modes need the bundle written, and which services are for the application provider only, see the test's own file comment.
test_announcement_modes_exe = executable('test_announcement_modes', 'test_announcement_modes.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_announcement_modes', test_announcement_modes_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# announcedRepairBaseLocator(), the repair base locator announced for a Distribution Session, see the test's own file comment.
test_object_repair_locator_exe = executable('test_object_repair_locator', 'test_object_repair_locator.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_object_repair_locator', test_object_repair_locator_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')
# tmgi_announcement_value()'s encoding of the mbs-servicetype attribute's tmgi field, checked
# against the worked example TS 26.517 clause 6.2.2.2 states. See the test's own file comment.
test_announcement_tmgi_exe = executable('test_announcement_tmgi', 'test_announcement_tmgi.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_announcement_tmgi', test_announcement_tmgi_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# Which announcement attributes the response to a create and to an update of an Ingest Session carries, see the test's own file comment.
test_d67320ef7b62_21dc478b2e33_anmt_in_update_response_exe = executable('test_d67320ef7b62_21dc478b2e33_anmt_in_update_response',
    'test_d67320ef7b62_21dc478b2e33_anmt_in_update_response.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d67320ef7b62_21dc478b2e33_anmt_in_update_response', test_d67320ef7b62_21dc478b2e33_anmt_in_update_response_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# mbsmfactivity::activityStatus(), the activity status reported to the MB-SMF for a Distribution Session, see the test's own file comment.
test_82f25ab88c57_multicast_activation_time_exe = executable('test_82f25ab88c57_multicast_activation_time',
    'test_82f25ab88c57_multicast_activation_time.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_82f25ab88c57_multicast_activation_time', test_82f25ab88c57_multicast_activation_time_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# extservarea::invalidParams(), extTgtServAreas is not accepted at Nmb10/Nmb5, see the test's own file comment.
test_dd54e8c68c4d_ext_tgt_serv_areas_at_nmb10_exe = executable('test_dd54e8c68c4d_ext_tgt_serv_areas_at_nmb10',
    'test_dd54e8c68c4d_ext_tgt_serv_areas_at_nmb10.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dd54e8c68c4d_ext_tgt_serv_areas_at_nmb10', test_dd54e8c68c4d_ext_tgt_serv_areas_at_nmb10_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# severeerror, the decisions taken when the MBSTF reports an error for an ACTIVE Distribution Session, see the test's own file comment.
test_fcb1b76192ac_83c39c5dd2fe_ea9d58513119_deactivating_on_severe_error_exe = executable('test_fcb1b76192ac_83c39c5dd2fe_ea9d58513119_deactivating_on_severe_error',
    'test_fcb1b76192ac_83c39c5dd2fe_ea9d58513119_deactivating_on_severe_error.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_fcb1b76192ac_83c39c5dd2fe_ea9d58513119_deactivating_on_severe_error', test_fcb1b76192ac_83c39c5dd2fe_ea9d58513119_deactivating_on_severe_error_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# ingbody::invalidParams(), the rules on the body of an MBS User Data Ingest Session that the create, PUT and PATCH apply alike, see the test's own file comment.
test_0d52ac98a8c2_ing_session_rules_on_update_exe = executable('test_0d52ac98a8c2_ing_session_rules_on_update',
    'test_0d52ac98a8c2_ing_session_rules_on_update.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_0d52ac98a8c2_ing_session_rules_on_update', test_0d52ac98a8c2_ing_session_rules_on_update_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# bundleresponse::make() and addCacheControlIfMissing(), the validators, the lifetime and the conditional requests of the announcement bundle at
# MBS-1 and MBS-11, see the test's own file comment.
test_188ae59142c0_announcement_bundle_http_caching_exe = executable('test_188ae59142c0_announcement_bundle_http_caching',
    'test_188ae59142c0_announcement_bundle_http_caching.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_188ae59142c0_announcement_bundle_http_caching', test_188ae59142c0_announcement_bundle_http_caching_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# to_time_point_iso8601(), reading a DateTime whose time zone is Z or an offset, see the test's own file comment.
test_date_time_offsets_exe = executable('test_date_time_offsets', 'test_date_time_offsets.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_date_time_offsets', test_date_time_offsets_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# statusnotify::read(), what the MBSF answers to a StatusNotify request from the MBSTF that the model refuses, see the test's own file comment.
test_eb3e968be652_status_notify_malformed_exe = executable('test_eb3e968be652_status_notify_malformed',
    'test_eb3e968be652_status_notify_malformed.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_eb3e968be652_status_notify_malformed', test_eb3e968be652_status_notify_malformed_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# ingestaddr::forRequest(), afSsm is sent to the MBSTF in the Create request and not in a whole-document update, see the test's own file comment.
test_1207c35df965_af_ssm_only_in_create_exe = executable('test_1207c35df965_af_ssm_only_in_create',
    'test_1207c35df965_af_ssm_only_in_create.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_1207c35df965_af_ssm_only_in_create', test_1207c35df965_af_ssm_only_in_create_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSMFMBSSession::setActiveTimeRange(), the MBS activation time and termination time of an MBS Session given to the MB-SMF, see the test's own file comment.
test_activation_termination_time_to_mbsmf_exe = executable('test_b3c22b396f3d_activation_termination_time_to_mbsmf',
    'test_b3c22b396f3d_activation_termination_time_to_mbsmf.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_b3c22b396f3d_activation_termination_time_to_mbsmf', test_activation_termination_time_to_mbsmf_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# ingestaddr::restoreRequestMembers() and ingestaddr::keepMbStfAddresses(), an update of an Ingest Session that leaves an ACTIVE Distribution Session as it is, see the test's own file comment.
test_dist_session_update_unchanged_when_active_exe = executable('test_dist_session_update_unchanged_when_active',
    'test_dist_session_update_unchanged_when_active.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dist_session_update_unchanged_when_active', test_dist_session_update_unchanged_when_active_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# anyueind::give(), the indication that any UE may join given to the MB-SMF for a Multicast MBS Session, see the test's own file comment.
t_8fd4be68efe1_any_ue_ind_exe = executable('test_8fd4be68efe1_any_ue_ind_of_multicast_session',
    'test_8fd4be68efe1_any_ue_ind_of_multicast_session.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_8fd4be68efe1_any_ue_ind_of_multicast_session', t_8fd4be68efe1_any_ue_ind_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')
