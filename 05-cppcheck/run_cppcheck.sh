#!/bin/bash
# Skripta za reprodukciju alata 5: cppcheck (staticka analiza)
# Pokretanje (iz bilo kog foldera):  ./05-cppcheck/run_cppcheck.sh
#
# Sta radi:
#   1) pokrene cppcheck na cJSON.c i cJSON_Utils.c (svaki nalaz u jednom redu) + XML za HTML izvestaj
#   2) prebroji nalaze po nivou i po vrsti
#   3) proveri da li cppcheck prijavljuje bilo sta na linijama neproverenih malloc-ova
#      koje su nasli lazni malloc, Valgrind i sanitizeri
#   4) eksperiment: minimalan primer sa obicnim malloc-om bez provere
#   5) poredjenje sa druga dva staticka analizatora: Clang Static Analyzer i clang-tidy
#   6) napravi HTML izvestaj (otvara se sa: firefox 05-cppcheck/html/index.html)
# Rezultati se upisuju u 05-cppcheck/rezultati/ i 05-cppcheck/html/
# Potrebno: cppcheck (korisceno 2.13.0), clang i clang-tidy (korisceno 18)

set -e   # prekini skriptu ako neka komanda ne uspe

# Pronadji koren repozitorijuma i predji u njega
KOREN="$(cd "$(dirname "$0")/.." && pwd)"
cd "$KOREN"

REZULTATI="05-cppcheck/rezultati"
mkdir -p "$REZULTATI"

# zajednicke opcije: sve provere, i nesigurni nalazi, C89 kao cJSON, bez zalbi na sistemske .h fajlove
OPCIJE="--enable=all --inconclusive --std=c89 --suppress=missingIncludeSystem"
SABLON='{file}:{line}:{column}: {severity}: {message} [{id}]'

echo "=== 1) cppcheck na cJSON.c i cJSON_Utils.c ==="
cppcheck --version > "$REZULTATI/verzija.txt"
cat "$REZULTATI/verzija.txt"
# nalazi idu na izlaz za greske (2>), napredak ("Checking ...") se sakriva
cppcheck $OPCIJE --template="$SABLON" cJSON/cJSON.c cJSON/cJSON_Utils.c \
    2> "$REZULTATI/cppcheck.txt" > /dev/null
# isti nalazi u XML formatu, za HTML izvestaj
cppcheck $OPCIJE --xml --xml-version=2 cJSON/cJSON.c cJSON/cJSON_Utils.c \
    2> "$REZULTATI/cppcheck.xml" > /dev/null
echo "Ukupno nalaza: $(wc -l < "$REZULTATI/cppcheck.txt")"

echo "=== 2) Nalazi po nivou i po vrsti ==="
{ echo "Po nivou:"
  awk -F': ' '{print $2}' "$REZULTATI/cppcheck.txt" | sort | uniq -c | sort -rn
  echo "Po vrsti:"
  grep -oE '\[[A-Za-z]+\]$' "$REZULTATI/cppcheck.txt" | sort | uniq -c | sort -rn; } \
  > "$REZULTATI/sazetak.txt"
cat "$REZULTATI/sazetak.txt"

echo "=== 3) Linije neproverenih malloc-ova ==="
{ echo "Nalazi cppcheck-a na linijama neproverenih malloc-ova (224/234, 242/243, 1120/1122, 1175/1188, 1246/1248):"
  grep -E "cJSON_Utils.c:(224|234|242|243|1120|1122|1175|1188|1246|1248):" "$REZULTATI/cppcheck.txt" \
    || echo "NIJEDAN"; } > "$REZULTATI/provera_malloc.txt"
cat "$REZULTATI/provera_malloc.txt"

echo "=== 4) Eksperiment: obican malloc bez provere ==="
cppcheck --enable=all --inconclusive --suppress=missingIncludeSystem --template="$SABLON" \
    05-cppcheck/eksperiment_malloc.c 2> "$REZULTATI/eksperiment_malloc.txt" > /dev/null
cat "$REZULTATI/eksperiment_malloc.txt"

echo "=== 5) Poredjenje: Clang Static Analyzer i clang-tidy ==="
FAJLOVI="cJSON/cJSON.c cJSON/cJSON_Utils.c 05-cppcheck/eksperiment_malloc.c"
# Clang Static Analyzer: --analyze = samo analiza bez prevodjenja, nalazi kao tekst, bez pomocnih fajlova
for f in $FAJLOVI; do
    echo "== $f"
    clang --analyze -Xclang -analyzer-output=text -o /dev/null -I cJSON "$f" 2>&1
done > "$REZULTATI/poredjenje_clang_analyzer.txt"
echo "Clang Static Analyzer, upozorenja: $(grep -c 'warning:' "$REZULTATI/poredjenje_clang_analyzer.txt" || true)"
# clang-tidy: grupe provera clang-analyzer, bugprone i cert (CERT C pravila); posle -- idu opcije kompajlera
for f in $FAJLOVI; do
    echo "== $f"
    clang-tidy "$f" -checks='-*,clang-analyzer-*,bugprone-*,cert-*' -- -I cJSON -std=c89 2>/dev/null \
      | grep "warning:" | sed "s#$KOREN/##" || true
done > "$REZULTATI/poredjenje_clang_tidy.txt"
echo "clang-tidy, upozorenja: $(grep -c 'warning:' "$REZULTATI/poredjenje_clang_tidy.txt" || true)"
echo "clang-tidy na cJSON_Utils.c:"
grep "cJSON_Utils.c:" "$REZULTATI/poredjenje_clang_tidy.txt" \
  | sed -E 's/^.*(cJSON_Utils\.c:[0-9]+):.*\[([^]]+)\]$/  \1  [\2]/' || true

echo "=== 6) HTML izvestaj ==="
rm -rf 05-cppcheck/html
cppcheck-htmlreport --file="$REZULTATI/cppcheck.xml" --report-dir=05-cppcheck/html \
    --source-dir=. --title="cppcheck: cJSON" > /dev/null
echo "Otvoriti: firefox 05-cppcheck/html/index.html"

echo "=== Gotovo. Rezultati su u $REZULTATI/ ==="
