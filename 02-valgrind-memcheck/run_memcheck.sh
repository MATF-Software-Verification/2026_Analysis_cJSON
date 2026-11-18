#!/bin/bash
# Ovo je skripta za reprodukciju alata 2: Valgrind memcheck
# Pokretanje (iz bilo kog foldera):  ./02-valgrind-memcheck/run_memcheck.sh
#
# Sta radi:
#   1) pokrene psotojece testove cJSON-a pod Valgrind-om (opcija ENABLE_VALGRIND)
#   2) pokrene moje testove pod Valgrind-om (bez testova sa laznim malloc-om)
#   3) pokrene moje testove sa laznim malloc-om pod Valgrind-om
#   4) napravi kratak sazetak
# Rezultati se upisuju u folder 02-valgrind-memcheck/rezultati/

set -e

KOREN="$(cd "$(dirname "$0")/.." && pwd)"
cd "$KOREN"

REZULTATI="02-valgrind-memcheck/rezultati"
mkdir -p "$REZULTATI"

# Debug build (-g) da bi nam Valgrind tada u izvestaju navodio tacne fajlove i linije koda
echo "=== 1) Postojeci testovi cJSON-a pod Valgrind-om ==="
cmake -S cJSON -B build-valgrind -DENABLE_CJSON_UTILS=On -DCMAKE_BUILD_TYPE=Debug -DENABLE_VALGRIND=On > /dev/null
cmake --build build-valgrind > /dev/null
ctest --test-dir build-valgrind -V > "$REZULTATI/postojeci_testovi.log" 2>&1 || true
grep -E "tests passed" "$REZULTATI/postojeci_testovi.log"

echo "=== 2) Moji testovi pod Valgrind-om (bez MallocOtkaz) ==="
cmake -S 01-unit-tests -B build-tests-valgrind -DCMAKE_BUILD_TYPE=Debug > /dev/null
cmake --build build-tests-valgrind > /dev/null
# Neki testovi namerno padaju pa "|| true" sprecava da skripta stane
valgrind --leak-check=full \
    ./build-tests-valgrind/unit_tests --gtest_filter='-MallocOtkaz.*' \
    > "$REZULTATI/moji_testovi.log" 2>&1 || true

echo "=== 3) Testovi sa laznim malloc-om pod Valgrind-om ==="
valgrind --leak-check=full \
    ./build-tests-valgrind/unit_tests --gtest_filter='MallocOtkaz.*' \
    > "$REZULTATI/malloc_otkaz.log" 2>&1 || true

echo "=== 4) Sazetak ==="
{
    echo "Valgrind memcheck - sazetak ($(date '+%Y-%m-%d'))"
    echo
    for log in postojeci_testovi moji_testovi malloc_otkaz; do
        f="$REZULTATI/$log.log"
        echo "--- $log ---"
        echo "procesa pod Valgrind-om:            $(grep -c 'ERROR SUMMARY' "$f")"
        echo "procesa sa memorijskim greskama:    $(grep -cE 'ERROR SUMMARY: [1-9]' "$f" || true)"
        echo "neispravnih upisa (Invalid write):  $(grep -c 'Invalid write' "$f" || true)"
        echo "padova (SIGSEGV):                   $(grep -c 'signal 11 (SIGSEGV)' "$f" || true)"
        echo "curenja (definitely lost):          $(grep -c 'definitely lost in' "$f" || true)"
        echo
    done
    echo "--- Mesta neispravnih upisa u kodu cJSON-a (malloc_otkaz) ---"
    # Za svaki pad preskoci sistemske funkcije i zapisi prvo mesto u kodu cJSON-a gde je pad nastao
    awk '/Invalid write/ {trazi=1; next}
         trazi && /cJSON(_Utils)?\.c:[0-9]+/ {match($0, /[a-z_A-Z]+ \(cJSON(_Utils)?\.c:[0-9]+\)/);
                                              print "  " substr($0, RSTART, RLENGTH); trazi=0}' \
        "$REZULTATI/malloc_otkaz.log" | sort | uniq -c
} > "$REZULTATI/sazetak.txt"
cat "$REZULTATI/sazetak.txt"