#!/bin/bash
# Skripta za reprodukciju alata 1: jedinicni testovi (GoogleTest) + pokrivenost koda (lcov)
# Pokretanje (iz bilo kog foldera):  ./01-unit-tests/run_tests.sh
#
# Sta radi:
#   1) prevede i pokrene moje testove, sacuva rezultate (txt + xml)
#   2) izmeri polaznu pokrivenost (samo postojeci testovi cJSON-a)
#   3) izmeri pokrivenost mojih testova i ukupnu (postojeci + moji)
# Svi rezultati se upisuju u folder 01-unit-tests/
 
set -e   # prekini skriptu ako neka komanda ne uspe 
 
# Pronadji koren repozitorijuma i predji u njega
KOREN="$(cd "$(dirname "$0")/.." && pwd)"
cd "$KOREN"
 
TESTOVI="01-unit-tests"
REZULTATI="$TESTOVI/rezultati"
LCOV_OPCIJE="--rc branch_coverage=1"
mkdir -p "$REZULTATI"
 
echo "=== 1) Moji testovi ==="
cmake -S "$TESTOVI" -B build-tests > /dev/null
cmake --build build-tests > /dev/null
# Neki testovi namerno padaju pa "|| true" sprecava da skripta stane
./build-tests/unit_tests > "$REZULTATI/unit_tests_output.txt" 2>&1 || true
./build-tests/unit_tests --gtest_output=xml:"$REZULTATI/unit_tests_report.xml" > /dev/null 2>&1 || true
grep -E "PASSED|FAILED TESTS" "$REZULTATI/unit_tests_output.txt"
 
echo "=== 2) Polazna pokrivenost (postojeci testovi cJSON-a) ==="
rm -rf build-coverage
cmake -S cJSON -B build-coverage -DENABLE_CJSON_UTILS=On -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_C_FLAGS="--coverage" > /dev/null
cmake --build build-coverage > /dev/null
ctest --test-dir build-coverage > /dev/null
lcov --capture --directory build-coverage $LCOV_OPCIJE \
     --output-file build-coverage/baseline.info > /dev/null 2>&1
lcov --extract build-coverage/baseline.info '*/cJSON/cJSON.c' '*/cJSON/cJSON_Utils.c' $LCOV_OPCIJE \
     --output-file build-coverage/baseline-filtered.info > /dev/null 2>&1
rm -rf "$TESTOVI/coverage-baseline"
genhtml build-coverage/baseline-filtered.info --branch-coverage \
        --output-directory "$TESTOVI/coverage-baseline" > /dev/null 2>&1
lcov --summary build-coverage/baseline-filtered.info $LCOV_OPCIJE > "$REZULTATI/pokrivenost_pre.txt" 2>&1
 
echo "=== 3) Pokrivenost mojih testova i ukupna ==="
rm -rf build-tests-coverage
cmake -S "$TESTOVI" -B build-tests-coverage -DCOVERAGE=ON > /dev/null
cmake --build build-tests-coverage > /dev/null
./build-tests-coverage/unit_tests > /dev/null 2>&1 || true
# --ignore-errors mismatch: GoogleTest makroi u test fajlovima zbune lcov; test fajlove ionako izbacujemo
lcov --capture --directory build-tests-coverage $LCOV_OPCIJE --ignore-errors mismatch \
     --output-file build-tests-coverage/moji.info > /dev/null 2>&1
lcov --extract build-tests-coverage/moji.info '*/cJSON/cJSON.c' '*/cJSON/cJSON_Utils.c' $LCOV_OPCIJE \
     --output-file build-tests-coverage/moji-filtered.info > /dev/null 2>&1
lcov -a build-coverage/baseline-filtered.info -a build-tests-coverage/moji-filtered.info $LCOV_OPCIJE \
     --output-file build-tests-coverage/zajedno.info > /dev/null 2>&1
rm -rf "$TESTOVI/coverage-moji-testovi" "$TESTOVI/coverage-ukupno"
genhtml build-tests-coverage/moji-filtered.info --branch-coverage \
        --output-directory "$TESTOVI/coverage-moji-testovi" > /dev/null 2>&1
genhtml build-tests-coverage/zajedno.info --branch-coverage \
        --output-directory "$TESTOVI/coverage-ukupno" > /dev/null 2>&1
lcov --summary build-tests-coverage/moji-filtered.info $LCOV_OPCIJE > "$REZULTATI/pokrivenost_moji_testovi.txt" 2>&1
lcov --summary build-tests-coverage/zajedno.info $LCOV_OPCIJE > "$REZULTATI/pokrivenost_ukupno.txt" 2>&1
 
echo "=== Gotovo. Pokrivenost: ==="
for f in pre moji_testovi ukupno; do
    echo "--- $f ---"
    grep -E "lines|branches|functions" "$REZULTATI/pokrivenost_$f.txt"
done