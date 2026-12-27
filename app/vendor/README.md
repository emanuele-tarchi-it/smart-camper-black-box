# Librerie incluse

Copiate senza modifiche dai pacchetti npm, dopo averne controllato l'impronta `sha512` pubblicata. Entrambe le licenze sono
compatibili con la GPL-3.0-or-later. `tools/build_app.py` rifiuta file diversi.

| File | Pacchetto | Licenza | Sorgenti |
|---|---|---|---|
| `libsodium-sumo.js` | libsodium-sumo 0.9.0, libsodium 1.0.23 | ISC | https://github.com/jedisct1/libsodium.js |
| `libsodium-wrappers-sumo.js` | libsodium-wrappers-sumo 0.9.0 | ISC | https://github.com/jedisct1/libsodium.js |
| `jsQR.js` | jsQR 1.4.0, © Cozmo | Apache-2.0 | https://github.com/cozmo/jsQR |

Serve la variante "sumo" perché l'altra non espone SHA-256, usato dal controllo del codice di recupero.
L'elenco delle parole è quello italiano di [BIP-39](https://github.com/bitcoin/bips/blob/master/bip-0039/italian.txt), da `lib/vault/WordList.cpp`.
