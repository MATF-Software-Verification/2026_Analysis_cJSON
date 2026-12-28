#!/bin/bash
# Skripta za reprodukciju alata 7: CBMC (ograniceno proveravanje modela)
# Pokretanje (iz bilo kog foldera):  ./07-cbmc/run_cbmc.sh
#
# Sta radi:
#   1) decode_pointer_inplace iz cJSON-a (bag 1): ocekuje se VERIFICATION FAILED
#      i kontraprimer (string za koji cJSON pogresno dekodira JSON Pointer)
#   2) ista provera nad ispravljenom verzijom: ocekuje se VERIFICATION SUCCESSFUL
#   3) kodiranje JSON Pointer-a iz cJSON-a (pointer_encoded_length +
#      encode_string_as_pointer): ocekuje se VERIFICATION SUCCESSFUL
#   4) sazetak: rezultat svake provere i kontraprimer kao string
# Svi rezultati se upisuju u folder 07-cbmc/rezultati/
# Potrebno: cbmc (paket cbmc; testirano sa 5.95.1)

set -e   # prekini skriptu ako neka komanda ne uspe

# Pronadji koren repozitorijuma i predji u njega
KOREN="$(cd "$(dirname "$0")/.." && pwd)"
cd "$KOREN"

REZULTATI="07-cbmc/rezultati"
mkdir -p "$REZULTATI"

N=6   # proveravaju se svi stringovi duzine do N znakova

# Zajednicke opcije:
#   --unwinding-assertions  proveri da je granica odmotavanja petlji dovoljna
#   --bounds-check          upis/citanje van granica niza
#   --pointer-check         neispravni pokazivaci (npr. NULL)
OPCIJE="-I cJSON -DN=$N --unwinding-assertions --bounds-check --pointer-check"

cbmc --version > "$REZULTATI/verzija.txt"

# cbmc vraca izlazni kod 10 kada nadje gresku, zato "|| true"
echo "=== 1) Dekodiranje (cJSON) ==="
cbmc 07-cbmc/provera_dekodiranja.c $OPCIJE --unwind $((N + 2)) --trace \
    > "$REZULTATI/dekodiranje_cjson.txt" 2>&1 || true
tail -2 "$REZULTATI/dekodiranje_cjson.txt"

echo "=== 2) Dekodiranje (ispravljena verzija) ==="
cbmc 07-cbmc/provera_dekodiranja.c $OPCIJE -DISPRAVLJENO --unwind $((N + 2)) \
    > "$REZULTATI/dekodiranje_ispravljeno.txt" 2>&1 || true
tail -2 "$REZULTATI/dekodiranje_ispravljeno.txt"

echo "=== 3) Kodiranje (cJSON) ==="
# rezultat kodiranja moze biti dvostruko duzi od ulaza, zato veca granica
cbmc 07-cbmc/provera_kodiranja.c $OPCIJE --unwind $((2 * N + 2)) \
    > "$REZULTATI/kodiranje_cjson.txt" 2>&1 || true
tail -2 "$REZULTATI/kodiranje_cjson.txt"

echo "=== 4) Sazetak ==="
# Kontraprimer: vrednosti niza original[] iz trace-a, pretvorene u znakove
kontraprimer=$(grep -E '^  original\[[0-9]+l\]=' "$REZULTATI/dekodiranje_cjson.txt" \
    | sed -E 's/.*=([0-9]+) .*/\1/' \
    | while read -r kod; do
          [ "$kod" -eq 0 ] && break
          printf "\\$(printf '%03o' "$kod")"
      done)
{
    echo "CBMC, svi stringovi duzine do N=$N"
    for f in dekodiranje_cjson dekodiranje_ispravljeno kodiranje_cjson; do
        printf "%-26s %s   (%s)\n" "$f:" \
            "$(grep -E '^VERIFICATION' "$REZULTATI/$f.txt")" \
            "$(grep -E '^\*\* [0-9]+ of [0-9]+ failed' "$REZULTATI/$f.txt" | sed 's/^\*\* //')"
    done
    echo "Kontraprimer za cJSON dekodiranje: \"$kontraprimer\""
} | tee "$REZULTATI/sazetak.txt"

echo
echo "Gotovo. Rezultati su u $REZULTATI/"
