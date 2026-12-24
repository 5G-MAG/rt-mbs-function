# License: 5G-MAG Public License (v1.0)
# Copyright: (C) 2026 5G-MAG Association
#
# Independent construction of the MRK of TS 33.246 annex F from the generic key derivation function of TS 33.220 annex B.2, with hmac and hashlib only.
# It shares no code with the MBSSF module: tests/test_6ab7ab06af8e_gba_credentials.cc compares the module with what this script prints.
# Usage: python3 gba_known_answers.py   (prints the name and the hexadecimal octets of each vector)
import hashlib, hmac

def kdf(key, fc, params):
    # S = FC || P0 || L0 || P1 || L1 ..., each Li two octets long (TS 33.220 annex B.2.0), derived key = HMAC-SHA-256(Key, S)
    s = bytes([fc])
    for p in params:
        s += p + len(p).to_bytes(2, "big")
    return hmac.new(key, s, hashlib.sha256).digest()

def mrk(naf_key):
    return kdf(naf_key, 0x01, [b"mbms-mrk"])

keys = {
    "ks_naf_a": bytes(range(32)),
    "ks_naf_b": bytes([0xA5] * 32),
    "ks_naf_c": bytes.fromhex("00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210"),
}
for name, key in keys.items():
    print("naf_key", name, key.hex())
    print("mrk", name, mrk(key).hex())
print("string_s", (bytes([1]) + b"mbms-mrk" + (8).to_bytes(2, "big")).hex())
