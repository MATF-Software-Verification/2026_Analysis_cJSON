#!/bin/bash
# Skripta za reprodukciju alata 6: perf (profilisanje)
# Pokretanje (iz bilo kog foldera):  ./06-perf/run_perf.sh
#
# Sta radi:
#   1) prevodi merni program 06-perf/bench_cjson.c zajedno sa cJSON.c (-O2 -g)
#   2) meri osnovna vremena: parse, print i trazenje kljuceva (lookup / lookupcs)
#   3) perf stat za parsiranje (taktovi, instrukcije, promasaji kesa i grana)
#   4) perf record + perf report za parse, print i lookup (15 najskupljih funkcija)
# Svi rezultati se upisuju u folder 06-perf/rezultati/
# Sirovi perf podaci (*.data) idu u build-perf/ i ne cuvaju se u Git-u.
#
# Potrebno: gcc, perf (paket linux-tools-generic ili linux-tools-$(uname -r))
# perf mora imati dozvolu da meri programe obicnog korisnika:
#   sudo sysctl kernel.perf_event_paranoid=1      (vazi do restarta)
# Posle rada vratiti na podrazumevano:
#   sudo sysctl kernel.perf_event_paranoid=4

set -e   # prekini skriptu ako neka komanda ne uspe

# Pronadji koren repozitorijuma i predji u njega
KOREN="$(cd "$(dirname "$0")/.." && pwd)"
cd "$KOREN"

REZULTATI="06-perf/rezultati"
mkdir -p "$REZULTATI" build-perf

# Provera dozvole za perf
PARANOID=$(cat /proc/sys/kernel/perf_event_paranoid)
if [ "$PARANOID" -gt 2 ]; then
    echo "perf_event_paranoid = $PARANOID - perf ne moze da meri."
    echo "Pokrenite: sudo sysctl kernel.perf_event_paranoid=1"
    exit 1
fi

echo "=== 1) Prevodjenje mernog programa ==="
# -O2: optimizovano kao u stvarnoj upotrebi; -g: imena funkcija za perf;
# -fno-omit-frame-pointer: da perf moze da prati stek poziva
gcc -O2 -g -fno-omit-frame-pointer -std=c99 -Wall -Wextra -I cJSON \
    06-perf/bench_cjson.c cJSON/cJSON.c -o build-perf/bench_cjson -lm
perf --version > "$REZULTATI/verzija.txt"
gcc --version | head -1 >> "$REZULTATI/verzija.txt"

echo "=== 2) Osnovna vremena ==="
# 2>/dev/null sakriva kontrolni red "(kontrola: ...)"
( ./build-perf/bench_cjson parse 100000
  ./build-perf/bench_cjson print 100000
  for n in 2000 4000 8000 16000; do
      ./build-perf/bench_cjson lookup $n
      ./build-perf/bench_cjson lookupcs $n
  done ) 2>/dev/null | tee "$REZULTATI/vremena.txt"

echo "=== 3) perf stat za parsiranje ==="
# perf stat ispisuje na stderr, zato 2>&1
perf stat -e task-clock,cycles,instructions,cache-misses,branch-misses \
    ./build-perf/bench_cjson parse 100000 2>&1 | tee "$REZULTATI/perf_stat_parse.txt"

echo "=== 4) perf record + perf report ==="
# Funkcija: snimi profil jednog scenarija i sacuvaj 15 najskupljih funkcija
profil() {
    ime="$1"; shift
    perf record -g -o "build-perf/perf_$ime.data" ./build-perf/bench_cjson "$@" \
        > /dev/null 2> "build-perf/perf_record_$ime.log"
    perf report -i "build-perf/perf_$ime.data" --no-children --stdio 2>/dev/null \
        | grep -E '^ +[0-9]+\.[0-9]+%' | head -15 > "$REZULTATI/perf_report_$ime.txt" || true
    echo "--- $ime ($*) ---"
    cat "$REZULTATI/perf_report_$ime.txt"
}
profil parse  parse 100000
profil print  print 100000
profil lookup lookup 16000

echo
echo "Gotovo. Rezultati su u $REZULTATI/"
