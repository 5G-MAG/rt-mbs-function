# License: 5G-MAG Public License (v1.0)
# Copyright: (C) 2026 5G-MAG Association
#
# Independent construction of the MIKEY messages of TS 33.246 clause 6.4 from RFC 3830 and RFC 4563, with hashlib, hmac and the openssl tool.
# It shares no code with the MBSSF module: tests/test_12c76a2b22c6_1d458929b4da_mikey_messages.cc compares the module with what this script prints.
# Usage: python3 mikey_known_answers.py   (prints the name and the hexadecimal octets of each vector; needs the openssl command line tool)
import hashlib, hmac, struct, subprocess, sys

def hm(key, data): return hmac.new(key, data, hashlib.sha1).digest()

def P(s, label, m):
    out = b""; a = label
    for i in range(m):
        a = hm(s, a)
        out += hm(s, a + label)
    return out

def PRF(inkey, label, outbits):
    n = -(-len(inkey) // 32) or 1
    m = -(-outbits // 160)
    acc = bytes(20 * m)
    for i in range(n):
        blk = inkey[i * 32:(i + 1) * 32]
        acc = bytes(x ^ y for x, y in zip(acc, P(blk, label, m)))
    return acc[:outbits // 8]

def keys(psk, csb, rand):
    lab = lambda c: bytes.fromhex(c) + b"\xff" + struct.pack(">I", csb) + rand
    return PRF(psk, lab("150533E1"), 128), PRF(psk, lab("2D22AC75"), 160), PRF(psk, lab("29B88916"), 112)

def ctr(key, iv, data):
    r = subprocess.run(["openssl", "enc", "-aes-128-ctr", "-K", key.hex(), "-iv", iv.hex()], input=data, capture_output=True, check=True)
    return r.stdout

def iv_of(salt, csb, ts):
    mask = b"\x00\x00" + struct.pack(">I", csb) + struct.pack(">Q", ts)
    return bytes(a ^ b for a, b in zip(salt, mask)) + b"\x00\x00"

def hdr(dtype, nxt, v, csb, ncs, mtype, info=b""):
    return struct.pack(">BBBBIBB", 1, dtype, nxt, 0x80 if v else 0, csb, ncs, mtype) + info

def ext(domain, msk=None, mtk=None):
    sub = bytes([0, 3]) + domain
    if msk: sub += bytes([1, 4]) + msk
    if mtk is not None: sub += bytes([2, 2]) + struct.pack(">H", mtk)
    return bytes([3]) + struct.pack(">H", len(sub)) + sub

def ts(counter): return bytes([2]) + struct.pack(">I", counter)
def rnd(r): return bytes([len(r)]) + r
def idp(s): return bytes([0]) + struct.pack(">H", len(s)) + s.encode()
def sp(no, params):
    body = b"".join(bytes([t, len(v)]) + v for t, v in params)
    return bytes([no, 0]) + struct.pack(">H", len(body)) + body

def chain(first_type, payloads):
    # payloads: list of (type, body); returns bytes with next-payload octets, the last of them zero
    out = b""
    for i, (t, body) in enumerate(payloads):
        nxt = payloads[i + 1][0] if i + 1 < len(payloads) else 0
        out += bytes([nxt]) + body
    return out

def kemac(enc, body_mac_alg=1):
    return bytes([1]) + struct.pack(">H", len(enc)) + enc + bytes([body_mac_alg])

def message(dtype, v, csb, ncs, mtype, info, payloads, psk, rand, counter, keydata):
    ek, ak, sk = keys(psk, csb, rand)
    enc = ctr(ek, iv_of(sk, csb, counter), keydata) if keydata else b""
    payloads = payloads + [(1, kemac(enc))]
    body = chain(payloads[0][0], payloads)
    msg = hdr(dtype, payloads[0][0], v, csb, ncs, mtype, info) + body
    return msg + hm(ak, msg)

EXT, T, R, ID, SP, V = 21, 5, 11, 6, 10, 9
muk = bytes(range(0x40, 0x60))              # 256 bit Ks_NAF
csb = 0x01020304; counter = 5
rand = bytes(range(0xa0, 0xb0)); msk = bytes(range(0x10, 0x20)); mtk = bytes(range(0x30, 0x40)); salt = bytes(range(0x50, 0x5e))
domain = bytes([0x00, 0xf1, 0x10]); mskid = struct.pack(">HH", 0x1234, 7)
idi = "bmsc.example.org"; idr = "btid-1234@bsf.example.org"
policy = sp(0, [(0, b"\x01"), (1, b"\x10"), (2, b"\x03"), (3, b"\x14"), (4, b"\x0e"), (5, b"\x00"), (6, b"\x00"), (7, b"\x01"), (8, b"\x01"), (10, b"\x01"), (13, b"\x00\x01")])
interval = bytes([2]) + struct.pack(">H", 0) + bytes([2]) + struct.pack(">H", 0xfffe)
msk_kd = bytes([0, 0x22]) + struct.pack(">H", 16) + msk + interval       # next=last, TEK(2) KV interval(2)
common = [(EXT, ext(domain, mskid)), (T, ts(counter)), (R, rnd(rand)), (ID, idp(idi)), (ID, idp(idr))]

out = {}
out["msk_streaming"] = message(0, True, csb, 1, 0, bytes([0]) + struct.pack(">II", 0x11223344, 0), common + [(SP, policy)], muk, rand, counter, msk_kd)
out["msk_download"] = message(0, False, csb, 0, 1, b"", common, muk, rand, counter, msk_kd)
pull_id = struct.pack(">HH", 0x1234, 0)
pull = [(EXT, ext(domain, pull_id)), (T, ts(counter)), (R, rnd(rand)), (ID, idp(idi)), (ID, idp(idr))]
out["pull"] = message(0, False, csb, 0, 1, b"", pull, muk, rand, counter, b"")

mtk_csb = 0x0a0b0c0d; mtk_counter = 3
mtk_streaming_kd = bytes([0, 0x30]) + struct.pack(">H", 16) + mtk + struct.pack(">H", 14) + salt
mtk_download_kd = bytes([0, 0x00]) + struct.pack(">H", 16) + mtk
mtk_common = [(EXT, ext(domain, mskid, 9)), (T, ts(mtk_counter))]
out["mtk_streaming"] = message(0, False, mtk_csb, 0, 1, b"", mtk_common, msk, rand, mtk_counter, mtk_streaming_kd)
out["mtk_download"] = message(0, False, mtk_csb, 0, 1, b"", mtk_common, msk, rand, mtk_counter, mtk_download_kd)

# verification message of the UE: HDR, T, IDr, V; the MAC over the message, IDi, IDr and the timestamp value
ek, ak, sk = keys(muk, csb, rand)
vbody = hdr(1, T, False, csb, 0, 1) + bytes([ID]) + ts(counter) + bytes([V]) + idp(idr) + bytes([0, 1])
out["verification"] = vbody + hm(ak, vbody + idi.encode() + idr.encode() + struct.pack(">I", counter))

# the PRF on its own with a key of 40 octets, two blocks of 256 bits, and 32 octets of output (m = 2)
out["prf_40"] = PRF(bytes(range(40)), b"label-of-the-prf", 256)
out["keys_muk"] = b"".join(keys(muk, csb, rand))
for k, v in out.items(): print(k, v.hex())
