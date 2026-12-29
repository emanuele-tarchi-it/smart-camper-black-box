#!/usr/bin/env python3
"""Crea annunci Victron Instant Readout INVENTATI per i test.

Scritto a parte dal decoder C++ e cifrato con OpenSSL: se i due concordano,
hanno letto allo stesso modo il documento Victron. Non prova nulla su un
dispositivo reale. Uso: make_vectors.py > test/test_victron/vectors.h
Con --lines scrive chiave finta e tre annunci, da passare a decode_advert.
"""
import subprocess
import sys

# Chiavi finte, riconoscibili a occhio. Mai metterne una vera qui.
KEY = "00112233445566778899aabbccddeeff"

BATTERY = [("ttg", 32, 16), ("voltage", 48, 16), ("alarm", 64, 16), ("aux", 80, 16), ("aux_mode", 96, 2),
           ("current", 98, 22), ("consumed", 120, 20), ("soc", 140, 10)]
DCDC = [("state", 32, 8), ("error", 40, 8), ("input", 48, 16), ("output", 64, 16), ("off_reason", 80, 32)]
SOLAR = [("state", 32, 8), ("error", 40, 8), ("voltage", 48, 16), ("current", 64, 16), ("yield", 80, 16),
         ("pv", 96, 16), ("load", 112, 9)]
AC = [("state", 32, 8), ("error", 40, 8), ("v1", 48, 13), ("i1", 61, 11), ("v2", 72, 13), ("i2", 85, 11),
      ("v3", 96, 13), ("i3", 109, 11), ("temperature", 120, 7), ("ac", 127, 9)]


def keystream(counter):
    block = counter.to_bytes(2, "little") + bytes(14)
    return subprocess.run(["openssl", "enc", "-aes-128-ecb", "-nopad", "-K", KEY], input=block,
                          capture_output=True, check=True).stdout


def advertisement(product, record, fields, size, counter, **values):
    bits = (1 << (size * 8)) - 1  # i bit non usati valgono 1, come dice il documento
    for name, start, count in fields:
        mask = (1 << count) - 1
        bits &= ~(mask << (start - 32))
        bits |= (values.pop(name) & mask) << (start - 32)
    assert not values, values
    plain = bits.to_bytes(size, "little")
    encrypted = bytes(a ^ b for a, b in zip(plain, keystream(counter)))
    head = bytes.fromhex("e102" "1000") + product.to_bytes(2, "little") + bytes([record])
    return head + counter.to_bytes(2, "little") + bytes.fromhex(KEY[:2]) + encrypted


SHUNT, ORION, MPPT, IP22 = 0xA389, 0xA3C8, 0xA057, 0xA330
NONE = dict(ttg=0xFFFF, alarm=0, aux=0, aux_mode=3)
VECTORS = {
    # 13,28 V, -12,345 A, SOC 87,0 %, consumati 41,6 Ah, 22 h 33 min
    "kShuntDischarge": advertisement(SHUNT, 2, BATTERY, 15, 0x1234, ttg=1353, voltage=1328, alarm=0, aux=0,
                                     aux_mode=3, current=-12345, consumed=416, soc=870),
    "kShuntCharge": advertisement(SHUNT, 2, BATTERY, 15, 0x1235, **{**NONE, "aux": 1262, "aux_mode": 0},
                                  voltage=1385, current=28750, consumed=400, soc=875),
    # allarme tensione e carica basse, temperatura 21,50 gradi
    "kShuntAlarm": advertisement(SHUNT, 2, BATTERY, 15, 0xFFFF, ttg=10, voltage=1105, alarm=5, aux=29465, aux_mode=2,
                                 current=-1, consumed=3000, soc=62),
    "kShuntMidpoint": advertisement(SHUNT, 2, BATTERY, 15, 0, **{**NONE, "aux": 1311, "aux_mode": 1}, voltage=2624,
                                    current=0, consumed=0, soc=1000),
    "kShuntUnavailable": advertisement(SHUNT, 2, BATTERY, 15, 7, **NONE, voltage=0x7FFF, current=0x3FFFFF,
                                       consumed=0xFFFFF, soc=0x3FF),
    # in carica: ingresso 14,12 V, uscita 13,95 V
    "kOrionBulk": advertisement(ORION, 4, DCDC, 10, 0x0201, state=3, error=0, input=1412, output=1395, off_reason=0),
    # motore spento: uscita non misurata
    "kOrionOff": advertisement(ORION, 4, DCDC, 10, 0x0202, state=0, error=0, input=1274, output=0x7FFF,
                               off_reason=0x81),
    "kOrionError": advertisement(ORION, 4, DCDC, 10, 0x0203, state=2, error=17, input=1380, output=1340, off_reason=0),
    "kOrionNewState": advertisement(ORION, 4, DCDC, 10, 0x0204, state=100, error=0xFF, input=0xFFFF, output=1340,
                                    off_reason=0x80000000),
    # 13,60 V, 8,4 A, 1,23 kWh oggi, 118 W, carichi 2,5 A
    "kSolar": advertisement(MPPT, 1, SOLAR, 12, 0x0301, state=4, error=0, voltage=1360, current=84, load=25,
                            pv=118, **{"yield": 123}),
    "kSolarNight": advertisement(MPPT, 1, SOLAR, 12, 0x0302, state=0, error=0, voltage=1310, current=-6, load=0x1FF,
                                 pv=0, **{"yield": 0}),
    "kAcCharger": advertisement(IP22, 8, AC, 13, 0x0401, state=5, error=0, v1=1350, i1=31, v2=0x1FFF, i2=0x7FF,
                                v3=0x1FFF, i3=0x7FF, temperature=61, ac=0x1FF),
}

if "--lines" in sys.argv:
    print(KEY)
    for number in range(3):
        print(advertisement(ORION, 4, DCDC, 10, number, state=3, error=0, input=1412, output=1395, off_reason=0).hex())
    sys.exit()

print("// GENERATO da tools/make_vectors.py. Dati e chiave INVENTATI, nessun dispositivo reale.")
print("#pragma once\n#include <stdint.h>\n")
print(f'static const char kKey[] = "{KEY}";')
for vector_name, data in VECTORS.items():
    rows = [", ".join(f"0x{b:02x}" for b in data[i:i + 16]) for i in range(0, len(data), 16)]
    print(f"static const uint8_t {vector_name}[] = {{\n    " + ",\n    ".join(rows) + "};")
