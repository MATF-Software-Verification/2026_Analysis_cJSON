# Analiza projekta cJSON — Verifikacija softvera

**Autor:** Milica Ristić
**Kurs:** Verifikacija softvera, master studije, Matematički fakultet, Univerzitet u Beogradu
**Vrsta rada:** samostalni seminarski — analiza projekta otvorenog koda

## Analizirani projekat

| | |
|---|---|
| Projekat | [DaveGamble/cJSON](https://github.com/DaveGamble/cJSON) — mala JSON biblioteka napisana u C-u |
| Grana | `master` |
| Commit | `6d9f2443ab071f86e5d9b43025a40929ec41c46c` (`v1.7.19-6-g6d9f244`) |
| Kako je uključen | git submodul u folderu `cJSON/` (kod projekta se ne menja) |
| Šta se analizira | jezgro `cJSON.c` (parsiranje, ispis, pravljenje JSON-a) i `cJSON_Utils.c` (JSON Pointer — RFC 6901, JSON Patch — RFC 6902, JSON Merge Patch — RFC 7396) |

Urađeno je 7 alata:

| # | Alat | Folder |
|---|---|---|
| 1 | Jedinični testovi (GoogleTest) + pokrivenost koda (lcov) + lažni `malloc` (objekat imitator) | `01-unit-tests/` |
| 2 | Valgrind memcheck | `02-valgrind-memcheck/` |
| 3 | libFuzzer (+ AddressSanitizer) | `03-libfuzzer/` |
| 4 | AddressSanitizer + UndefinedBehaviorSanitizer | `04-sanitizers/` |
| 5 | cppcheck (statička analiza), uz poređenje sa Clang Static Analyzer-om i clang-tidy-jem | `05-cppcheck/` |
| 6 | perf (profilisanje performansi) | `06-perf/` |
| 7 | CBMC (ograničeno proveravanje modela) | `07-cbmc/` |

Detaljan opis postupka i rezultata nalazi se u [`ProjectAnalysisReport.md`](ProjectAnalysisReport.md).

## Preuzimanje

```bash
git clone --recurse-submodules https://github.com/MATF-Software-Verification/2026_Analysis_cJSON.git
cd 2026_Analysis_cJSON
# ako je repo kloniran bez --recurse-submodules:
git submodule update --init
```

## Potrebni alati

Testirano na Linuxu (Ubuntu) sa:

- GCC 13.3 i CMake
- lcov 2.0 (`lcov`, `genhtml`)
- GoogleTest (paket `libgtest-dev`)
- Valgrind
- clang 18 sa bibliotekama sanitizera (za libFuzzer i za ASan + UBSan)
- cppcheck 2.13 (uz njega i `cppcheck-htmlreport`) i clang-tidy 18 (za poređenje statičkih analizatora)
- perf (paket `linux-tools-generic`; testirano sa perf 7.0.14)
- CBMC 5.95 (paket `cbmc`)

```bash
sudo apt install build-essential cmake lcov libgtest-dev valgrind clang clang-tidy cppcheck linux-tools-generic cbmc
```

## Struktura repozitorijuma

```
cjson-analiza/
├── cJSON/                      submodul (DaveGamble/cJSON @ 6d9f244)
├── 01-unit-tests/
│   ├── CMakeLists.txt          prevodi cJSON iz submodula i testove u program unit_tests
│   ├── test_smoke.cpp
│   ├── test_generate_merge_patch_cs.cpp
│   ├── test_generate_merge_patch.cpp
│   ├── test_json_pointer_escape.cpp
│   ├── test_malloc_otkaz.cpp   lažni malloc preko cJSON_InitHooks
│   ├── run_tests.sh
│   ├── coverage-baseline/      HTML: pokrivenost postojećih testova cJSON-a
│   ├── coverage-moji-testovi/  HTML: pokrivenost samo mojih testova
│   ├── coverage-ukupno/        HTML: postojeći + moji testovi
│   └── rezultati/
├── 02-valgrind-memcheck/
│   ├── run_memcheck.sh
│   └── rezultati/
├── 03-libfuzzer/
│   ├── fuzz_patch_roundtrip.cpp
│   ├── fuzz_merge_patch_roundtrip.cpp
│   ├── seed/                   početni primeri za fuzzer
│   ├── run_fuzz.sh
│   └── rezultati/
├── 04-sanitizers/
│   ├── run_sanitizers.sh
│   └── rezultati/
├── 05-cppcheck/
│   ├── run_cppcheck.sh
│   ├── eksperiment_malloc.c    minimalan primer: malloc bez provere
│   ├── html/                   HTML izveštaj cppcheck-a
│   └── rezultati/              uključujući ručno razvrstavanje nalaza (razvrstavanje.md)
├── 06-perf/
│   ├── bench_cjson.c           merni program: parse, print i traženje ključeva
│   ├── run_perf.sh
│   └── rezultati/
├── 07-cbmc/
│   ├── provera_dekodiranja.c   decode_pointer_inplace prema RFC 6901 (i ispravljena verzija)
│   ├── provera_kodiranja.c     pointer_encoded_length + encode_string_as_pointer
│   ├── run_cbmc.sh
│   └── rezultati/
├── .github/                    CI kursa i izjava o korišćenju AI alata (llm.md)
├── LICENSE
├── ProjectAnalysisReport.md
└── README.md
```

Folderi `build*/` se prave pri pokretanju skripti i nisu u repozitorijumu (`.gitignore`).

## Reprodukcija

Svaka skripta se pokreće iz korena repozitorijuma, sama prevodi sve što joj treba i čuva rezultate u folder `rezultati/` svog alata.

### Alat 1 — jedinični testovi i pokrivenost (~30 s)

```bash
./01-unit-tests/run_tests.sh
```

Skripta:
1. prevodi i pokreće moje testove (GoogleTest) i čuva njihov izlaz;
2. prevodi postojeće testove cJSON-a sa `--coverage` i meri **polaznu pokrivenost**;
3. ponovo prevodi moje testove sa pokrivenošću (`-DCOVERAGE=ON`), meri **njihovu pokrivenost** i spaja oba merenja (`lcov -a`) u **ukupnu pokrivenost**;
4. ispisuje rezime sva tri merenja.

Rezultati: `01-unit-tests/rezultati/` (`unit_tests_output.txt`, `unit_tests_report.xml`, `pokrivenost_pre.txt`, `pokrivenost_moji_testovi.txt`, `pokrivenost_ukupno.txt`) i HTML izveštaji u `coverage-*/`, koji se otvaraju u pregledaču (npr. Firefox):

```bash
firefox 01-unit-tests/coverage-baseline/index.html       # polazna: samo postojeći testovi cJSON-a
firefox 01-unit-tests/coverage-moji-testovi/index.html   # samo moji testovi
firefox 01-unit-tests/coverage-ukupno/index.html         # ukupno: postojeći + moji
```

Pojedinačna grupa testova:
```bash
./build-tests/unit_tests --gtest_filter='JsonPointerEscape.*'
```

### Alat 2 — Valgrind memcheck (~20 s)

```bash
./02-valgrind-memcheck/run_memcheck.sh
```

Pokreće pod Valgrind-om: (1) postojeće testove cJSON-a preko njihove opcije `-DENABLE_VALGRIND=On`, (2) moje testove, (3) testove sa lažnim `malloc`-om.
Rezultati: `02-valgrind-memcheck/rezultati/` (`postojeci_testovi.log`, `moji_testovi.log`, `malloc_otkaz.log`, `sazetak.txt`).

Napomena: tokom trećeg pokretanja Ubuntu može prikazati prozor da je `memcheck-amd64-linux` neočekivano stao — to je namerni pad procesa-deteta izazvan lažnim `malloc`-om; kliknuti *Don't send*.

### Alat 3 — libFuzzer (~1 min)

```bash
./03-libfuzzer/run_fuzz.sh
```

Prevodi cJSON sa `-fsanitize=fuzzer-no-link,address`, a oba harness-a sa `-fsanitize=fuzzer,address`, zatim svaki harness pokreće na svežoj kopiji korpusa iz `seed/` sa `-seed=1` (ponovljivo) i nađeni ulaz minimizuje.
Rezultati: `03-libfuzzer/rezultati/` (logovi pokretanja, nađeni ulazi, minimizovani ulazi `*-minimalan.txt`, logovi minimizacije i sažetak).

| Harness | Svojstvo koje proverava (round-trip) |
|---|---|
| `fuzz_patch_roundtrip.cpp` | `ApplyPatchesCaseSensitive(from, GeneratePatchesCaseSensitive(from, to))` mora dati `to` |
| `fuzz_merge_patch_roundtrip.cpp` | `MergePatch(from, GenerateMergePatch(from, to))` mora dati `to` (poređenje bez razlike velikih i malih slova) |

### Alat 4 — AddressSanitizer + UndefinedBehaviorSanitizer (~40 s)

```bash
./04-sanitizers/run_sanitizers.sh
```

Skripta prevodi clang-om i redom:
1. prevodi postojeće testove cJSON-a sa opcijom autora `-DENABLE_SANITIZERS=On` i proverava (`nm -D`) koji su sanitizeri zaista ugrađeni;
2. prevodi postojeće testove sa ispravno uključenim ASan + UBSan (opcije i pri prevođenju i pri povezivanju) i pokreće ih;
3. pokreće moje testove (bez lažnog `malloc`-a) sa sanitizerima;
4. pokreće testove sa lažnim `malloc`-om i iz izveštaja sanitizera pravi sažetak po vrstama grešaka i linijama.

Rezultati: `04-sanitizers/rezultati/` (`opcija_*`, `postojeci_*`, `moji_*`, `malloc_otkaz.log`, `malloc_otkaz_sazetak.txt`).

### Alat 5 — cppcheck (~20 s)

```bash
./05-cppcheck/run_cppcheck.sh
firefox 05-cppcheck/html/index.html
```

Skripta pokreće cppcheck (`--enable=all --inconclusive --std=c89`) na `cJSON.c` i `cJSON_Utils.c`, pravi sažetak po nivoima i vrstama, proverava da li postoji nalaz na linijama neproverenih `malloc`-ova, pokreće minimalan eksperiment (`eksperiment_malloc.c`), iste fajlove poredi sa Clang Static Analyzer-om i clang-tidy-jem i pravi HTML izveštaj.
Rezultati: `05-cppcheck/rezultati/` (`cppcheck.txt`, `cppcheck.xml`, `sazetak.txt`, `provera_malloc.txt`, `eksperiment_malloc.txt`, `poredjenje_clang_analyzer.txt`, `poredjenje_clang_tidy.txt`, `razvrstavanje.md`) i `05-cppcheck/html/`.

### Alat 6 — perf (~30 s)

perf mora imati dozvolu da meri programe običnog korisnika (podešavanje važi do restarta):

```bash
sudo sysctl kernel.perf_event_paranoid=1
./06-perf/run_perf.sh
sudo sysctl kernel.perf_event_paranoid=4   # vraćanje na podrazumevanu vrednost
```

Skripta prevodi merni program `bench_cjson.c` zajedno sa `cJSON.c` (`-O2 -g -fno-omit-frame-pointer`), meri vremena za parsiranje i ispis 10 MB JSON-a i za traženje ključeva u objektima od 2 000 do 16 000 ključeva, pokreće `perf stat` za parsiranje i `perf record` / `perf report` za tri scenarija (parse, print, lookup).
Rezultati: `06-perf/rezultati/` (`verzija.txt`, `vremena.txt`, `perf_stat_parse.txt`, `perf_report_parse.txt`, `perf_report_print.txt`, `perf_report_lookup.txt`). Sirovi perf podaci (`*.data`) ostaju u `build-perf/`. Apsolutna vremena zavise od računara, a procenti po funkcijama treba da budu približno isti.

### Alat 7 — CBMC (~5 s)

```bash
./07-cbmc/run_cbmc.sh
```

Za sve stringove dužine do 6 znakova CBMC proverava da li se funkcije JSON Pointer-a iz `cJSON_Utils.c` slažu sa ispravnom implementacijom po RFC 6901 i da li pristupaju memoriji van granica: (1) `decode_pointer_inplace` iz cJSON-a, (2) ista funkcija sa ispravkom (`-DISPRAVLJENO`), (3) kodiranje (`pointer_encoded_length` + `encode_string_as_pointer`). Sažetak sadrži ishod svake provere i kontraprimer pretvoren u string.
Rezultati: `07-cbmc/rezultati/` (`verzija.txt`, `dekodiranje_cjson.txt` sa trace-om, `dekodiranje_ispravljeno.txt`, `kodiranje_cjson.txt`, `sazetak.txt`).

## Rezultati i zaključci

> **Važno:** deo testova u `01-unit-tests/` **namerno pada**. Svaki takav test opisuje ispravno ponašanje po standardu i pada zato što cJSON na analiziranom commit-u nije ispravan — to je dokaz baga, ne greška u testu.

**Pokrivenost** (linije / grane / funkcije):

| | Linije | Grane | Funkcije |
|---|---|---|---|
| Postojeći testovi cJSON-a | 89,2% | 79,2% | 99,3% |
| Postojeći + moji testovi | 91,0% | 81,5% | 100% |

Moji testovi: 23 testa, 11 prolazi, 12 pada (4 JSON Pointer escape, 4 `GenerateMergePatch`, 4 lažni `malloc`).

**Pronađeni problemi** (svi u `cJSON_Utils.c`; jezgro `cJSON.c` je u svim proverama prošlo bez greške):

1. **JSON Pointer escape (`~1`, `~0`) pri upisu i brisanju.** `decode_pointer_inplace` pogrešno dekodira putanju, pa `add` na `/a~1b` pravi ključ `"a~/"` umesto `"a/b"`, a `remove` ne uspeva. Patch koji cJSON sam generiše, sam pogrešno primeni. Odgovara poznatoj ranjivosti **CVE-2026-29036**, koja na analiziranom commit-u nije ispravljena. Našli su ga jedinični testovi (posle uvida da pokrivenost tog koda iznosi 0), nezavisno libFuzzer (minimalan ulaz `{"/":{}}` → `{}`) i CBMC (kontraprimer `~0~1~0`, koji cJSON dekodira u `~0~` umesto u `~/~`); za ispravljenu verziju CBMC dokazuje ispravnost za sve stringove do 6 znakova.
2. **`GenerateMergePatch` (verzija bez razlike velikih i malih slova) gubi podatke.** Ključeve sortira bez razlike slova, a poredi ih sa `strcmp`, pa npr. `{"a":1}` → `{"A":1}` daje patch `{"A":1,"a":null}`, čija primena briše ključ (rezultat `{}`). Povezano sa cJSON issue #1007. Našli su ga jedinični testovi i, nezavisno, libFuzzer (minimalan ulaz `{"a":""}` → `{"A":""}`).
3. **Neprovereni rezultati `malloc`-a i curenje memorije pri grešci.** Kada alokacija ne uspe, `FindPointerFromObjectTo` i `GeneratePatches` upisuju preko NULL pokazivača (pad), a `GeneratePatches`, `ApplyPatches` i `GenerateMergePatch` ne oslobađaju već zauzetu memoriju. Lažni `malloc` je pokazao **kada** (koja alokacija po redu), a Valgrind **gde**: 6 neispravnih upisa koji ruše program (`cJSON_Utils.c`: 234, 243, 1122 ×2, 1188, 1248) i 13 slučajeva „definitely lost“ — isti brojevi kao kod lažnog `malloc`-a. Sanitizeri (alat 4) potvrđuju isto: 5 ASan SEGV + 1 UBSan (*applying zero offset to null pointer*, linija 243, uhvaćeno pre samog upisa) na istim linijama i 13 curenja (LeakSanitizer).

Ostala zapažanja:
- Postojeći testovi cJSON-a i moji testovi pod Valgrind-om nemaju nijednu memorijsku grešku ni curenje.
- `cJSON/valgrind.supp` sadrži samo jedno pravilo (dinamički linker na ARMv7) i ne sakriva ništa iz koda cJSON-a.
- AddressSanitizer tokom fuzzing-a nije prijavio memorijske greške; oba nalaza fuzzera su logičke greške otkrivene proverom svojstva (round-trip).
- Opcija `ENABLE_SANITIZERS` iz CMake-a cJSON-a **tiho izostavlja AddressSanitizer**: CMake opciju proverava prevođenjem probnog programa bez nje pri povezivanju, provera ne uspe i ASan se preskače (u biblioteci 0 ASan simbola, ostaje samo UBSan). Sa ispravno uključenim ASan + UBSan postojeći testovi (22/22) i moji testovi nemaju nijednu prijavu sanitizera na redovnim putanjama.
- cppcheck (statička analiza) daje 92 nalaza, od kojih nijedan nije stvaran bag (78 lažnih uzbuna, 12 tačnih ali bezopasnih stilskih napomena). Neproverene `malloc`-ove ne prijavljuje — ni u cJSON-u ni u minimalnom primeru sa običnim `malloc`-om — pa je za tu vrstu greške slep. Isto važi za Clang Static Analyzer (0 upozorenja) i clang-tidy (27 upozorenja; na 4 linije pada prijavljuje ignorisanu povratnu vrednost `sprintf`-a, ne neproveren `malloc`) — to je svojstvo statičke analize, pa se statička i dinamička analiza dopunjuju.
- perf (performanse): pri parsiranju **oko polovine vremena troše `malloc` i `free`** (cJSON svaki čvor i string zauzima posebno); pri ispisu najviše košta pretvaranje brojeva u tekst (≈41%, svaki broj se radi provere tačnosti ispisuje sa `sprintf` i ponovo čita sa `sscanf`); traženje ključa je linearna pretraga kroz listu, pa traženje svih n ključeva raste kao O(n²), a verzija bez razlike slova je ≈1,6× sporija zbog `tolower`. To nisu bagovi, već posledice izbora u dizajnu.
- CBMC (proveravanje modela): kodiranje JSON Pointer-a u cJSON-u je dokazano ispravno za sve stringove do 6 znakova (bez pristupa van memorije), a dekodiranje nije — zato cJSON patch koji sam napravi ne ume ispravno da primeni.
- Zaključak: visoka pokrivenost (≈90%) ne znači ispravan kod — oba logička baga nalazila su se u delovima koje postojeći testovi nisu izvršavali ili nisu proveravali.

## Dalji rad

Mogući nastavak: simboličko izvršavanje (KLEE) nad funkcijama iz `cJSON_Utils.c`, fuzzing harness-i prevedeni sa UBSan-om i provera ispravke baga 2 (`GenerateMergePatch`).
