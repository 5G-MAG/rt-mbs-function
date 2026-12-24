# License: 5G-MAG Public License (v1.0)
# Copyright: (C) 2026 5G-MAG Association
#
# Independent construction of the MRK of an AKMA run: the derivation of TS 33.246 annex F with KAF in the place of Ks_NAF of a GBA_ME run (TS 33.501 clause W.4.1.3),
# from the generic key derivation function of TS 33.220 annex B.2, with hmac and hashlib only. It shares no code with the MBSSF module:
# tests/test_6ab7ab06af8e_akma_credentials.cc compares the module with what this script prints.
# Usage: python3 akma_known_answers.py   (prints the name and the hexadecimal octets of each vector)
import hashlib, hmac

def kdf(key, fc, params):
    # S = FC || P0 || L0, each Li two octets long (TS 33.220 annex B.2.0), derived key = HMAC-SHA-256(Key, S)
    s = bytes([fc])
    for p in params:
        s += p + len(p).to_bytes(2, "big")
    return hmac.new(key, s, hashlib.sha256).digest()

def mrk_from_kaf(kaf):
    return kdf(kaf, 0x01, [b"mbms-mrk"])

keys = {
    "kaf_a": bytes(range(32, 64)),
    "kaf_b": bytes([0x3c] * 32),
}
for name, key in keys.items():
    print("kaf", name, key.hex())
    print("mrk", name, mrk_from_kaf(key).hex())
import base64
print("kaf_b_base64", base64.b64encode(keys["kaf_b"]).decode())
