#!/bin/bash
# Alat 3: libFuzzer nad cJSON_Utils 
# Prevodi biblioteku i oba harness-a, pokrece fuzzere, minimizuje nadjene greske
# i sve cuva u 03-libfuzzer/rezultati/
# Pokretanje: ./03-libfuzzer/run_fuzz.sh

set -e

# Koren repozitorijuma bez obzira odakle se skripta pokrece
KOREN="$(cd "$(dirname "$0")/.." && pwd)"
cd "$KOREN"

BUILD=build-fuzz
REZ=03-libfuzzer/rezultati
mkdir -p "$BUILD" "$REZ"

rm -f "$REZ"/patch-crash-* "$REZ"/merge-crash-*

echo "== 1. Prevodjenje biblioteke (sa brojacima za fuzzer i AddressSanitizer-om) =="
clang -g -O1 -fsanitize=fuzzer-no-link,address -c cJSON/cJSON.c       -o "$BUILD"/cJSON.o
clang -g -O1 -fsanitize=fuzzer-no-link,address -c cJSON/cJSON_Utils.c -o "$BUILD"/cJSON_Utils.o

echo "== 2. Prevodjenje harness-a =="
for h in fuzz_patch_roundtrip fuzz_merge_patch_roundtrip; do
    clang++ -g -O1 -fsanitize=fuzzer,address -I cJSON \
        03-libfuzzer/$h.cpp "$BUILD"/cJSON.o "$BUILD"/cJSON_Utils.o -o "$BUILD"/$h
done


pokreni() {
    local h=$1 ime=$2 vreme=$3
    echo "== Fuzzer $h (najvise $vreme s) =="

    rm -rf "$BUILD"/korpus-$ime
    cp -r 03-libfuzzer/seed "$BUILD"/korpus-$ime

    ./"$BUILD"/$h "$BUILD"/korpus-$ime -seed=1 -max_total_time=$vreme \
        -artifact_prefix="$REZ"/$ime- > "$REZ"/$h.log 2>&1 || true

    local nalaz
    nalaz=$(ls "$REZ"/$ime-crash-* 2>/dev/null | head -1)
    if [ -z "$nalaz" ]; then
        echo "   Nije nadjena greska."
        return
    fi
    echo "   Nadjena greska: $nalaz"
    echo "   Minimizacija..."
    ./"$BUILD"/$h -minimize_crash=1 -max_total_time=30 -seed=1 \
        -exact_artifact_path="$REZ"/$ime-minimalan.txt "$nalaz" \
        > "$REZ"/$h-minimizacija.log 2>&1 || true
}

pokreni fuzz_patch_roundtrip       patch 60
pokreni fuzz_merge_patch_roundtrip merge 120

echo
echo "== Sazetak =="
for ime in patch merge; do
    echo "--- $ime: minimalan ulaz ($(wc -c < "$REZ"/$ime-minimalan.txt) bajtova) ---"
    cat "$REZ"/$ime-minimalan.txt
    echo
done