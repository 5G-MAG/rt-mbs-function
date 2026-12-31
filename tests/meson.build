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

# sdpconnection::place(), the connection data ("c=") of the Session Description of a Packet Distribution Session is at session level (defect D8 of the
# multi-repository conformance tests), see the test's own file comment.
test_d8_sdp_connection_data_at_session_level_exe = executable('test_d8_sdp_connection_data_at_session_level', 'test_d8_sdp_connection_data_at_session_level.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d8_sdp_connection_data_at_session_level', test_d8_sdp_connection_data_at_session_level_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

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

# The User Service Descriptions document that is the root part of the bundles of the MBSF (announcement.json, MBS-5), see the test's own file comment.
test_user_service_descriptions_document_exe = executable('test_user_service_descriptions_document', 'test_user_service_descriptions_document.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_user_service_descriptions_document', test_user_service_descriptions_document_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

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

# startUserServAnnServer(): the server of the co-located MBS AF is HTTPS when given a certificate and is not started, not even as cleartext,
# when the certificate cannot be used, see the test's own file comment.
test_user_serv_ann_server_exe = executable('test_user_serv_ann_server', 'test_user_serv_ann_server.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_user_serv_ann_server', test_user_serv_ann_server_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# Context::userServAnnObjectLocatorForRemote(): the MBS-11 object locator names one server of the co-located MBS AF, with the scheme that this server
# serves, when the servers of mbsf.mbsaf.server differ in scheme, see the test's own file comment. Exit code 77 (skipped) without IPv6 on the loopback.
test_user_serv_ann_locator_exe = executable('test_user_serv_ann_locator', 'test_user_serv_ann_locator.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_user_serv_ann_locator', test_user_serv_ann_locator_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# Case 5a0f6bf2249a: Context::nrFrequenciesFor(), the radio frequencies that the mbsFSAId of a session picks, see the test's own file comment.
test_5a0f6bf2249a_nr_frequencies_exe = executable('test_5a0f6bf2249a_nr_frequencies_by_the_fsa_id', 'test_5a0f6bf2249a_nr_frequencies_by_the_fsa_id.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_5a0f6bf2249a_nr_frequencies_by_the_fsa_id', test_5a0f6bf2249a_nr_frequencies_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# checkTlsFiles() and caFileProblem(): whether the TLS settings of a server, and the CA file, can be used, see the test's own file comment.
test_tls_check_exe = executable('test_tls_check', 'test_tls_check.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_tls_check', test_tls_check_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# open5gs-mbsfd started with TLS settings that cannot be used: it stops at start, see the test's own file comment.
test_tls_startup_exe = executable('test_tls_startup', 'test_tls_startup.cc', install : false)
test('test_tls_startup', test_tls_startup_exe, args : [mbsfd_exe], suite: 'unit', timeout: 600, protocol: 'exitcode')

# Curl::setCaFile(): the certificates that the MBSF verifies the HTTPS servers it calls against, see the test's own file comment.
test_curl_tls_exe = executable('test_curl_tls', 'test_curl_tls.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_curl_tls', test_curl_tls_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# Which announcement modes need the bundle written, and which services are for the application provider only, see the test's own file comment.
test_announcement_modes_exe = executable('test_announcement_modes', 'test_announcement_modes.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_announcement_modes', test_announcement_modes_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# announcementmodes::onAnnouncementChannel(), only a service that selected VIA_MBS_DISTRIBUTION_SESSION is on the MBS-4-MC announcement channel (defect D7 of
# the multi-repository conformance tests), see the test's own file comment.
test_d7_announcement_channel_by_mode_exe = executable('test_d7_announcement_channel_by_mode', 'test_d7_announcement_channel_by_mode.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d7_announcement_channel_by_mode', test_d7_announcement_channel_by_mode_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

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

# uptrafficflowinfo::apply(), the Create request to the MBSTF has no upTrafficFlowInfo (not null) for a session that has none (defect D9 of the multi-repository
# conformance tests), see the test's own file comment.
test_d9_up_traffic_flow_info_absent_exe = executable('test_d9_up_traffic_flow_info_absent',
    'test_d9_up_traffic_flow_info_absent.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d9_up_traffic_flow_info_absent', test_d9_up_traffic_flow_info_absent_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The suppFeat of an MBS User Service: the Nmbsf_MBSUserService API defines no optional feature, see the test's own file comment.
test_78e0c449dadb_user_service_supp_feat_exe = executable('test_78e0c449dadb_user_service_supp_feat',
    'test_78e0c449dadb_user_service_supp_feat.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_78e0c449dadb_user_service_supp_feat', test_78e0c449dadb_user_service_supp_feat_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# sessionrelease::ReleaseCycle, the release of a Distribution Session after a severe error and its establishment at the next active period, with a fake MBSTF
# and a fake MB-SMF, see the test's own file comment.
test_80dfb60d20ab_09081d7e0aed_release_and_reestablish_exe = executable('test_80dfb60d20ab_09081d7e0aed_release_and_reestablish',
    'test_80dfb60d20ab_09081d7e0aed_release_and_reestablish.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_80dfb60d20ab_09081d7e0aed_release_and_reestablish', test_80dfb60d20ab_09081d7e0aed_release_and_reestablish_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# userservicepatch::removals() and remove(), the PATCH of an MBS User Service is a JSON Merge Patch in which null removes an attribute, see the test's own file comment.
test_5adf6f1194ab_user_service_patch_removals_exe = executable('test_5adf6f1194ab_user_service_patch_removals',
    'test_5adf6f1194ab_user_service_patch_removals.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_5adf6f1194ab_user_service_patch_removals', test_5adf6f1194ab_user_service_patch_removals_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# notifyoutcome::classify(), what the answer of a notification receiver means for the status subscription, see the test's own file comment.
test_90305113d728_notify_subscription_gone_exe = executable('test_90305113d728_notify_subscription_gone',
    'test_90305113d728_notify_subscription_gone.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_90305113d728_notify_subscription_gone', test_90305113d728_notify_subscription_gone_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# servicelang::announced(), the main service language that the announcement carries as serviceLanguage, see the test's own file comment.
test_757bc680a51d_3998dd7a7878_service_language_exe = executable('test_757bc680a51d_3998dd7a7878_service_language',
    'test_757bc680a51d_3998dd7a7878_service_language.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_757bc680a51d_3998dd7a7878_service_language', test_757bc680a51d_3998dd7a7878_service_language_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# open5gs-mbsfd with the oauth2 section: the Nmbsf APIs accept a request without an access token unless told to require one, then check the token
# (signature, issuer, expiry, audience, the scope of the API) and answer 401 or 403 as TS 29.500 clause 6.7.3 says, see the test's own file comment.
test_oauth2_token_exe = executable('test_a6c4d78c06b3_ef838733cd77_cf6ff5c9adfb_25cadd2178e3_access_token_at_nmbsf',
    'test_a6c4d78c06b3_ef838733cd77_cf6ff5c9adfb_25cadd2178e3_access_token_at_nmbsf.cc',
    dependencies : [dependency('openssl'), dependency('libcurl')],
    install : false)
test('test_a6c4d78c06b3_ef838733cd77_cf6ff5c9adfb_25cadd2178e3_access_token_at_nmbsf', test_oauth2_token_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# tmgirelease::deallocateAtDeletion() and MBSMFMBSSession::armTmgiDeallocation(), whether the MBSF has the TMGI of a deleted MBS Session de-allocated at the
# MB-SMF, see the test's own file comment.
test_tmgi_deallocation_exe = executable('test_ca479c49e90c_4baa58b7fa24_tmgi_deallocation',
    'test_ca479c49e90c_4baa58b7fa24_tmgi_deallocation.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_ca479c49e90c_4baa58b7fa24_tmgi_deallocation', test_tmgi_deallocation_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# MBSMFMBSSession::setNrRedCapUeInfo(), the NR RedCap UE information of a Distribution Session given to the MB-SMF, see the test's own file comment.
test_nr_redcap_ue_info_to_mbsmf_exe = executable('test_fbeff621123b_f2dcfda99bf8_nr_redcap_ue_info_to_mbsmf',
    'test_fbeff621123b_f2dcfda99bf8_nr_redcap_ue_info_to_mbsmf.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_fbeff621123b_f2dcfda99bf8_nr_redcap_ue_info_to_mbsmf', test_nr_redcap_ue_info_to_mbsmf_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# AvailabilityInfo::setNrRedCapUeInfo(), the Target UE classes of an announced broadcast Distribution Session, see the test's own file comment.
test_availability_nr_redcap_ue_info_exe = executable('test_66c7d69c4d94_availability_nr_redcap_ue_info',
    'test_66c7d69c4d94_availability_nr_redcap_ue_info.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_66c7d69c4d94_availability_nr_redcap_ue_info', test_availability_nr_redcap_ue_info_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# userdataingfeat::negotiate(), the features of the Nmbsf_MBSUserDataIngestSession API that the MBSF supports, see the test's own file comment.
test_user_data_ing_supp_feat_exe = executable('test_640952c0bc4b_15ebac29f9da_user_data_ing_supp_feat',
    'test_640952c0bc4b_15ebac29f9da_user_data_ing_supp_feat.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_640952c0bc4b_15ebac29f9da_user_data_ing_supp_feat', test_user_data_ing_supp_feat_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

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

# timesync::violation() and timesync::model(), the Time Synchronization Parameters of an announced Distribution Session, see the test's own file comment.
test_time_synchronization_parameters_exe = executable('test_85f9c0e1ce31_2197d748783c_time_synchronization_parameters',
    'test_85f9c0e1ce31_2197d748783c_time_synchronization_parameters.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_85f9c0e1ce31_2197d748783c_time_synchronization_parameters', test_time_synchronization_parameters_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# expiry::due() and expiry::canBeReleased(), the release of an Ingest Session at the end of its last active period, see the test's own file comment.
test_expiry_of_ingest_session_exe = executable('test_2b5559a1375d_e9c637c989dd_f7ea1a9aedf6_expiry_of_ingest_session',
    'test_2b5559a1375d_e9c637c989dd_f7ea1a9aedf6_expiry_of_ingest_session.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_2b5559a1375d_e9c637c989dd_f7ea1a9aedf6_expiry_of_ingest_session', test_expiry_of_ingest_session_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# eventnotification::make(), the MBS Session Identifier that an EventNotification carries beside the Distribution Session it names, see the test's own file comment.
test_event_notification_mbs_session_id_exe = executable('test_14c5e7a794a0_event_notification_mbs_session_id',
    'test_14c5e7a794a0_event_notification_mbs_session_id.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_14c5e7a794a0_event_notification_mbs_session_id', test_event_notification_mbs_session_id_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# timesync::mbsAsTimeService() and timesync::announced(), the time service endpoint of the MBS AS that an announcement carries by default, see the test's own file comment.
test_mbs_as_time_service_endpoint_exe = executable('test_85f9c0e1ce31_2197d748783c_mbs_as_time_service_endpoint',
    'test_85f9c0e1ce31_2197d748783c_mbs_as_time_service_endpoint.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_85f9c0e1ce31_2197d748783c_mbs_as_time_service_endpoint', test_mbs_as_time_service_endpoint_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# distsessionsubscription::make(), the status subscription that the MBSF makes at the MBSTF with a Distribution Session, see the test's own file comment.
test_dist_session_subscription_nfc_instance_id_exe = executable('test_1290d368927a_dist_session_subscription_nfc_instance_id',
    'test_1290d368927a_dist_session_subscription_nfc_instance_id.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_1290d368927a_dist_session_subscription_nfc_instance_id', test_dist_session_subscription_nfc_instance_id_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# mbssessionid::check(), the MBS Session Identifiers of the Distribution Sessions of an Ingest Session once an update is applied, see the test's own file comment.
t_eaec96b74e87_7df127ba8ecd_6fd7a1bc360a_mbs_session_id_rules_exe = executable('test_eaec96b74e87_7df127ba8ecd_6fd7a1bc360a_mbs_session_id_rules',
    'test_eaec96b74e87_7df127ba8ecd_6fd7a1bc360a_mbs_session_id_rules.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_eaec96b74e87_7df127ba8ecd_6fd7a1bc360a_mbs_session_id_rules', t_eaec96b74e87_7df127ba8ecd_6fd7a1bc360a_mbs_session_id_rules_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# the in-session Object Repair Parameters of an announced Distribution Session, see the test's own file comment.
t_49eab36061aa_in_session_object_repair_parameters_exe = executable('test_49eab36061aa_in_session_object_repair_parameters',
    'test_49eab36061aa_in_session_object_repair_parameters.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_49eab36061aa_in_session_object_repair_parameters', t_49eab36061aa_in_session_object_repair_parameters_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# the Application Service Entry Point documents of an announced Distribution Session and their content type, see the test's own file comment.
t_70dea6ff521f_197d5219279a_application_service_entry_points_exe = executable('test_70dea6ff521f_197d5219279a_application_service_entry_points',
    'test_70dea6ff521f_197d5219279a_application_service_entry_points.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_70dea6ff521f_197d5219279a_application_service_entry_points', t_70dea6ff521f_197d5219279a_application_service_entry_points_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# the language of the names and descriptions of an announced MBS User Service, see the test's own file comment.
t_ca0ecf5e1799_71652aa99bbc_description_and_name_language_exe = executable('test_ca0ecf5e1799_71652aa99bbc_description_and_name_language',
    'test_ca0ecf5e1799_71652aa99bbc_description_and_name_language.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_ca0ecf5e1799_71652aa99bbc_description_and_name_language', t_ca0ecf5e1799_71652aa99bbc_description_and_name_language_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# the identifier of the Service Schedule Description of each active window, see the test's own file comment.
t_6e1e79e7c04f_service_schedule_ids_exe = executable('test_6e1e79e7c04f_service_schedule_ids',
    'test_6e1e79e7c04f_service_schedule_ids.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_6e1e79e7c04f_service_schedule_ids', t_6e1e79e7c04f_service_schedule_ids_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# the 3gpp-Sbi-Callback header of a StatusNotify request, see the test's own file comment.
t_dd7eba51b822_status_notify_callback_header_exe = executable('test_dd7eba51b822_status_notify_callback_header',
    'test_dd7eba51b822_status_notify_callback_header.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dd7eba51b822_status_notify_callback_header', t_dd7eba51b822_status_notify_callback_header_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# open5gs-mbsfd without a configured maximum for the body of a request: a JSON body of more than 16 million octets is refused with 413 and the cause
# MAX_JSON_SIZE_EXCEEDED at the three Nmbsf APIs, see the test's own file comment.
test_b5cae9f9a40d_request_limits_exe = executable('test_b5cae9f9a40d_request_limits',
    'test_b5cae9f9a40d_request_limits.cc',
    dependencies : [dependency('libcurl')],
    install : false)
test('test_b5cae9f9a40d_request_limits', test_b5cae9f9a40d_request_limits_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# the object repair base URL (objRepairUri) of a Distribution Session is answered, never taken from a request, see the test's own file comment.
t_fd5e5a1ffa0b_obj_repair_uri_exe = executable('test_fd5e5a1ffa0b_obj_repair_uri',
    'test_fd5e5a1ffa0b_obj_repair_uri.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_fd5e5a1ffa0b_obj_repair_uri', t_fd5e5a1ffa0b_obj_repair_uri_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# the SDP attributes that the Session Description of a Packet Distribution Session is not announced with, see the test's own file comment.
t_packet_sdp_restrictions_exe = executable('test_87a3811a86bd_05ef86e505cc_2c3e13f03c03_7a2467edcdcd_packet_sdp_restrictions',
    'test_87a3811a86bd_05ef86e505cc_2c3e13f03c03_7a2467edcdcd_packet_sdp_restrictions.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_87a3811a86bd_05ef86e505cc_2c3e13f03c03_7a2467edcdcd_packet_sdp_restrictions', t_packet_sdp_restrictions_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# anyueind::give(), the indication that any UE may join given to the MB-SMF for a Multicast MBS Session, see the test's own file comment.
t_8fd4be68efe1_any_ue_ind_exe = executable('test_8fd4be68efe1_any_ue_ind_of_multicast_session',
    'test_8fd4be68efe1_any_ue_ind_of_multicast_session.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_8fd4be68efe1_any_ue_ind_of_multicast_session', t_8fd4be68efe1_any_ue_ind_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# statsubscevents::requireDistSessionIds(), a subscription to an event of a Distribution Session names the Distribution Session, see the test's own file comment.
t_ead995474ece_event_needs_id_exe = executable('test_ead995474ece_dist_session_event_needs_id',
    'test_ead995474ece_dist_session_event_needs_id.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_ead995474ece_dist_session_event_needs_id', t_ead995474ece_event_needs_id_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# statsubsccollection::inactive(), the collection of the status subscriptions lists the active ones, see the test's own file comment.
t_270eb102d9e4_collection_exe = executable('test_270eb102d9e4_status_subscriptions_collection',
    'test_270eb102d9e4_status_subscriptions_collection.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_270eb102d9e4_status_subscriptions_collection', t_270eb102d9e4_collection_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# provisionedbitrate::provision(), the bit rate an Object Distribution Session is provisioned for at the MBSTF, see the test's own file comment.
t_33ac47bd82f5_provisioned_bit_rate_exe = executable('test_33ac47bd82f5_provisioned_bit_rate',
    'test_33ac47bd82f5_provisioned_bit_rate.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_33ac47bd82f5_provisioned_bit_rate', t_33ac47bd82f5_provisioned_bit_rate_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# contentcoding:: and the gzip answer of bundleresponse::, see the test's own file comment.
t_58f43b7537f1_gzip_exe = executable('test_58f43b7537f1_f7e70b1aab1e_gzip_content_coding',
    'test_58f43b7537f1_f7e70b1aab1e_gzip_content_coding.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_58f43b7537f1_f7e70b1aab1e_gzip_content_coding', t_58f43b7537f1_gzip_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# intendedservicearea::, the Intended Service Areas of a Broadcast MBS session in the announcement, see the test's own file comment.
t_3f111c4c47de_isa_exe = executable('test_3f111c4c47de_intended_service_areas',
    'test_3f111c4c47de_intended_service_areas.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_3f111c4c47de_intended_service_areas', t_3f111c4c47de_isa_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# mbssessionstatus:: and the delivery status subscription of a Broadcast MBS Session, see the test's own file comment.
t_d743edf18cff_status_events_exe = executable('test_d743edf18cff_mbs_session_status_events',
    'test_d743edf18cff_mbs_session_status_events.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d743edf18cff_mbs_session_status_events', t_d743edf18cff_status_events_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# mbstfstatussubscription::, the MBSF as consumer of the Nmbstf StatusSubscribe, StatusUnsubscribe and Retrieve operations, see the test's own file comment.
t_a04_mbstf_status_subscription_exe = executable('test_2949c6cf4a4d_30078b417184_a0140d3e0b48_50212b4d1702_mbstf_status_subscription',
    'test_2949c6cf4a4d_30078b417184_a0140d3e0b48_50212b4d1702_mbstf_status_subscription.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_2949c6cf4a4d_30078b417184_a0140d3e0b48_50212b4d1702_mbstf_status_subscription', t_a04_mbstf_status_subscription_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# redirect::, the redirection of a service request (307, 308) as the MBSF produces it and follows it, see the test's own file comment.
t_b01_redirect_exe = executable('test_0a1e5e394157_35da534aee36_c9b33920a798_86d6b52599bf_redirect_producer_and_consumer',
    'test_0a1e5e394157_35da534aee36_c9b33920a798_86d6b52599bf_redirect_producer_and_consumer.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_0a1e5e394157_35da534aee36_c9b33920a798_86d6b52599bf_redirect_producer_and_consumer', t_b01_redirect_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# redirect::decide() for the notifications of the MBSTF that the MBSF receives (mbsf.redirects with notification: true), see the test's own file comment.
t_us01_notification_redirect_exe = executable('test_581a33703f68_0d508544fb81_2947b0156c46_264dcc4df8b7_notification_redirect',
    'test_581a33703f68_0d508544fb81_2947b0156c46_264dcc4df8b7_notification_redirect.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_581a33703f68_0d508544fb81_2947b0156c46_264dcc4df8b7_notification_redirect', t_us01_notification_redirect_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# mbstfstatussubscription::, the update of a subscription at the MBSTF with a PATCH and its renewal before it expires, see the test's own file comment.
t_us02_mbstf_subscription_update_exe = executable('test_f474c983f7c9_3a39589deb8b_793f78ca25b1_mbstf_subscription_update',
    'test_f474c983f7c9_3a39589deb8b_793f78ca25b1_mbstf_subscription_update.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_f474c983f7c9_3a39589deb8b_793f78ca25b1_mbstf_subscription_update', t_us02_mbstf_subscription_update_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# pcfrules::, the requests to the BSF and the PCF and the SBA binding indication of the BSF, see the test's own file comment.
t_us03_pcf_requests_exe = executable('test_d957f8104333_pcf_requests_and_binding',
    'test_d957f8104333_pcf_requests_and_binding.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d957f8104333_pcf_requests_and_binding', t_us03_pcf_requests_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# pcfglue::, what the MBSF takes from an MBS Session for its context at the PCF, see the test's own file comment.
t_us03_pcf_glue_exe = executable('test_f768a276d80a_d7544f68143e_pcf_create_glue',
    'test_f768a276d80a_d7544f68143e_pcf_create_glue.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_f768a276d80a_d7544f68143e_pcf_create_glue', t_us03_pcf_glue_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSMFMBSSession::expectPolicy(), the MBS Session that waits for its context at the PCF, see the test's own file comment.
t_us03_pcf_gating_exe = executable('test_f768a276d80a_d7544f68143e_pcf_session_gating',
    'test_f768a276d80a_d7544f68143e_pcf_session_gating.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_f768a276d80a_d7544f68143e_pcf_session_gating', t_us03_pcf_gating_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# patchenh::, the entry of a Distribution Session in a PATCH body where MBSPatchEnh is negotiated, see the test's own file comment.
t_patch_enh_entries_exe = executable('test_patch_enh_entries_need_not_repeat_mandatory_attributes',
    'test_patch_enh_entries_need_not_repeat_mandatory_attributes.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_patch_enh_entries_need_not_repeat_mandatory_attributes', t_patch_enh_entries_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# updateresponse::, the 200 or 204 answer to a PUT or PATCH that succeeded, see the test's own file comment.
t_update_response_exe = executable('test_562e46dfb98a_b294c1fea13b_1ca53eb7ea98_d193e0d16db6_update_response_204',
    'test_562e46dfb98a_b294c1fea13b_1ca53eb7ea98_d193e0d16db6_update_response_204.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_562e46dfb98a_b294c1fea13b_1ca53eb7ea98_d193e0d16db6_update_response_204', t_update_response_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# bundleurl::mbs5Url() and notificationUrls(), the URLs of the USER_SER_AD notification, see the test's own file comment.
t_user_ser_ad_mbs5_exe = executable('test_bc10a06218b8_user_ser_ad_notification_mbs5_url',
    'test_bc10a06218b8_user_ser_ad_notification_mbs5_url.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_bc10a06218b8_user_ser_ad_notification_mbs5_url', t_user_ser_ad_mbs5_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# tmgiallocation::allocateFirst() and the rules about the wait for the answer and the TMGI given back, and MBSMFMBSSession::expectTmgiFirst(), see the test's own file comment.
t_tmgi_allocate_exe = executable('test_1dc2e205383c_tmgi_allocate_before_session',
    'test_1dc2e205383c_tmgi_allocate_before_session.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_1dc2e205383c_tmgi_allocate_before_session', t_tmgi_allocate_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# announcementtmgi::tmgiDecimal(), attributeRequired() and attributeValue(), the TMGI in the mbs-servicetype attribute of the Session Description, see the test's own
# file comment.
t_announcement_tmgi_exe = executable('test_03c38e7e1863_be0fbaf01ee0_1e5da92c7a8c_498e58fea442_announcement_tmgi',
    'test_03c38e7e1863_be0fbaf01ee0_1e5da92c7a8c_498e58fea442_announcement_tmgi.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_03c38e7e1863_be0fbaf01ee0_1e5da92c7a8c_498e58fea442_announcement_tmgi', t_announcement_tmgi_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# requestedstate::withoutRequestedState(), the mbsDistSessState that a request of an Application Provider carries, see the test's own file comment.
t_requested_state_exe = executable('test_d03813f4b04a_requested_dist_sess_state_ignored',
    'test_d03813f4b04a_requested_dist_sess_state_ignored.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d03813f4b04a_requested_dist_sess_state_ignored', t_requested_state_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')
# conformanceprofile::conforms(), a Distribution Session Description without conformanceProfiles conforms to the Baseline profile, see the test's own file comment.
t_8d930adf25fd_baseline_profile_exe = executable('test_8d930adf25fd_fdc04e13fe06_baseline_conformance_profile',
    'test_8d930adf25fd_fdc04e13fe06_baseline_conformance_profile.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_8d930adf25fd_fdc04e13fe06_baseline_conformance_profile', t_8d930adf25fd_baseline_profile_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSProblemCause::lookup(), the refusals of an MBS service area that the library of the MB-SMF consumer reports are relayed, see the test's own file comment.
t_02adb1b52687_area_refusal_exe = executable('test_02adb1b52687_8916070b7dbe_service_area_refusal',
    'test_02adb1b52687_8916070b7dbe_service_area_refusal.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_02adb1b52687_8916070b7dbe_service_area_refusal', t_02adb1b52687_area_refusal_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# pcfrules, the bodies of the requests to the PCF for the MBS Application Session Context and the answers read from it, see the test's own file comment.
t_f768a276d80a_pcf_bodies_exe = executable('test_f768a276d80a_20228ae1721e_d4783e11850c_pcf_context_bodies',
    'test_f768a276d80a_20228ae1721e_d4783e11850c_pcf_context_bodies.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_f768a276d80a_20228ae1721e_d4783e11850c_pcf_context_bodies', t_f768a276d80a_pcf_bodies_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# pcfflow::Context, the order of the steps with the TMGI allocation, the BSF and the PCF, see the test's own file comment.
t_d7544f68143e_pcf_flow_exe = executable('test_d7544f68143e_91256aca94e1_48e2a9537e1f_pcf_flow',
    'test_d7544f68143e_91256aca94e1_48e2a9537e1f_pcf_flow.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d7544f68143e_91256aca94e1_48e2a9537e1f_pcf_flow', t_d7544f68143e_pcf_flow_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')
# MBSSF key identifiers and the generation and rotation of the MSK and the MTK, see the test's own file comment.
t_3303a6f542ba_msk_and_mtk_exe = executable('test_3303a6f542ba_msk_and_mtk_generation',
    'test_3303a6f542ba_msk_and_mtk_generation.cc',
    dependencies : [libmbssf_dep],
    install : false)
test('test_3303a6f542ba_msk_and_mtk_generation', t_3303a6f542ba_msk_and_mtk_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSSF MIKEY messages of the MSK and the MTK, against vectors that tests/data/mikey_known_answers.py builds independently, see the test's own file comment.
t_12c76a2b22c6_mikey_exe = executable('test_12c76a2b22c6_1d458929b4da_mikey_messages',
    'test_12c76a2b22c6_1d458929b4da_mikey_messages.cc',
    dependencies : [libmbssf_dep],
    install : false)
test('test_12c76a2b22c6_1d458929b4da_mikey_messages', t_12c76a2b22c6_mikey_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSSF endpoint of the MBS-10 reference point: registration, MSK request and deregistration with HTTP Digest, see the test's own file comment.
t_58b08a7d4262_mbs10_exe = executable('test_58b08a7d4262_mbs10_key_management',
    'test_58b08a7d4262_mbs10_key_management.cc',
    dependencies : [libmbssf_dep],
    install : false)
test('test_58b08a7d4262_mbs10_key_management', t_58b08a7d4262_mbs10_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSSF delivery of the MSK to the UE in MIKEY messages over UDP, with the verification message and the retransmission, see the test's own file comment.
t_1d458929b4da_mikey_delivery_exe = executable('test_1d458929b4da_mikey_delivery_to_ue',
    'test_1d458929b4da_mikey_delivery_to_ue.cc',
    dependencies : [libmbssf_dep],
    install : false)
test('test_1d458929b4da_mikey_delivery_to_ue', t_1d458929b4da_mikey_delivery_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSSF HTTP server of the MBS-10 reference point: libcurl as the Digest client, the Server header, the order of the response and the deliveries, TLS and the address of the peer, see the test's own file comment.
t_58b08a7d4262_8f401d02072e_http_exe = executable('test_58b08a7d4262_8f401d02072e_mbs10_http_server',
    'test_58b08a7d4262_8f401d02072e_mbs10_http_server.cc',
    dependencies : [libmbssf_dep, dependency('libcurl'), dependency('openssl')],
    install : false)
test('test_58b08a7d4262_8f401d02072e_mbs10_http_server', t_58b08a7d4262_8f401d02072e_http_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# securitydesc::violation() and securitydesc::model(), the SecurityDescription of a protected Distribution Session, see the test's own file comment.
t_84166cca5464_security_description_exe = executable('test_84166cca5464_038c663edb59_security_description',
    'test_84166cca5464_038c663edb59_security_description.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_84166cca5464_038c663edb59_security_description', t_84166cca5464_security_description_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# MBSSF as the NAF of GBA: the keys of the UEs from the BSF (Nbsp_GBA, TS 29.309), MUK and MRK from them, against the MRK that tests/data/gba_known_answers.py makes, see the test's own file comment.
t_6ab7ab06af8e_gba_exe = executable('test_6ab7ab06af8e_gba_credentials',
    'test_6ab7ab06af8e_gba_credentials.cc',
    dependencies : [libmbssf_dep, dependency('libcurl')],
    install : false)
test('test_6ab7ab06af8e_gba_credentials', t_6ab7ab06af8e_gba_exe, suite: 'unit', timeout: 120, protocol: 'exitcode')

# MBSSF as the AF of AKMA: KAF from the AAnF (Naanf_AKMA, TS 29.535), MUK and MRK from it, the realm of AKMA next to that of GBA, against the MRK that tests/data/akma_known_answers.py makes, see the test's own file comment.
t_6ab7ab06af8e_akma_exe = executable('test_6ab7ab06af8e_akma_credentials',
    'test_6ab7ab06af8e_akma_credentials.cc',
    dependencies : [libmbssf_dep, dependency('libcurl')],
    install : false)
test('test_6ab7ab06af8e_akma_credentials', t_6ab7ab06af8e_akma_exe, suite: 'unit', timeout: 120, protocol: 'exitcode')

# MBSSF as one running unit: the endpoint, the MSK delivery to the UE, the rotation of the keys that are due and the MIKEY message of the MTK for the MBSTF, see the test's own file comment.
t_0a6439b11b51_runtime_exe = executable('test_0a6439b11b51_mbssf_runtime',
    'test_0a6439b11b51_mbssf_runtime.cc',
    dependencies : [libmbssf_dep, dependency('libcurl')],
    install : false)
test('test_0a6439b11b51_mbssf_runtime', t_0a6439b11b51_runtime_exe, suite: 'unit', timeout: 120, protocol: 'exitcode')

# mbssfconfig::parse() and the MbssfService module: the configuration of the mbssf root key, the protection of a Distribution Session and the Server header, see the test's own file comment.
t_84166cca5464_8f401d02072e_mbssf_module_exe = executable('test_84166cca5464_8f401d02072e_mbssf_module',
    'test_84166cca5464_8f401d02072e_mbssf_module.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep, dependency('libcurl')],
    install : false)
test('test_84166cca5464_8f401d02072e_mbssf_module', t_84166cca5464_8f401d02072e_mbssf_module_exe, suite: 'unit', timeout: 120, protocol: 'exitcode')

# updateresponse::subscriptionAnswer(), the 200 or 204 answer to a PUT or PATCH of a Status Subscription that succeeded, see the test's own file comment.
t_fc8841c6f089_1a55a21f0511_exe = executable('test_fc8841c6f089_1a55a21f0511_status_subscription_update_204',
    'test_fc8841c6f089_1a55a21f0511_status_subscription_update_204.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_fc8841c6f089_1a55a21f0511_status_subscription_update_204', t_fc8841c6f089_1a55a21f0511_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# admission::, the overload control and the checks of the Content-Length and the query parameters of a request, see the test's own file comment.
t_b5cae9f9a40d_admission_exe = executable('test_b5cae9f9a40d_admission_control_and_request_checks',
    'test_b5cae9f9a40d_admission_control_and_request_checks.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_b5cae9f9a40d_admission_control_and_request_checks', t_b5cae9f9a40d_admission_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# nfserverheader::value(), the Server header of a response of the Nmbsf APIs, see the test's own file comment.
t_4769851e02b2_server_header_exe = executable('test_4769851e02b2_nf_server_header',
    'test_4769851e02b2_nf_server_header.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_4769851e02b2_nf_server_header', t_4769851e02b2_server_header_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# expiry::deactivatesAtEnd() and expiry::progress(), an ACTIVE Distribution Session is DEACTIVATING at the end of the schedule and a released one does not hold the release back, see the test's own file comment.
t_f7ea1a9aedf6_deactivating_exe = executable('test_f7ea1a9aedf6_deactivating_at_end_of_schedule',
    'test_f7ea1a9aedf6_deactivating_at_end_of_schedule.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_f7ea1a9aedf6_deactivating_at_end_of_schedule', t_f7ea1a9aedf6_deactivating_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# expiry::deactivatesBeforeRemoval(), an ACTIVE Distribution Session that the Application Provider destroys is deactivated first, see the test's own file comment.
t_f7ea1a9aedf6_before_removal_exe = executable('test_f7ea1a9aedf6_deactivating_before_removal',
    'test_f7ea1a9aedf6_deactivating_before_removal.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_f7ea1a9aedf6_deactivating_before_removal', t_f7ea1a9aedf6_before_removal_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# areagroups::carriesGroups() and reducedAreaOf(), and MBSMFMBSSession::getRefusedAreaGroups(): the groups of an MBS Service Area that no single MB-SMF covers, see the
# test's own file comment.
t_area_groups_exe = executable('test_02adb1b52687_8916070b7dbe_area_groups',
    'test_02adb1b52687_8916070b7dbe_area_groups.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_02adb1b52687_8916070b7dbe_area_groups', t_area_groups_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# redirect::requiredTarget(), the NF instance that every redirection of mbsf.redirects names, see the test's own file comment.
t_redirect_target_exe = executable('test_54b7da23c023_redirect_target_required',
    'test_54b7da23c023_redirect_target_required.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_54b7da23c023_redirect_target_required', t_redirect_target_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# mbstfstatussubscription::suggestedExpiryTime() and the expiryTime of the DistSessionSubscription of the StatusSubscribe, see the test's own file comment.
t_status_subscribe_expiry_exe = executable('test_04e4b002ceaf_status_subscribe_expiry_time',
    'test_04e4b002ceaf_status_subscribe_expiry_time.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_04e4b002ceaf_status_subscribe_expiry_time', t_status_subscribe_expiry_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The User-Agent header of the requests that the MBSF makes to the MBSTF at Nmb2, see the test's own file comment.
t_nmb2_user_agent_exe = executable('test_9ac1a99d79f7_nmb2_user_agent',
    'test_9ac1a99d79f7_nmb2_user_agent.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_9ac1a99d79f7_nmb2_user_agent', t_nmb2_user_agent_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The Binding Indication of the MBSTF is kept and sent back as a Routing Binding Indication, see the test's own file comment.
t_binding_indication_exe = executable('test_dd7eba51b822_binding_indication_routing',
    'test_dd7eba51b822_binding_indication_routing.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dd7eba51b822_binding_indication_routing', t_binding_indication_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The backupnf parameter of the Binding Indication is kept and sent back, see the test's own file comment.
t_binding_indication_backupnf_exe = executable('test_dd7eba51b822_binding_indication_backupnf',
    'test_dd7eba51b822_binding_indication_backupnf.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dd7eba51b822_binding_indication_backupnf', t_binding_indication_backupnf_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The no-redundancy parameter of the Binding Indication ends the Routing Binding Indication of the resource, see the test's own file comment.
t_binding_indication_no_redundancy_exe = executable('test_dd7eba51b822_binding_indication_no_redundancy',
    'test_dd7eba51b822_binding_indication_no_redundancy.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dd7eba51b822_binding_indication_no_redundancy', t_binding_indication_no_redundancy_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# A comma or a semicolon in a quoted value of the Binding Indication is part of the value, see the test's own file comment.
t_binding_indication_quoted_values_exe = executable('test_dd7eba51b822_binding_indication_quoted_values',
    'test_dd7eba51b822_binding_indication_quoted_values.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dd7eba51b822_binding_indication_quoted_values', t_binding_indication_quoted_values_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The response of the MBSF carries exactly one Server header, see the test's own file comment.
t_single_server_header_exe = executable('test_4769851e02b2_single_server_header',
    'test_4769851e02b2_single_server_header.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_4769851e02b2_single_server_header', t_single_server_header_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The repair base URLs that the MBSF puts into the Object Distribution Data at Nmb2, see the test's own file comment.
t_repair_ingest_base_url_exe = executable('test_f03a40022abb_repair_ingest_base_url',
    'test_f03a40022abb_repair_ingest_base_url.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_f03a40022abb_repair_ingest_base_url', t_repair_ingest_base_url_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The 3gpp-Sbi-NF-Peer-Info header of the responses of the MBSF, see the test's own file comment.
t_nf_peer_info_response_exe = executable('test_dd7eba51b822_nf_peer_info_response',
    'test_dd7eba51b822_nf_peer_info_response.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dd7eba51b822_nf_peer_info_response', t_nf_peer_info_response_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The verification of the Client Credentials Assertion, and the causes of TS 29.500 clause 6.7.5.2, see the test's own file comment.
t_client_credentials_assertion_exe = executable('test_b5cae9f9a40d_client_credentials_assertion',
    'test_b5cae9f9a40d_client_credentials_assertion.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep, dependency('openssl')],
    install : false)
test('test_b5cae9f9a40d_client_credentials_assertion', t_client_credentials_assertion_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The Client Credentials Assertion at the daemon: the 403 and the cause of each failure, and what is left alone, see the test's own file comment.
t_client_credentials_daemon_exe = executable('test_b5cae9f9a40d_client_credentials_at_nmbsf',
    'test_b5cae9f9a40d_client_credentials_at_nmbsf.cc',
    dependencies : [dependency('openssl'), dependency('libcurl')],
    install : false)
test('test_b5cae9f9a40d_client_credentials_at_nmbsf', t_client_credentials_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# The causes NF_FAILOVER and NF_SERVICE_FAILOVER, see the test's own file comment.
t_unavailable_exe = executable('test_b5cae9f9a40d_unavailable_nf_and_services',
    'test_b5cae9f9a40d_unavailable_nf_and_services.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_b5cae9f9a40d_unavailable_nf_and_services', t_unavailable_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The same at the daemon: the 500 and the cause of the NF or the service that mbsf.unavailable names, see the test's own file comment.
t_unavailable_daemon_exe = executable('test_b5cae9f9a40d_unavailable_at_nmbsf',
    'test_b5cae9f9a40d_unavailable_at_nmbsf.cc',
    dependencies : [dependency('libcurl')],
    install : false)
test('test_b5cae9f9a40d_unavailable_at_nmbsf', t_unavailable_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# The state of the replica of a Distribution Session when it is created in the MBSTF, see the test's own file comment.
t_replica_inactive_exe = executable('test_a869d7a1acf0_replica_inactive_at_create',
    'test_a869d7a1acf0_replica_inactive_at_create.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_a869d7a1acf0_replica_inactive_at_create', t_replica_inactive_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The MBS Service Information of the members of a multiplex, combined, see the test's own file comment.
t_multiplex_service_info_exe = executable('test_a67404ff1a6f_multiplex_service_info',
    'test_a67404ff1a6f_multiplex_service_info.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_a67404ff1a6f_multiplex_service_info', t_multiplex_service_info_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The MBS Session of a multiplex has the combination of what its members give, see the test's own file comment.
t_multiplex_session_service_info_exe = executable('test_a67404ff1a6f_multiplex_session_service_info',
    'test_a67404ff1a6f_multiplex_session_service_info.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_a67404ff1a6f_multiplex_session_service_info', t_multiplex_session_service_info_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# Which Distribution Sessions the announcement of an Ingest Session describes, see the test's own file comment.
t_session_announced_exe = executable('test_74efeee59d3d_session_announced_when_established',
    'test_74efeee59d3d_session_announced_when_established.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_74efeee59d3d_session_announced_when_established', t_session_announced_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# What the members of a multiplex are compared on, and the FSA identifier and the restricted membership flag that their MBS Session takes, see the test's own file comment.
t_a67404ff1a6f_members_differ_exe = executable('test_a67404ff1a6f_multiplex_members_differ',
    'test_a67404ff1a6f_multiplex_members_differ.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_a67404ff1a6f_multiplex_members_differ', t_a67404ff1a6f_members_differ_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# An entry of servNameDescs with a name only or a description only still gives a complete announcement, see the test's own file comment.
t_8643b60e94e0_name_or_description_exe = executable('test_8643b60e94e0_02c052fc5d09_name_or_description_only',
    'test_8643b60e94e0_02c052fc5d09_name_or_description_only.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_8643b60e94e0_02c052fc5d09_name_or_description_only', t_8643b60e94e0_name_or_description_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The term identifiers of the conformance profiles that the MBSF lists are URNs or URLs and writable as an encodedv, see the test's own file comment.
t_9180cb58f712_term_identifiers_exe = executable('test_9180cb58f712_a13f3bde3451_profile_term_identifiers',
    'test_9180cb58f712_a13f3bde3451_profile_term_identifiers.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_9180cb58f712_a13f3bde3451_profile_term_identifiers', t_9180cb58f712_term_identifiers_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The multicast session security context that the MBSF gives the MB-SMF, from the MSK and the MTK of the MBSSF module, see the test's own file comment.
test_684141351170_mbs_security_context_exe = executable('test_684141351170_mbs_security_context_to_mbsmf',
    'test_684141351170_mbs_security_context_to_mbsmf.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_684141351170_mbs_security_context_to_mbsmf', test_684141351170_mbs_security_context_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The entity of a provisioned Distribution Session is INACTIVE until the MBSTF has created its replica, and then moves to the state of the schedule, see the test's own file comment.
t_a869d7a1acf0_entity_state_exe = executable('test_a869d7a1acf0_entity_inactive_until_replica_created',
    'test_a869d7a1acf0_entity_inactive_until_replica_created.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_a869d7a1acf0_entity_inactive_until_replica_created', t_a869d7a1acf0_entity_state_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The new version of the Session Description with an extended end time, sent in-band through the MBSTF, see the test's own file comment.
t_3194f883acdc_in_band_sd_exe = executable('test_3194f883acdc_fa8442653463_in_band_session_description',
    'test_3194f883acdc_fa8442653463_in_band_session_description.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_3194f883acdc_fa8442653463_in_band_session_description', t_3194f883acdc_in_band_sd_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The authorization of a UE to the user services by the local configuration or, where it has no rule for the user, by the UDM, see the test's own file comment.
t_1045702416d5_udm_exe = executable('test_1045702416d5_udm_authorization',
    'test_1045702416d5_udm_authorization.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_1045702416d5_udm_authorization', t_1045702416d5_udm_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The Associated Delivery Procedure Description made from the object repair parameters of a Distribution Session and sent in-band when they change, see the test's own file comment.
t_de8633785b8c_adpd_exe = executable('test_de8633785b8c_associated_procedure_description',
    'test_de8633785b8c_associated_procedure_description.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_de8633785b8c_associated_procedure_description', t_de8633785b8c_adpd_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The MIKEY message of the MTK of a download session, sent in-band through the MBSTF, see the test's own file comment.
t_b8dcaf3cae8b_mikey_exe = executable('test_b8dcaf3cae8b_mikey_in_band',
    'test_b8dcaf3cae8b_mikey_in_band.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_b8dcaf3cae8b_mikey_in_band', t_b8dcaf3cae8b_mikey_exe, suite: 'unit',
     args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The Service Schedule Descriptions that announce the active periods of an Ingest Session, see the test's own file comment.
t_303baca4bd73_4e191bfe135c_72af686f0f62_81428048a723_b29dcb8f_exe = executable('test_303baca4bd73_4e191bfe135c_72af686f0f62_81428048a723_b29dcb8f7229_b58351096179_service_schedule_description',
    'test_303baca4bd73_4e191bfe135c_72af686f0f62_81428048a723_b29dcb8f7229_b58351096179_service_schedule_description.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_303baca4bd73_4e191bfe135c_72af686f0f62_81428048a723_b29dcb8f7229_b58351096179_service_schedule_description', t_303baca4bd73_4e191bfe135c_72af686f0f62_81428048a723_b29dcb8f_exe, suite: 'unit', args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The request that deletes an MBS Distribution Session in the MBSTF, see the test's own file comment.
t_dbfdd10cd257_nmb2_distribution_session_delete_exe = executable('test_dbfdd10cd257_nmb2_distribution_session_delete',
    'test_dbfdd10cd257_nmb2_distribution_session_delete.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_dbfdd10cd257_nmb2_distribution_session_delete', t_dbfdd10cd257_nmb2_distribution_session_delete_exe, suite: 'unit', args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The application errors of the Nmbsf_MBSUserDataIngestSession service and their HTTP statuses, see the test's own file comment.
t_4c874c60ec5a_5b4926fa7fc5_d73881e0210b_6e6a04bd230f_b4780e45_exe = executable('test_4c874c60ec5a_5b4926fa7fc5_d73881e0210b_6e6a04bd230f_b4780e45d5c1_application_error_statuses',
    'test_4c874c60ec5a_5b4926fa7fc5_d73881e0210b_6e6a04bd230f_b4780e45d5c1_application_error_statuses.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_4c874c60ec5a_5b4926fa7fc5_d73881e0210b_6e6a04bd230f_b4780e45d5c1_application_error_statuses', t_4c874c60ec5a_5b4926fa7fc5_d73881e0210b_6e6a04bd230f_b4780e45_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The state of a Distribution Session before and at the start of its active period, and the t-line, see the test's own file comment.
t_3272b255b827_a19fbea160cb_47243628da9e_d88e994ffe92_active_p_exe = executable('test_3272b255b827_a19fbea160cb_47243628da9e_d88e994ffe92_active_period_states_and_time_range',
    'test_3272b255b827_a19fbea160cb_47243628da9e_d88e994ffe92_active_period_states_and_time_range.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_3272b255b827_a19fbea160cb_47243628da9e_d88e994ffe92_active_period_states_and_time_range', t_3272b255b827_a19fbea160cb_47243628da9e_d88e994ffe92_active_p_exe, suite: 'unit', args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# Each optional feature of the Nmbsf_MBSUserDataIngestSession API offered alone, see the test's own file comment.
t_3fca37f21f91_9ab233b5b734_acb190a5664b_31450e0255e7_user_dat_exe = executable('test_3fca37f21f91_9ab233b5b734_acb190a5664b_31450e0255e7_user_data_ing_features_one_by_one',
    'test_3fca37f21f91_9ab233b5b734_acb190a5664b_31450e0255e7_user_data_ing_features_one_by_one.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_3fca37f21f91_9ab233b5b734_acb190a5664b_31450e0255e7_user_data_ing_features_one_by_one', t_3fca37f21f91_9ab233b5b734_acb190a5664b_31450e0255e7_user_dat_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The active period attributes of the Ingest Session and of its PATCH bodies, see the test's own file comment.
t_c3f431d6e7e4_82099a7f3f71_f2b98574d46b_f08c128cd938_70d8909b_exe = executable('test_c3f431d6e7e4_82099a7f3f71_f2b98574d46b_f08c128cd938_70d8909b2c13_d6288db67b01_ing_session_active_period_types',
    'test_c3f431d6e7e4_82099a7f3f71_f2b98574d46b_f08c128cd938_70d8909b2c13_d6288db67b01_ing_session_active_period_types.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_c3f431d6e7e4_82099a7f3f71_f2b98574d46b_f08c128cd938_70d8909b2c13_d6288db67b01_ing_session_active_period_types', t_c3f431d6e7e4_82099a7f3f71_f2b98574d46b_f08c128cd938_70d8909b_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The bundle response of the User Service Description retrieval API, see the test's own file comment.
t_3df443010c17_fce3faab51cd_4c2a9d03efed_bcb125e2fd38_6ff90c6a_exe = executable('test_3df443010c17_fce3faab51cd_4c2a9d03efed_bcb125e2fd38_6ff90c6a43f6_ca538629d09f_discovery_bundle_response',
    'test_3df443010c17_fce3faab51cd_4c2a9d03efed_bcb125e2fd38_6ff90c6a43f6_ca538629d09f_discovery_bundle_response.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_3df443010c17_fce3faab51cd_4c2a9d03efed_bcb125e2fd38_6ff90c6a43f6_ca538629d09f_discovery_bundle_response', t_3df443010c17_fce3faab51cd_4c2a9d03efed_bcb125e2fd38_6ff90c6a_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The HTTP/1.1 endpoint of the MBS AF and TLS on it, see the test's own file comment.
t_d3f1ac774409_552519a59e33_387a0b354178_mbs_af_http11_and_tls_exe = executable('test_d3f1ac774409_552519a59e33_387a0b354178_mbs_af_http11_and_tls',
    'test_d3f1ac774409_552519a59e33_387a0b354178_mbs_af_http11_and_tls.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_d3f1ac774409_552519a59e33_387a0b354178_mbs_af_http11_and_tls', t_d3f1ac774409_552519a59e33_387a0b354178_mbs_af_http11_and_tls_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# Cases 25c2e45baab0, e435311b8034, 475cf3debd5e, 65ee1b88c9a6: mbsFSAId and nrParameters of the AvailabilityInformation
t_25c2e45baab0_e435311b8034_475cf3debd5e_65ee1b88c9a6_availabi_exe = executable('test_25c2e45baab0_e435311b8034_475cf3debd5e_65ee1b88c9a6_availability_fsa_id_and_nr_parameters',
    'test_25c2e45baab0_e435311b8034_475cf3debd5e_65ee1b88c9a6_availability_fsa_id_and_nr_parameters.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_25c2e45baab0_e435311b8034_475cf3debd5e_65ee1b88c9a6_availability_fsa_id_and_nr_parameters', t_25c2e45baab0_e435311b8034_475cf3debd5e_65ee1b88c9a6_availabi_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# Cases 0df22b1b0340, afd0944d05a1, 5735912b9389, 2d7fd69ff245: the Distribution Session Description of a provisioned session
t_0df22b1b0340_afd0944d05a1_5735912b9389_2d7fd69ff245_distribu_exe = executable('test_0df22b1b0340_afd0944d05a1_5735912b9389_2d7fd69ff245_distribution_session_description',
    'test_0df22b1b0340_afd0944d05a1_5735912b9389_2d7fd69ff245_distribution_session_description.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_0df22b1b0340_afd0944d05a1_5735912b9389_2d7fd69ff245_distribution_session_description', t_0df22b1b0340_afd0944d05a1_5735912b9389_2d7fd69ff245_distribu_exe, suite: 'unit', args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# The Nmbsf_MBSUserService API of the daemon: the creation, retrieval, update, modification and deletion of an MBS User Service and its attributes, see the test's own file comment.
t_us_api_daemon_exe = executable('test_4f9655e40686_6b55d7ec89f3_a018040c1b8e_user_service_api_at_daemon',
    'test_4f9655e40686_6b55d7ec89f3_a018040c1b8e_user_service_api_at_daemon.cc',
    dependencies : [dependency('libcurl')],
    install : false)
test('test_4f9655e40686_6b55d7ec89f3_a018040c1b8e_user_service_api_at_daemon', t_us_api_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# The operations of the Nmbsf_MBSUserService API and the attributes of the MBS User Service entity at the daemon, see the test's own file comment.
t_us_operations_daemon_exe = executable('test_d1f49e371b77_eef55ff993d8_user_service_operations_at_daemon',
    'test_d1f49e371b77_eef55ff993d8_user_service_operations_at_daemon.cc',
    dependencies : [dependency('libcurl')],
    install : false)
test('test_d1f49e371b77_eef55ff993d8_user_service_operations_at_daemon', t_us_operations_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# The HTTP conventions of the Nmbsf APIs (HTTP/2, JSON, the error responses) at the daemon, see the test's own file comment.
t_nmbsf_http_daemon_exe = executable('test_12c9ef5dc4c2_232b7b7137eb_nmbsf_http_conventions_at_daemon',
    'test_12c9ef5dc4c2_232b7b7137eb_nmbsf_http_conventions_at_daemon.cc',
    dependencies : [dependency('libcurl')],
    install : false)
test('test_12c9ef5dc4c2_232b7b7137eb_nmbsf_http_conventions_at_daemon', t_nmbsf_http_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Cases 28e8cd34f488, 4ebde0b186bf, bf68dd5a4424, d11e932a08fe, e8d4866fc77b, f01c4fcf3dec: the redirection of the requests of the Nmbsf APIs by the daemon
t_redirect_daemon_exe = executable('test_28e8cd34f488_4ebde0b186bf_bf68dd5a4424_d11e932a08fe_e8d4866fc77b_f01c4fcf3dec_redirect_at_daemon',
    'test_28e8cd34f488_4ebde0b186bf_bf68dd5a4424_d11e932a08fe_e8d4866fc77b_f01c4fcf3dec_redirect_at_daemon.cc',
    dependencies : [dependency('libcurl')],
    install : false)
test('test_28e8cd34f488_4ebde0b186bf_bf68dd5a4424_d11e932a08fe_e8d4866fc77b_f01c4fcf3dec_redirect_at_daemon', t_redirect_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 120, protocol: 'exitcode')

# Cases a02074c4b88a, ef31b03dc0eb: the resource URI of the User Service Description retrieval API of the MBS AF of the daemon
t_discovery_daemon_exe = executable('test_a02074c4b88a_ef31b03dc0eb_user_service_discovery_api_at_daemon',
    'test_a02074c4b88a_ef31b03dc0eb_user_service_discovery_api_at_daemon.cc',
    dependencies : [dependency('libcurl')],
    install : false)
test('test_a02074c4b88a_ef31b03dc0eb_user_service_discovery_api_at_daemon', t_discovery_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 120, protocol: 'exitcode')

# Cases 4bd79373a00c, f3c1b94c9fa6: the any UE indication and the NR RedCap UE information of the MBS Session at the MB-SMF
t_4bd79373a00c_f3c1b94c9fa6_mb_smf_session_any_ue_and_redcap_exe = executable('test_4bd79373a00c_f3c1b94c9fa6_mb_smf_session_any_ue_and_redcap',
    'test_4bd79373a00c_f3c1b94c9fa6_mb_smf_session_any_ue_and_redcap.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_4bd79373a00c_f3c1b94c9fa6_mb_smf_session_any_ue_and_redcap', t_4bd79373a00c_f3c1b94c9fa6_mb_smf_session_any_ue_and_redcap_exe, suite: 'unit', args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# Cases c4336c0414ba 490e9740fe43 ca511c88cbc7 c95a42bc5a4b 24b0793cfd09 and others: the Nmbsf_MBSUserDataIngestSession API of the daemon, with a stand-in for the NRF, the MB-SMF and the MBSTF
t_ingest_daemon_exe = executable('test_c4336c0414ba_490e9740fe43_ca511c88cbc7_c95a42bc5a4b_24b0793cfd09_ingest_session_api_at_daemon',
    'test_c4336c0414ba_490e9740fe43_ca511c88cbc7_c95a42bc5a4b_24b0793cfd09_ingest_session_api_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_c4336c0414ba_490e9740fe43_ca511c88cbc7_c95a42bc5a4b_24b0793cfd09_ingest_session_api_at_daemon', t_ingest_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# The operations of the Nmbsf_MBSUserDataIngestSession API of the daemon (collection, attributes, PUT, PATCH, deletion, announcement, status subscription update), see the test's own file comment.
t_ingest_operations_daemon_exe = executable('test_d5e583a1312e_e59ff3dec4ec_ingest_session_operations_at_daemon',
    'test_d5e583a1312e_e59ff3dec4ec_ingest_session_operations_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_d5e583a1312e_e59ff3dec4ec_ingest_session_operations_at_daemon', t_ingest_operations_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# The attributes of an MBS Distribution Session that the MBSF gives to the MB-SMF and the MBSTF, and the combinations that are refused, see the test's own file comment.
t_ingest_attributes_daemon_exe = executable('test_194150b21a6d_532e155f8abc_ingest_attributes_to_peers_at_daemon',
    'test_194150b21a6d_532e155f8abc_ingest_attributes_to_peers_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_194150b21a6d_532e155f8abc_ingest_attributes_to_peers_at_daemon', t_ingest_attributes_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# The MBS User Service Description that the MBSF gives at MBS-5 with its Session Descriptions and schedule, the announcement channel, the three announcement modes and the
# activation at each scheduled time, see the test's own file comment.
t_user_service_description_daemon_exe = executable('test_64901d433f57_6dfecc9f9ce9_user_service_description_at_daemon',
    'test_64901d433f57_6dfecc9f9ce9_user_service_description_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_64901d433f57_6dfecc9f9ce9_user_service_description_at_daemon', t_user_service_description_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Case d6e95aee63c9: the Distribution Sessions of a multiplex have the same MBS Session Identifier, at the daemon
t_multiplex_same_id_daemon_exe = executable('test_d6e95aee63c9_multiplex_same_mbs_session_id_at_daemon',
    'test_d6e95aee63c9_multiplex_same_mbs_session_id_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_d6e95aee63c9_multiplex_same_mbs_session_id_at_daemon', t_multiplex_same_id_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Case 3464bc25b328: the key of a Distribution Session as one segment of a URL and as the name of a file, see the test's own file comment.
t_key_as_locator_exe = executable('test_3464bc25b328_distribution_session_key_as_locator',
    'test_3464bc25b328_distribution_session_key_as_locator.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_3464bc25b328_distribution_session_key_as_locator', t_key_as_locator_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

t_key_as_locator_daemon_exe = executable('test_3464bc25b328_distribution_session_key_as_locator_at_daemon',
    'test_3464bc25b328_distribution_session_key_as_locator_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_3464bc25b328_distribution_session_key_as_locator_at_daemon', t_key_as_locator_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Case d6412ee0dbc1: the access token that the MBSF obtains for the Nmbstf-distsession API when OAuth2 is used, with a stand-in for the NRF, the MB-SMF and the MBSTF
t_oauth_daemon_exe = executable('test_d6412ee0dbc1_nmbstf_access_token_at_daemon',
    'test_d6412ee0dbc1_nmbstf_access_token_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_d6412ee0dbc1_nmbstf_access_token_at_daemon', t_oauth_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Cases d58e51288c5d 53188feebf9b 72547181af82 8878b1b210a8 4ec50b595f59 and others: the status subscriptions of the Nmbsf_MBSUserDataIngestSession API of the daemon, with a stand-in for the NRF, the MB-SMF and the MBSTF
t_statsubsc_daemon_exe = executable('test_d58e51288c5d_53188feebf9b_72547181af82_8878b1b210a8_4ec50b595f59_status_subscription_api_at_daemon',
    'test_d58e51288c5d_53188feebf9b_72547181af82_8878b1b210a8_4ec50b595f59_status_subscription_api_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_d58e51288c5d_53188feebf9b_72547181af82_8878b1b210a8_4ec50b595f59_status_subscription_api_at_daemon', t_statsubsc_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Cases 002a1f35e06e 0dca16c91ead 9e36115452ef 5aafcb63c4c2 and others: the status subscription resources, the notification and the data types of the Nmbsf_MBSUserDataIngestSession API at the daemon, see the test's own file comment
t_statsubsc_res_exe = executable('test_002a1f35e06e_0dca16c91ead_status_subscription_resources_at_daemon',
    'test_002a1f35e06e_0dca16c91ead_status_subscription_resources_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_002a1f35e06e_0dca16c91ead_status_subscription_resources_at_daemon', t_statsubsc_res_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Cases 13143d328710 181889ef621e 39d373026cc2 d6049b42c645 1f5193a0797e and others: the User Service Descriptions bundle at MBS-5 and the announcement channel at MBS-4-MC at the daemon, see the test's own file comment
t_usd_bundle_exe = executable('test_13143d328710_181889ef621e_user_service_descriptions_bundle_at_daemon',
    'test_13143d328710_181889ef621e_user_service_descriptions_bundle_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2'), dependency('libmicrohttpd')],
    install : false)
test('test_13143d328710_181889ef621e_user_service_descriptions_bundle_at_daemon', t_usd_bundle_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Case cf253ebc0ef1: one Application Service Description for each Distribution Session Description, see the test's own file comment
t_cf253ebc0ef1_one_application_service_description_exe = executable('test_cf253ebc0ef1_one_application_service_description',
    'test_cf253ebc0ef1_one_application_service_description.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_cf253ebc0ef1_one_application_service_description', t_cf253ebc0ef1_one_application_service_description_exe, suite: 'unit', args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

# Case 0c05789bdac4: the absolute URL of the Session Description as the sessionDescriptionLocator and as the Content-Location of its body part, see the test's own file comment
t_0c05789bdac4_absolute_session_description_locator_exe = executable('test_0c05789bdac4_absolute_session_description_locator',
    'test_0c05789bdac4_absolute_session_description_locator.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_0c05789bdac4_absolute_session_description_locator', t_0c05789bdac4_absolute_session_description_locator_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

t_0c05789bdac4_absolute_session_description_locator_daemon_exe = executable('test_0c05789bdac4_absolute_session_description_locator_at_daemon',
    'test_0c05789bdac4_absolute_session_description_locator_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_0c05789bdac4_absolute_session_description_locator_at_daemon', t_0c05789bdac4_absolute_session_description_locator_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')

# Case 7bfb92f39cec: nrParameters of the announcement of a Broadcast Distribution Session, and the refusal of a Broadcast session that has no frequency to announce, see the test's own file comment
t_7bfb92f39cec_nr_parameters_of_a_broadcast_session_exe = executable('test_7bfb92f39cec_nr_parameters_of_a_broadcast_session',
    'test_7bfb92f39cec_nr_parameters_of_a_broadcast_session.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_7bfb92f39cec_nr_parameters_of_a_broadcast_session', t_7bfb92f39cec_nr_parameters_of_a_broadcast_session_exe, suite: 'unit', args: ['-c'] + files('test_mbsmf_tmgi.yaml'), timeout: 60, protocol: 'exitcode')

t_7bfb92f39cec_nr_parameters_daemon_exe = executable('test_7bfb92f39cec_nr_parameters_at_daemon',
    'test_7bfb92f39cec_nr_parameters_at_daemon.cc',
    dependencies : [dependency('libcurl'), dependency('libnghttp2')],
    install : false)
test('test_7bfb92f39cec_nr_parameters_at_daemon', t_7bfb92f39cec_nr_parameters_daemon_exe, args : [mbsfd_exe], suite: 'unit', timeout: 300, protocol: 'exitcode')
