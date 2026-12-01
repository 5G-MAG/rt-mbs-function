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

# servAnnPaths(), which of the MBS-5 API and the Announcement Channel each combination of Service
# announcement modes advertises a service on, see the test's own file comment.
test_serv_ann_mode_rules_exe = executable('test_serv_ann_mode_rules', 'test_serv_ann_mode_rules.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_serv_ann_mode_rules', test_serv_ann_mode_rules_exe, suite: 'unit', timeout: 60, protocol: 'exitcode')

# The snapshot of the Service announcement paths that UserService publishes for the threads other than
# the event thread, see the test's own file comment.
test_user_service_ann_paths_exe = executable('test_user_service_ann_paths', 'test_user_service_ann_paths.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_user_service_ann_paths', test_user_service_ann_paths_exe, suite: 'unit', timeout: 120, protocol: 'exitcode')

# EventThreadCall, which the MBS-5 handler uses to read the model of MBS User Services on the event thread,
# see the test's own file comment.
test_event_thread_call_exe = executable('test_event_thread_call', 'test_event_thread_call.cc',
    include_directories : [libmbsf_libinc, libinc],
    dependencies : [libmbsf_dep],
    install : false)
test('test_event_thread_call', test_event_thread_call_exe, suite: 'unit', timeout: 120, protocol: 'exitcode')
