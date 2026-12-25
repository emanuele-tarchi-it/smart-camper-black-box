#!/usr/bin/env bash
# Installa l'APK su un emulatore gia' acceso, lo prova e raccoglie le schermate.
# Uso: emulator-test.sh <cartella con i due APK>
set -euo pipefail
app=it.scbb.mobile.debug
shots="${RUNNER_TEMP:-/tmp}/shots"
mkdir -p "$shots"
adb install -g "$1/scbb-mobile-debug.apk"
adb install -g "$1"/*androidTest*.apk
adb shell appops set $app android:mock_location allow
adb shell settings put secure location_mode 3
adb logcat -G 4M && adb logcat -c
adb shell am instrument -w $app.test/androidx.test.runner.AndroidJUnitRunner | tee "$shots/risultato.txt"
adb exec-out run-as $app tar cf - -C files shots | tar xf - -C "$shots" --strip-components=1 || true
adb logcat -d -s System.out:I AndroidRuntime:E | tail -400 | tee "$shots/logcat.txt"
grep -q "^OK (" "$shots/risultato.txt"
