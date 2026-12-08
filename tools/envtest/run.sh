#!/bin/sh
# Host-side check of the dynamic-environment tables: builds EnvTxt.cpp and EnvProfile.cpp against the stubs in stub/ (no Windows headers, no
# game DLLs), loads data/global/excel/Weather.txt, LevelEnv.txt, EnvLevelLight.txt and LightSources.txt, then the compiled-in defaults,
# and fails if the two differ.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
OUT=$(mktemp -d)
cp "$ROOT"/EnvTxt.cpp "$ROOT"/EnvProfile.cpp "$ROOT"/EnvTxt.h "$ROOT"/EnvProfile.h "$ROOT"/EnvDefaults.inc "$HERE"/stub/* "$OUT"/
${CXX:-g++} -std=c++20 -I"$OUT" -o "$OUT/envtest" "$HERE/envtest.cpp" "$OUT/EnvTxt.cpp" "$OUT/EnvProfile.cpp"
"$OUT/envtest" "$ROOT/data/global/excel" > "$OUT/out.txt"
cat "$OUT/out.txt"
sed -n '/from files/,/compiled-in/p' "$OUT/out.txt" | sed '1d;$d' > "$OUT/a.txt"
sed -n '/compiled-in/,$p' "$OUT/out.txt" | sed '1d' > "$OUT/b.txt"
diff "$OUT/a.txt" "$OUT/b.txt" && echo "OK: the tables in data/ and the compiled-in defaults agree"
