#!/usr/bin/env python3
"""Passa una chiave Victron Instant Readout al M5Stack, dal cavo USB.

Uso: python tools/victron_key.py COM3        (Mac: /dev/cu.usbserial-...)
Serve pyserial. La chiave si scrive due volte e non appare; non finisce in file,
argomenti o messaggi. Va accettata prima sul M5Stack: pagina VICTRON, MENU.
"""
import getpass
import re
import sys
import time

WAIT_SECONDS = 180


def clean(text):
    """32 cifre esadecimali, ignorando spazi e trattini. None se non va bene."""
    digits = re.sub(r"[\s:-]", "", text)
    return digits if re.fullmatch(r"[0-9A-Fa-f]{32}", digits) else None


def open_port(name):
    import serial
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = name, 115200, 0.5
    port.dtr = port.rts = False  # non riavviare il M5Stack
    port.open()
    return port


def wait_for(port, pattern, seconds):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        found = re.search(pattern, port.readline().decode("utf-8", "replace"))
        if found:
            return found
    return None


def send(port, key):
    """True se il M5Stack conferma di averla salvata."""
    port.reset_input_buffer()
    port.write(b"\n" + f"VKEY {key}\n".encode())
    port.flush()
    answer = wait_for(port, r"chiave salvata|chiave non valida|chiave Victron non salvata", 5)
    return bool(answer) and answer.group(0) == "chiave salvata"


def self_test():
    fake = "00112233445566778899aabbccddeeff"
    assert clean(fake) == fake and clean(" ".join([fake[:16], fake[16:]])) == fake
    assert clean(fake[:-1]) is None and clean(fake + "0") is None and clean(fake[:-1] + "g") is None
    print("Controlli superati.")


def main():
    if sys.argv[1:] == ["--self-test"]:
        return self_test()
    if len(sys.argv) != 2 or clean(sys.argv[1]):
        sys.exit("Uso: victron_key.py PORTA. La chiave non va mai scritta nel comando.")
    port = open_port(sys.argv[1])
    print("Sul M5Stack: pagina VICTRON, MENU, scegli l'apparecchio, AVANTI.")
    ready = wait_for(port, r"ATTENDO CHIAVE (\S+)", WAIT_SECONDS)
    if not ready:
        sys.exit("Il M5Stack non ha chiesto nessuna chiave.")
    print(f"Il M5Stack aspetta la chiave di: {ready.group(1)}")
    while True:
        first = clean(getpass.getpass("Chiave, 32 cifre (non si vede): "))
        if first is None:
            print("Servono 32 cifre fra 0-9 e a-f.")
        elif first.lower() != (clean(getpass.getpass("Ancora una volta: ")) or "").lower():
            print("Le due non coincidono.")
        else:
            break
    if not send(port, first):
        sys.exit("Non confermata. Se la schermata si e' chiusa, riaprila e riprova.")
    print("Salvata. Se e' giusta, entro un minuto la pagina VICTRON mostra i valori.")


if __name__ == "__main__":
    main()
