#!/bin/bash
# Skripta za reprodukciju alata 4: ASan + UBSan (sanitizeri)
# Pokretanje (iz bilo kog foldera):  ./04-sanitizers/run_sanitizers.sh
#
# Sta radi:
#   1) postojeci testovi cJSON-a sa opcijom autora ENABLE_SANITIZERS
#      (pokazuje da ta opcija tiho izostavlja ASan - ostaje samo UBSan)
#   2) postojeci testovi cJSON-a sa ispravno ukljucenim ASan + UBSan
#   3) moji testovi (bez laznog malloc-a)
#   4) moji testovi sa laznim malloc-om + sazetak po vrstama gresaka i linijama
# Svi rezultati se upisuju u folder 04-sanitizers/rezultati/
# Potrebno: clang i clang++ (sa sanitizer bibliotekama), cmake, libgtest-dev

set -e   # prekini skriptu ako neka komanda ne uspe

# Pronadji koren repozitorijuma i predji u njega
KOREN="$(cd "$(dirname "$0")/.." && pwd)"
cd "$KOREN"

REZULTATI="04-sanitizers/rezultati"
mkdir -p "$REZULTATI"

# clang, jer cJSON u svom spisku koristi i opcije koje ima samo clang (npr. -fsanitize=integer)
export CC=clang
export CXX=clang++

# Opcije sanitizera: SANC za C kod (cJSON), SANX za C++ kod (moji testovi i GoogleTest, bez "integer")
SANC="-fsanitize=address,undefined,float-cast-overflow,integer -fno-sanitize-recover=all -fno-omit-frame-pointer -g"
SANX="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g"

# grep -c vraca gresku kad ne nadje nista, a set -e bi tada prekinuo skriptu; ovako vraca 0
broj() { grep -c -E "$1" "$2" || true; }

echo "=== 1) Postojeci testovi, opcija autora ENABLE_SANITIZERS ==="
rm -rf build-san-opcija
cmake -S cJSON -B build-san-opcija -DENABLE_CJSON_UTILS=On -DENABLE_SANITIZERS=On \
      -DCMAKE_BUILD_TYPE=Debug > "$REZULTATI/opcija_cmake.log" 2>&1
cmake --build build-san-opcija > "$REZULTATI/opcija_build.log" 2>&1
ctest --test-dir build-san-opcija > "$REZULTATI/opcija_ctest.log" 2>&1 || true
# koliko ASan i UBSan funkcija biblioteka poziva (0 za ASan = ASan nije ugradjen)
{ echo "ASan simboli:";  nm -D build-san-opcija/libcjson.so | broj __asan -
  echo "UBSan simboli:"; nm -D build-san-opcija/libcjson.so | broj __ubsan -; } \
  > "$REZULTATI/opcija_provera_simbola.txt"
grep "FLAG_SUPPORTED_f.*sanit.* - " "$REZULTATI/opcija_cmake.log"
grep "tests passed" "$REZULTATI/opcija_ctest.log"
cat "$REZULTATI/opcija_provera_simbola.txt"

echo "=== 2) Postojeci testovi, ispravno ukljucen ASan + UBSan ==="
rm -rf build-san
# opcije se dodaju i pri prevodjenju (C_FLAGS) i pri povezivanju (LINKER_FLAGS) - to je falilo opciji autora
cmake -S cJSON -B build-san -DENABLE_CJSON_UTILS=On -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_C_FLAGS="$SANC" -DCMAKE_EXE_LINKER_FLAGS="$SANC" -DCMAKE_SHARED_LINKER_FLAGS="$SANC" \
      > "$REZULTATI/postojeci_cmake.log" 2>&1
cmake --build build-san > "$REZULTATI/postojeci_build.log" 2>&1
ctest --test-dir build-san > "$REZULTATI/postojeci_ctest.log" 2>&1 || true
{ echo "ASan simboli:";  nm -D build-san/libcjson.so | broj __asan -
  echo "UBSan simboli:"; nm -D build-san/libcjson.so | broj __ubsan -; } \
  > "$REZULTATI/postojeci_provera_simbola.txt"
grep "tests passed" "$REZULTATI/postojeci_ctest.log"
cat "$REZULTATI/postojeci_provera_simbola.txt"

echo "=== 3) Moji testovi (bez laznog malloc-a) ==="
rm -rf build-tests-san
cmake -S 01-unit-tests -B build-tests-san -DCMAKE_BUILD_TYPE=Debug \
      -DCMAKE_C_FLAGS="$SANC" -DCMAKE_CXX_FLAGS="$SANX" -DCMAKE_EXE_LINKER_FLAGS="$SANX" \
      > "$REZULTATI/moji_cmake.log" 2>&1
cmake --build build-tests-san > "$REZULTATI/moji_build.log" 2>&1
# 8 testova namerno pada (bagovi 1 i 2), pa "|| true" sprecava da skripta stane
./build-tests-san/unit_tests --gtest_filter='-MallocOtkaz.*' > "$REZULTATI/moji_testovi.log" 2>&1 || true
grep -E "PASSED|FAILED TESTS" "$REZULTATI/moji_testovi.log"
echo "Prijava sanitizera: $(broj 'ERROR: (Address|Leak)Sanitizer|runtime error' "$REZULTATI/moji_testovi.log")"

echo "=== 4) Moji testovi sa laznim malloc-om ==="
L="$REZULTATI/malloc_otkaz.log"
./build-tests-san/unit_tests --gtest_filter='MallocOtkaz.*' > "$L" 2>&1 || true
# Napomena: ASan sam uhvati pad (SEGV) i zavrsi program kodom 1, pa ga test oznacava kao "curi";
# prava vrsta greske se cita iz izvestaja sanitizera ispod.
{ echo "ASan SEGV (upis na NULL):";       broj "ERROR: AddressSanitizer: SEGV" "$L"
  echo "UBSan (nedefinisano ponasanje):"; broj "runtime error" "$L"
  echo "LeakSanitizer (curenje):";        broj "ERROR: LeakSanitizer" "$L"
  echo "ASan SEGV - prvo mesto u cJSON-u:"
  awk '/ERROR: AddressSanitizer: SEGV/{f=1;next} f && /cJSON_Utils\.c|cJSON\.c/{sub(/.*\/cJSON\//,""); print; f=0}' "$L" | sort | uniq -c
  echo "UBSan:"
  grep "runtime error" "$L" | sed 's#.*/cJSON/##' || true; } > "$REZULTATI/malloc_otkaz_sazetak.txt"
cat "$REZULTATI/malloc_otkaz_sazetak.txt"

echo "=== Gotovo. Rezultati su u $REZULTATI/ ==="
