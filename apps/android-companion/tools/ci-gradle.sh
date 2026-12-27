#!/usr/bin/env bash
# Gradle, con gli errori riportati nella pagina della CI.
set -uo pipefail
cd "$(dirname "$0")/.."
./gradlew --console=plain "$@" 2>&1 | tee gradle-ci.log
code=${PIPESTATUS[0]}
if [ "$code" -ne 0 ]; then
  { grep -E "^(e|w): |FAILED$|: Error:|AssertionError" gradle-ci.log; sed -n '/What went wrong/,/^\* Try/p' gradle-ci.log; } |
    head -c 3500 | awk '{b=b $0 "%0A"} END{print "::error title=gradle::" b}'
fi
exit "$code"
