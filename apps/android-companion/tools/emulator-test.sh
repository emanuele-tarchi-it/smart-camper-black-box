#!/usr/bin/env bash
# Installa l'APK su un emulatore gia' acceso, lo prova e raccoglie le schermate.
# Uso: emulator-test.sh <cartella con i due APK>
set -euo pipefail
app=it.scbb.companion.debug
shots="${RUNNER_TEMP:-/tmp}/shots"
mkdir -p "$shots"
adb install -g "$1/scbb-companion-debug.apk"
adb install -g "$1"/*androidTest*.apk
# "Quickstep isn't responding" dell'emulatore coprirebbe l'app. Un arresto dell'app fa comunque fallire la prova.
adb shell settings put global hide_error_dialogs 1
adb shell am force-stop com.android.launcher3 || true # chiude il messaggio, se c'e' gia'
adb logcat -G 4M && adb logcat -c
adb shell am instrument -w $app.test/androidx.test.runner.AndroidJUnitRunner | tee "$shots/risultato.txt"
adb exec-out run-as $app tar cf - -C files shots | tar xf - -C "$shots" --strip-components=1 || true
adb logcat -d -v raw -s System.out:I AndroidRuntime:E > "$shots/logcat.txt"
# I testi delle schermate, con le posizioni, restano visibili nella pagina della CI.
awk '/^SCHERMATA /{t=$0; next} /^FINE/{print "::notice title=" t "::" b; t=""; b=""; next} t{b=b $0 "%0A"}' "$shots/logcat.txt"
grep "^FOTOCAMERA" "$shots/logcat.txt" | sed 's/^/::notice::/' || true
if ! grep -q "^OK (" "$shots/risultato.txt"; then
  { grep -vE "^\s+at (java|android|androidx|org.junit|kotlin)" "$shots/risultato.txt"; grep -A8 "FATAL" "$shots/logcat.txt" || true; } |
    head -c 3500 | awk '{b=b $0 "%0A"} END{print "::error title=emulatore::" b}'
  exit 1
fi
# Le correzioni scritte dal telefono si riaprono con un'altra implementazione.
grep -m1 "^CORREZIONI " "$shots/logcat.txt" | sed 's/^CORREZIONI //' | tr '|' '\n' | sed '/^$/d' > "$shots/dal-telefono.txt"
