# License: 5G-MAG Public License (v1.0)
# Copyright: (C) 2026 British Broadcasting Corporation
#
# For full license terms please see the LICENSE file distributed with this
# program. If this file is missing then the license can be retrieved from
# https://drive.google.com/file/d/1cinCiA778IErENZ3JN52VFW-1ffHpx7Z/view

# The MBS Security Function (MBSSF), a module of the MBSF: the key management and the key request endpoint of TS 26.502 clause 4.3.4A.
# The library has no dependency on Open5GS, so that its tests link nothing but OpenSSL.

openssl_dep = dependency('openssl', required: true)
threads_dep = dependency('threads', required: true)
microhttpd_dep = dependency('libmicrohttpd', version: '>=1.0.0', required: true)
gnutls_dep = dependency('gnutls', version: '>=3.0.0', required: true)
curl_dep = dependency('libcurl', required: true)

libmbssf_sources = files('''
    Akma.cc
    Akma.hh
    CredentialCache.hh
    Crypto.cc
    Crypto.hh
    Digest.cc
    Digest.hh
    Gba.cc
    Gba.hh
    Json.cc
    Json.hh
    KeyManagementXml.cc
    KeyManagementXml.hh
    KeyStore.cc
    KeyStore.hh
    HttpServer.cc
    HttpServer.hh
    Mbssf.cc
    Mbssf.hh
    Mikey.cc
    Mikey.hh
    MikeyDistributor.cc
    MikeyDistributor.hh
    Runtime.cc
    Runtime.hh
    TimeText.hh
    Udm.cc
    Udm.hh
    Xml.cc
    Xml.hh
    common.hh
'''.split())

libmbssf_inc = include_directories('.')

libmbssf = static_library('mbssf',
    sources : libmbssf_sources,
    include_directories : [libmbssf_inc],
    dependencies : [openssl_dep, threads_dep, microhttpd_dep, gnutls_dep, curl_dep],
    install : false)

libmbssf_dep = declare_dependency(
    link_with : libmbssf,
    include_directories : [libmbssf_inc],
    dependencies : [openssl_dep, threads_dep, microhttpd_dep, gnutls_dep, curl_dep])
