# Analiza projekta cJSON

**Autor:** Milica Ristić
**Projekat:** [cJSON](https://github.com/DaveGamble/cJSON), biblioteka za rad sa JSON-om u programskom jeziku C
**Grana i verzija:** `master`, commit `6d9f2443ab071f86e5d9b43025a40929ec41c46c` (`v1.7.19-6-g6d9f244`)

## Uvod

cJSON je mala biblioteka napisana u ANSI C-u koja pretvara JSON tekst u stablo C struktura (parsiranje) i obrnuto (ispis). Široko se koristi, posebno na ugrađenim uređajima sa malo memorije. Analiza obuhvata oba dela biblioteke:

- **jezgro** (`cJSON.c`): parsiranje, ispis, kreiranje i izmena JSON stabla;
- **cJSON_Utils** (`cJSON_Utils.c`): JSON Pointer (RFC 6901), JSON Patch (RFC 6902) i JSON Merge Patch (RFC 7396). Ovaj modul je podrazumevano isključen i u build se uključuje opcijom `-DENABLE_CJSON_UTILS=On`.

Izabrana je grana `master` jer je samo 6 commit-a posle izdanja 1.7.19 i sve su ispravke bagova; tačna verzija je zaključana commit hešom i git submodulom pa se rezultati mogu ponoviti.

---

## Alat 1: Jedinični testovi (GoogleTest) i pokrivenost koda (lcov)

### Cilj
Proveriti ispravnost funkcija biblioteke na slučajevima koje postojeći testovi ne pokrivaju, uključujući ponašanje pri nedostatku memorije, i izmeriti koliko se pokrivenost koda menja dodavanjem novih testova.

### Postupak
1. **Polazna pokrivenost.** Postojeći testovi projekta (22 testa u Unity framework-u, svi prolaze) pokrenuti su nad kodom prevedenim sa `--coverage`, a rezultati obrađeni lcov-om. Polazna pokrivenost je visoka, ali je pokazala jasne praznine:
   - 291 neizvršena grana, uglavnom u kodu za obradu grešaka;
   - funkcija `cJSONUtils_GenerateMergePatchCaseSensitive` nije pozvana nijednom;
   - funkcije `cJSONUtils_ApplyPatches` i `cJSONUtils_GeneratePatches` (verzije koje ne razlikuju velika i mala slova) testirane su samo sa neispravnim ulazom;
   - deo funkcije `decode_pointer_inplace` koji obrađuje escape sekvence `~0` i `~1` nikad nije izvršen.
2. **Izbor meta.** Neizvršeni delovi koda pročitani su ručno, a nove testove sam usmerila na mesta koja su izgledala sumnjivo.
3. **Testovi.** Napisana su 23 testa u GoogleTest-u (C++), raspoređena u 5 grupa. cJSON se prevodi direktno iz submodula kao statička biblioteka i povezuje sa testovima.
4. **Ubrizgavanje grešaka.** Preko `cJSON_InitHooks` je umesto pravog `malloc`-a postavljen lažni `malloc` (objekat imitator) koji namerno otkazuje na izabranoj alokaciji. Redom su isprobane sve tačke na kojima alokacija može da otkaže; svaki pokušaj se izvršava u zasebnom procesu (`fork`), da pad ne bi prekinuo ostale testove. Za svaki pokušaj se proverava da program ne padne i da se sva zauzeta memorija oslobodi.
5. **Pokrivenost posle.** Pokrivenost je izmerena za nove testove i ukupno (postojeći + novi testovi).

### Testovi i rezultati

| Grupa | Fajl | Testova | Rezultat | Šta proverava |
|---|---|---|---|---|
| `Smoke` | `test_smoke.cpp` | 1 | ✅ 1/1 | da su cJSON i GoogleTest ispravno povezani |
| `GenerateMergePatchCS` | `test_generate_merge_patch_cs.cpp` | 5 | ✅ 5/5 | funkciju koju nijedan postojeći test nije pozivao |
| `JsonPointerEscape` | `test_json_pointer_escape.cpp` | 6 | ❌ 2/6 | escape sekvence `~0` i `~1` u JSON Pointer putanjama |
| `GenerateMergePatch` | `test_generate_merge_patch.cpp` | 5 | ❌ 1/5 | Merge Patch sa ključevima koji se razlikuju u velikim/malim slovima |
| `MallocOtkaz` | `test_malloc_otkaz.cpp` | 6 | ❌ 2/6 | ponašanje pri otkazu alokacije memorije |
| **Ukupno** | | **23** | **11 prolazi, 12 pada** | |

Testovi koji padaju su ispravni testovi koji dokumentuju greške u biblioteci.

### Nalazi

#### 1. Pogrešno dekodiranje escape sekvenci u JSON Pointer putanjama
Kada ključ sadrži `/` ili `~`, u putanji se piše kao `~1`, odnosno `~0`. Funkcija `decode_pointer_inplace` (`cJSON_Utils.c`) pri dekodiranju upisuje znak na pogrešnu poziciju (`decoded_string[1]` umesto `decoded_string[0]`) i ne pomera ostatak teksta. Posledica je da operacije JSON Patch-a `add` i `remove` pogađaju pogrešan ključ:

| Operacija | Očekivano | Dobijeno |
|---|---|---|
| `add` na `/a~1b` u `{}` | `{"a/b":1}` | `{"a~/":1}` |
| `add` na `/a~0b` u `{}` | `{"a~b":1}` | `{"a~0":1}` |
| `remove` na `/a~1b` iz `{"a/b":1}` | `{}` | ključ nije pronađen (status 13) |

Čitanje istom putanjom (`cJSONUtils_GetPointer`) radi ispravno, jer koristi drugu funkciju. Takođe, patch koji cJSON sam generiše (`/a~1b`) cJSON sam pogrešno primenjuje.

Naknadnom proverom utvrđeno je da je ovo poznata ranjivost **CVE-2026-29036** (verzije 1.5.0–1.7.19). Testovi pokazuju da greška **nije ispravljena ni na analiziranom commit-u**, koji je posle izdanja 1.7.19.

#### 2. Gubitak podataka u `cJSONUtils_GenerateMergePatch`
Verzija funkcije koja ne razlikuje velika i mala slova sortira ključeve bez razlike slova, a zatim ih poredi funkcijom `strcmp`, koja slova razlikuje (sva velika slova su "manja" od svih malih). Poređenje dve sortirane liste se zbog toga raziđe:

| Ulaz | Generisani patch | Posle primene patch-a |
|---|---|---|
| `{"a":1}` → `{"A":1}` | `{"A":1,"a":null}` (očekivano: nema izmene) | `{}`: ključ je nestao |
| `{"a":1,"C":1}` → `{"B":1,"C":1}` | `{"B":1,"C":1,"a":null,"C":null}` | `{"B":1}`: nestao je i ključ `C`, koji se nije menjao |

Uzrok je prijavljen kao cJSON issue #1007 (suvišan par izmena za ključeve koji se razlikuju samo u slovima); testovi pokazuju i ozbiljniju posledicu, **tihi gubitak podataka**. Verzija `cJSONUtils_GenerateMergePatchCaseSensitive` za iste ulaze radi ispravno.

#### 3. Padovi i curenje memorije pri otkazu alokacije
| Funkcija | Pad programa | Curenje memorije | Tačaka otkaza |
|---|---|---|---|
| `cJSON_Parse` | nema | nema | 13 |
| `cJSON_Print` | nema | nema | 2 |
| `cJSONUtils_FindPointerFromObjectTo` | #1, #2 | nema | 3 |
| `cJSONUtils_GeneratePatchesCaseSensitive` | #5, #13, #20, #21 | #4, #8, #12, #16, #19, #25, #28, #30 | 31 |
| `cJSONUtils_ApplyPatchesCaseSensitive` | nema | #3 | 5 |
| `cJSONUtils_GenerateMergePatchCaseSensitive` | nema | #3, #6, #9, #10 | 11 |

Jezgro se ispravno nosi sa nedostatkom memorije. U modulu cJSON_Utils rezultat `malloc`-a se na nekoliko mesta ne proverava (program pada pri upisu na adresu `NULL`), a na drugim mestima se pri grešci ne oslobađa već zauzeta memorija.

### Pokrivenost koda

| | Linije | Grane | Funkcije |
|---|---|---|---|
| Postojeći testovi (pre) | 89,2% | 79,2% | 99,3% |
| Samo novi testovi | 49,8% | 42,0% | 55,6% |
| **Ukupno (postojeći + novi)** | **91,0%** | **81,5%** | **100%** |

| Fajl | Pre (linije / grane) | Ukupno (linije / grane) |
|---|---|---|
| `cJSON.c` | 88,9% / 77,1% | 90,1% / 78,6% |
| `cJSON_Utils.c` | 89,9% / 83,6% | 93,1% / 87,6% |

Novi testovi nisu pisani da pokriju ceo kod, već ciljano delove koje postojeći testovi ne pokrivaju, pa je njihova samostalna pokrivenost oko 50%. Ukupan porast je umeren, ali se odnosi na najteže dostupne delove koda (obrada grešaka, escape sekvence, otkaz alokacije), u kojima su pronađene sve navedene greške. Nakon dodavanja testova pozvana je svaka funkcija biblioteke.

### Reprodukcija
```bash
./01-unit-tests/run_tests.sh
```
Skripta prevodi i pokreće testove, meri polaznu pokrivenost, pokrivenost novih testova i ukupnu pokrivenost. Rezultati se upisuju u:
- `01-unit-tests/rezultati/`: ispis testova (`.txt`, `.xml`) i procenti pokrivenosti (`.txt`);
- `01-unit-tests/coverage-baseline/`, `coverage-moji-testovi/`, `coverage-ukupno/`: HTML izveštaji pokrivenosti.

Potrebni alati: CMake, GCC, GoogleTest (`libgtest-dev`), lcov.

### Zaključak
Visoka pokrivenost postojećih testova (~89% linija) nije značila da je kod ispravan: sve pronađene greške nalazile su se upravo u delovima koje nijedan postojeći test nije izvršavao. Merenje pokrivenosti je pokazalo gde treba tražiti, a ciljani testovi su potvrdili dve greške u logici modula cJSON_Utils (jedna je poznata ranjivost CVE-2026-29036) i nedostatke u obradi grešaka pri otkazu alokacije memorije. Jezgro biblioteke se u svim testovima ponašalo ispravno.

---

## Alat 2: Valgrind memcheck

### Cilj
Proveriti da li biblioteka pri izvršavanju neispravno koristi memoriju (čitanje ili upis van dozvoljenog prostora, korišćenje neinicijalizovanih vrednosti, korišćenje oslobođene memorije) i da li curi memorija, bez ikakve izmene koda.

### Kako memcheck radi
Valgrind pokreće neizmenjen program na "virtuelnom procesoru" i prati svaki pristup memoriji i svaki poziv `malloc`/`free`. Na kraju izvršavanja prijavljuje svaku neispravnu operaciju i svaki blok memorije koji nije oslobođen, zajedno sa stekom poziva (tačnim fajlom i linijom). Kod je preveden u Debug režimu (`-g`), da bi izveštaji sadržali brojeve linija.

### Postupak
1. **Postojeći testovi cJSON-a** pokrenuti su pod Valgrind-om preko opcije projekta `-DENABLE_VALGRIND=On`, koja svaki test pokreće komandom `valgrind --leak-check=full --error-exitcode=1 --suppressions=valgrind.supp`. Fajl `valgrind.supp`, u kome su navedena upozorenja koja treba prećutati, je pregledan: sadrži samo jedno pravilo, koje se odnosi na sistemski deo za učitavanje programa na ARM procesorima, a ne na kod cJSON-a. Dakle, nijedna greška u biblioteci nije sakrivena.
2. **Moji testovi iz alata 1** (grupe `Smoke`, `GenerateMergePatchCS`, `JsonPointerEscape`, `GenerateMergePatch`) pokrenuti su pod Valgrind-om.
3. **Testovi sa lažnim `malloc`-om** (`MallocOtkaz`) pokrenuti su pod Valgrind-om. Svaka tačka otkaza se izvršava u zasebnom procesu (`fork`), a Valgrind automatski prati i procese-decu, pa je svaki pokušaj proveren posebno.

### Rezultati

| Pokretanje | Procesa | Sa greškama | Neispravan upis | Pad (SIGSEGV) | Curenje |
|---|---|---|---|---|---|
| Postojeći testovi cJSON-a | 21 | 0 | 0 | 0 | 0 |
| Moji testovi (bez `MallocOtkaz`) | 1 | 0 | 0 | 0 | 0 |
| Testovi sa lažnim `malloc`-om | 66 | **19** | **6** | **6** | **13** |

**Pri normalnom radu (dovoljno memorije) biblioteka je čista:** nijedna greška i nijedno curenje, ni u postojećim ni u mojim testovima. To važi i za moje testove koji padaju: bagovi iz alata 1 (escape sekvence, Merge Patch) su greške u logici, a ne u upravljanju memorijom, pa ih memcheck ne može otkriti.

**Pri otkazu alokacije, memcheck potvrđuje rezultate lažnog `malloc`-a i precizno locira uzroke:**
- **6 padova**: svih 6 počinje neispravnim upisom na adresu `0x0` (`NULL`), na mestima gde se rezultat `cJSON_malloc` ne proverava pre upotrebe:

| Funkcija | Alokacija bez provere | Neispravan upis |
|---|---|---|
| `cJSONUtils_FindPointerFromObjectTo` | `cJSON_Utils.c:224` | `cJSON_Utils.c:234` (`sprintf`) |
| `cJSONUtils_FindPointerFromObjectTo` | `cJSON_Utils.c:242` | `cJSON_Utils.c:243` (`full_pointer[0] = '/'`) |
| `compose_patch` | `cJSON_Utils.c:1120` | `cJSON_Utils.c:1122` (`sprintf`), 2 puta |
| `create_patches` | `cJSON_Utils.c:1175` | `cJSON_Utils.c:1188` (`sprintf`) |
| `create_patches` | `cJSON_Utils.c:1246` | `cJSON_Utils.c:1248` (`sprintf`) |

- **13 curenja** ("definitely lost"): tačno onoliko koliko je prijavio i lažni `malloc` (8 u `GeneratePatches`, 1 u `ApplyPatches`, 4 u `GenerateMergePatch`). Na primer, u `apply_patch` se kopija vrednosti (`cJSON_Duplicate`) gubi kada naknadna alokacija ne uspe.

### Poređenje sa lažnim `malloc`-om (alat 1)
| | Lažni `malloc` | Valgrind memcheck |
|---|---|---|
| Pronađeni padovi | 6 | 6 |
| Pronađena curenja | 13 | 13 |
| Gde je greška | samo redni broj alokacije | tačan fajl, funkcija i linija |
| Zahteva izmenu koda / ponovno prevođenje | ne (koristi `cJSON_InitHooks`) | ne |
| Brzina | brzo | ~5–10 puta sporije |

Dva nezavisna pristupa dala su iste rezultate, a memcheck je uz to pokazao tačna mesta u kodu.

### Reprodukcija
```bash
./02-valgrind-memcheck/run_memcheck.sh
```
Rezultati: `02-valgrind-memcheck/rezultati/` (`postojeci_testovi.log`, `moji_testovi.log`, `malloc_otkaz.log` i `sazetak.txt`). Potreban je Valgrind (`sudo apt install valgrind`).

### Zaključak
Pri normalnom radu cJSON nema memorijskih grešaka ni curenja. Problemi postoje samo u modulu cJSON_Utils, pri nedostatku memorije: na pet mesta rezultat alokacije se koristi bez provere (što dovodi do upisa na adresu `NULL` i pada programa), a na više mesta se pri grešci ne oslobađa već zauzeta memorija. Memcheck je nezavisno potvrdio sve nalaze lažnog `malloc`-a i precizno ih locirao u kodu.

## Alat 3: Fuzzing (libFuzzer)

### Cilj
Cilj je bio da se proveri da li funkcije iz `cJSON_Utils` koje prave i primenjuju izmene (JSON Patch i Merge Patch) rade ispravno i za ulaze koje čovek ne bi smislio. Umesto ručno napisanih primera, ulaze automatski generiše alat, i to milione njih.

cJSON već ima sopstveni fuzzer za parsiranje (`cJSON/fuzzing/`), a projekat je uključen i u OSS-Fuzz, gde se parser fuzzuje neprekidno. Zato ovde fuzzing nije usmeren na `cJSON_Parse`, nego na delove biblioteke koje postojeći fuzzeri ne proveravaju: generisanje i primenu patch-eva.

### Kako libFuzzer radi
libFuzzer je fuzzer vođen pokrivenošću koda. Kreće od nekoliko početnih primera (seed), menja ih (dodaje, briše i zamenjuje bajtove, spaja dva ulaza) i prati koje delove koda je svaki novi ulaz izvršio. Ulaze koji otvore novi deo koda čuva i dalje ih menja, pa tako postepeno stiže do sve dubljih delova programa.

Program koji fuzzer poziva za svaki ulaz zove se harness. To je funkcija `LLVMFuzzerTestOneInput(data, size)`. Nalaz je svaki pad programa:
- AddressSanitizer (`-fsanitize=address`) ruši program pri memorijskoj grešci (upis van granica, korišćenje oslobođene memorije i sl.);
- harness sam poziva `abort()` kada rezultat nije ispravan.

Drugi slučaj se zove fuzzing svojstava (*property-based fuzzing*): ne proverava se samo da program ne pada, nego i da poštuje pravilo koje mora da važi za svaki ulaz.

### Postupak
Napisana su dva harness-a. Oba proveravaju isto svojstvo, *round-trip*: ako se od dokumenata `from` i `to` napravi patch, primena tog patch-a na `from` mora dati tačno `to`.

| Harness | Funkcije koje se proveravaju | Poređenje rezultata |
|---|---|---|
| `fuzz_patch_roundtrip.cpp` | `cJSONUtils_GeneratePatchesCaseSensitive` + `cJSONUtils_ApplyPatchesCaseSensitive` (JSON Patch, RFC 6902) | status 0 i `cJSON_Compare(..., 1)` (razlikuje velika i mala slova) |
| `fuzz_merge_patch_roundtrip.cpp` | `cJSONUtils_GenerateMergePatch` + `cJSONUtils_MergePatch` (Merge Patch, RFC 7396) | `cJSON_Compare(..., 0)` (ne razlikuje velika i mala slova) |

Ulaz fuzzera deli se na prvom znaku za novi red: prvi red je `from`, drugi `to`. Da fuzzer ne bi prijavljivao lažne nalaze, preskaču se ulazi za koje očekivani rezultat nije jasno definisan:
- ulazi koji nisu ispravni JSON objekti;
- objekti sa dupliranim ključevima (u drugom harness-u i ključevi koji se razlikuju samo po veličini slova, npr. `"a"` i `"A"`, jer ih ta verzija funkcija smatra istim ključem);
- u drugom harness-u, dokument `to` koji sadrži `null`. U Merge Patch-u `null` znači "obriši ključ", pa standard ne može da napravi dokument u kome ključ ima vrednost `null`. To je ograničenje standarda, a ne greška cJSON-a.

Biblioteka je prevedena sa `clang -fsanitize=fuzzer-no-link,address` (brojači pokrivenosti i AddressSanitizer), a harness-i sa `clang++ -fsanitize=fuzzer,address`, čime se dodaje i sam libFuzzer. Kod cJSON-a nije menjan. Početni primeri su u `03-libfuzzer/seed/`: dva para JSON objekata. Fuzzer je pokretan sa `-seed=1`, da bi rezultati bili ponovljivi, a svaki nalaz je zatim minimizovan (`-minimize_crash=1`) na najkraći ulaz koji i dalje izaziva grešku.

### Rezultati
Oba harness-a su vrlo brzo pronašla ulaz koji krši round-trip svojstvo:

| Harness | Pronađeno posle | Ulaz koji je fuzzer našao | Minimalan ulaz |
|---|---|---|---|
| JSON Patch | ~14.000 ulaza, manje od 1 s | `{"ime&&&/&&66666666":"x"}` / `{"imeXX~":"z"}` | `{"/":{}}` / `{}` (11 bajtova) |
| Merge Patch | ~150.000 ulaza, oko 1 s | `{"a":2,"b":[1,2]}` / `{"A":"6c,"}t)}` | `{"a":""}` / `{"A":""}` (17 bajtova) |

U drugom nalazu, smeće posle `"6c,"}` u drugom redu ne smeta: `cJSON_Parse` čita prvi ispravan JSON i zanemaruje ostatak teksta.

Minimalni ulazi jasno pokazuju uzrok:
- **JSON Patch:** ključ `"/"` mora u putanji biti zapisan kao `~1`. cJSON ga pri generisanju ispravno zapiše, ali ga pri primeni pogrešno dekodira, pa ne pronađe ključ koji treba da obriše. To je greška u `decode_pointer_inplace` (CVE-2026-29036), opisana kao Nalaz 1 kod alata 1.
- **Merge Patch:** za `{"a":""}` → `{"A":""}` verzija koja ne razlikuje velika i mala slova ne bi trebalo da vidi nikakvu izmenu, ali napravi patch posle čije primene ključ nestane. To je greška u `generate_merge_patch` (cJSON issue #1007), opisana kao Nalaz 2 kod alata 1.

Svi nalazi su pad izazvan pozivom `abort()` iz harness-a, odnosno pogrešan rezultat. AddressSanitizer tokom fuzzing-a nije prijavio nijednu memorijsku grešku: u normalnom radu (bez otkaza alokacije) ove funkcije ne pristupaju memoriji van granica.

Rezultati se nalaze u `03-libfuzzer/rezultati/`:
- logovi fuzzera i minimizacije (`*.log`);
- originalni nalazi (`patch-crash-*`, `merge-crash-*`);
- minimalni ulazi (`patch-minimalan.txt`, `merge-minimalan.txt`).

### Poređenje sa jediničnim testovima
U alatu 1 obe greške su pronađene ručno pisanim testovima, uz prethodno čitanje koda i standarda. Fuzzer nije dobio nikakav nagoveštaj gde je greška: znao je samo pravilo koje mora da važi, a ipak je za oko sekundu samostalno pronašao **iste dve greške**. Time su nalazi iz alata 1 nezavisno potvrđeni.

Alati se dopunjuju. Jedinični testovi proveravaju konkretne, smislene slučajeve i ostaju kao trajna provera. Fuzzer pretražuje ogroman prostor ulaza i nalazi slučajeve na koje čovek ne bi pomislio.

### Reprodukcija
```bash
./03-libfuzzer/run_fuzz.sh
```
Skripta prevodi biblioteku i oba harness-a, pokreće svaki fuzzer sa svežom kopijom početnih primera i `-seed=1`, minimizuje nalaze i ispisuje minimalne ulaze. Rezultati se upisuju u `03-libfuzzer/rezultati/`. Potreban je Clang (korišćena verzija 18.1.3); skripta traje oko jedan minut.

### Zaključak
libFuzzer je za oko sekundu pronašao dve logičke greške u `cJSON_Utils`: jednu u JSON Patch-u (ključevi sa `/` i `~`) i jednu u Merge Patch-u (ključevi koji se razlikuju samo po veličini slova). To su iste greške koje su pronađene jediničnim testovima. AddressSanitizer nije prijavio memorijske greške u normalnom radu. Ovaj alat pokazuje da fuzzing nije koristan samo za pronalaženje padova: uz dobro izabrano svojstvo (round-trip) otkriva i greške u kojima program ne pada, nego tiho daje pogrešan rezultat.

## Alat 4: AddressSanitizer i UndefinedBehaviorSanitizer

### Cilj

Cilj je proveriti postojeće testove cJSON-a i moje testove iz alata 1 sanitizerima. Sanitizeri su provere koje kompajler ugrađuje u program pri prevođenju. Ovim alatom proveravam:
- da li se na izvršenim putanjama pojavljuju memorijske greške koje Valgrind ne vidi (prekoračenje niza na steku i u globalnim promenljivim);
- da li postoji **nedefinisano ponašanje** po C standardu, koje Valgrind uopšte ne prepoznaje;
- da li sanitizeri potvrđuju nalaze o neproverenom `malloc`-u iz alata 1 i 2.

Ovaj alat nije rađen na vežbama.

### Kako sanitizeri rade

Sanitizer se uključuje opcijom kompajlera (`-fsanitize=...`). Kompajler tada pre svakog pristupa memoriji, odnosno pre svake sumnjive operacije, ugradi proveru. Kada provera ne prođe, program se zaustavlja i ispisuje izveštaj: vrstu greške, tačnu liniju i stek poziva.

| Sanitizer | Šta otkriva |
|---|---|
| **AddressSanitizer (ASan)** | čitanje i pisanje van granica (heap, stek, globalne promenljive), korišćenje oslobođene memorije, dvostruko oslobađanje |
| **LeakSanitizer** (deo ASan-a) | curenje memorije na kraju programa |
| **UndefinedBehaviorSanitizer (UBSan)** | nedefinisano ponašanje: prekoračenje označenih celih brojeva, nedozvoljena pomeranja bitova, aritmetika nad NULL pokazivačem, nedozvoljene konverzije i slično |

Poređenje sa Valgrind-om (alat 2):

| | Valgrind memcheck | ASan + UBSan |
|---|---|---|
| Način rada | izvršava gotov program u svom okruženju (simulacija) | provere ugrađuje kompajler, pa je potrebno ponovno prevođenje |
| Usporenje | oko 20–50× | oko 2× |
| Stek i globalne promenljive | ne | da |
| Nedefinisano ponašanje | ne | da (UBSan) |

Korišćene opcije: `-fsanitize=address,undefined,float-cast-overflow,integer` za C kod (isti spisak koji predviđaju autori cJSON-a), `-fno-sanitize-recover=all` (zaustavljanje na prvoj grešci), `-fno-omit-frame-pointer` (tačan stek u izveštaju) i `-g` (brojevi linija). Za C++ kod testova (GoogleTest) korišćeni su samo `address` i `undefined`. Opcija `integer` prijavljuje i dozvoljena prekoračenja neoznačenih brojeva, a cilj analize je cJSON, ne GoogleTest. Prevodilac je clang 18, jer deo opcija postoji samo u clang-u.

### Postupak i rezultati

#### 1. Opcija autora `ENABLE_SANITIZERS` tiho izostavlja ASan

cJSON ima CMake opciju `ENABLE_SANITIZERS`, koja prema opisu uključuje AddressSanitizer i UndefinedBehaviorSanitizer. CMake pre dodavanja svake opcije proverava podržava li je kompajler (`CHECK_C_COMPILER_FLAG`). Ta provera probni program **prevede** sa `-fsanitize=address`, ali ga **poveže bez** te opcije. ASan zahteva svoju biblioteku pri povezivanju, pa povezivanje ne uspe, CMake zaključi da opcija nije podržana i preskoči je, bez ikakve greške:

```
-- Performing Test FLAG_SUPPORTED_fsanitizeaddress - Failed
-- Performing Test FLAG_SUPPORTED_fsanitizeundefined - Success
```

Provera prevedene biblioteke (`nm -D libcjson.so`) to potvrđuje:

| Build | ASan simboli (`__asan`) | UBSan simboli (`__ubsan`) | Postojeći testovi |
|---|---|---|---|
| opcija autora `ENABLE_SANITIZERS` | **0** | 11 | 22/22 |
| ispravno (opcije i pri prevođenju i pri povezivanju) | **20** | 11 | 22/22 |

Ko uključi `ENABLE_SANITIZERS`, očekuje ASan + UBSan, a dobija samo UBSan. Ovo je greška u build sistemu projekta, ne u C kodu. Ispravan način je da se opcije sanitizera proslede i kompajleru i linkeru (`CMAKE_C_FLAGS`, `CMAKE_EXE_LINKER_FLAGS`, `CMAKE_SHARED_LINKER_FLAGS`).

#### 2. Postojeći testovi cJSON-a sa ASan + UBSan

Svih 22 testa prolazi, a sanitizeri ne prijavljuju nijednu grešku. Na putanjama koje postojeći testovi izvršavaju nema memorijskih grešaka ni nedefinisanog ponašanja.

#### 3. Moji testovi (bez lažnog `malloc`-a)

Rezultat je isti kao bez sanitizera: 9 testova prolazi i 8 pada, uz **0 prijava sanitizera**. Testovi koji padaju dokazuju logičke bagove 1 (JSON Pointer `~1`/`~0`) i 2 (`GenerateMergePatch` i velika/mala slova). Ti bagovi daju pogrešan rezultat, ali ne krše pravila korišćenja memorije niti C standard, pa ih sanitizeri, kao ni Valgrind, ne mogu otkriti. Otkrivaju ih samo testovi i fuzzing sa proverom svojstva.

#### 4. Moji testovi sa lažnim `malloc`-om

Lažni `malloc` iz alata 1 i dalje otkazuje na svakoj od ukupno 66 tačaka alokacije. Sa sanitizerima test sve problematične tačke prijavljuje kao „curenje“. Razlog je to što ASan presretne pad (SIGSEGV), ispiše izveštaj i završi proces izlaznim kodom 1, a ne signalom. Zato se prava vrsta greške čita iz izveštaja sanitizera:

| Vrsta prijave | Broj | Mesto u `cJSON_Utils.c` |
|---|---|---|
| ASan: SEGV (upis preko NULL pokazivača, u `memcpy`/`sprintf`) | 5 | 234, 1122 (2×), 1188, 1248 |
| UBSan: *applying zero offset to null pointer* | 1 | 243 |
| LeakSanitizer: curenje memorije | 13 | — |

Slučaj na liniji 243 (`full_pointer[0] = '/'` odmah posle neproverenog `cJSON_malloc`) UBSan prijavljuje **pre** samog upisa. Već je računanje adrese elementa NULL pokazivača nedefinisano ponašanje, pa program staje pre nego što do upisa dođe.

Poređenje sa prethodnim alatima:

| Alat | Padovi (upis preko NULL) | Curenja | Linije padova |
|---|---|---|---|
| 1. lažni `malloc` | 6 | 13 | — |
| 2. Valgrind memcheck | 6 (*Invalid write*) | 13 (*definitely lost*) | 234, 243, 1122 (2×), 1188, 1248 |
| 4. ASan + UBSan | 5 + 1 = 6 | 13 | 234, 243, 1122 (2×), 1188, 1248 |

Tri nezavisne tehnike (objekat imitator, dinamička binarna instrumentacija i instrumentacija pri prevođenju) daju iste brojeve i iste linije.

### Reprodukcija

```bash
./04-sanitizers/run_sanitizers.sh
```

Skripta (oko 40 s) redom izvršava sva četiri dela i rezultate upisuje u `04-sanitizers/rezultati/`:
- `opcija_*.log`, `opcija_provera_simbola.txt`: build sa opcijom autora;
- `postojeci_*.log`, `postojeci_provera_simbola.txt`: ispravan build i postojeći testovi;
- `moji_*.log`, `moji_testovi.log`: moji testovi;
- `malloc_otkaz.log`, `malloc_otkaz_sazetak.txt`: lažni `malloc` i sažetak po vrstama i linijama.

Potrebni su clang i clang++ sa bibliotekama sanitizera (na Ubuntu-u uz paket `clang`), CMake i `libgtest-dev`.

### Zaključak

- Opcija `ENABLE_SANITIZERS` iz cJSON-a zbog načina na koji CMake proverava opcije **ne uključuje AddressSanitizer**, već samo UBSan, i to bez upozorenja.
- Sa ispravno uključenim ASan + UBSan, postojeći testovi i moji testovi ne pokazuju memorijske greške ni nedefinisano ponašanje na redovnim putanjama.
- Na putanjama za obradu greške (otkaz `malloc`-a) sanitizeri potvrđuju nalaze alata 1 i 2: 6 upisa preko NULL pokazivača na istim linijama i 13 curenja. Pri tome jedan slučaj prepoznaju kao nedefinisano ponašanje, pre samog upisa.
- Sanitizeri su znatno brži od Valgrind-a i vide širi skup grešaka, ali zahtevaju ponovno prevođenje. Kao ni Valgrind, ne otkrivaju logičke greške.

## Alat 5: cppcheck (statička analiza)

### Cilj

Cilj je proveriti izvorni kod cJSON-a (`cJSON.c` i `cJSON_Utils.c`) **bez pokretanja**, alatom za statičku analizu, i uporediti nalaze sa nalazima dinamičkih alata 1, 2 i 4. Posebno me je zanimalo da li statička analiza, koja čita ceo kod, pronalazi neproverene rezultate `malloc`-a koje su dinamički alati pokazali kao stvarne padove.

Ovaj alat nije rađen na vežbama.

### Kako radi statička analiza

Statički analizator čita izvorni kod i traži obrasce koji ukazuju na grešku: korišćenje pokazivača pre provere na NULL, uslove koji su uvek tačni ili netačni, nedozvoljene argumente funkcija, neiskorišćene promenljive i slično. Program se pri tome ne pokreće.

| | Dinamička analiza (alati 1–4) | Statička analiza (cppcheck) |
|---|---|---|
| Pokretanje programa | da | ne |
| Kod koji testovi ne izvršavaju | ne vidi ga | čita ga |
| Lažne uzbune | retke | česte |
| Promašaji | sve što testovi ne izvrše | sve što alat ne ume da prepozna iz teksta koda |

cppcheck nalaze deli po nivoima: `error` (verovatna greška), `warning` (sumnjivo), `style` (stil i suvišan kod), `performance`, `portability` i `information`. Svakom nalazu dodeljuje i broj iz kataloga **CWE** (*Common Weakness Enumeration*), na primer 476 za dereferencu NULL pokazivača.

Korišćena je verzija **Cppcheck 2.13.0** (paket u Ubuntu-u 24.04), sa opcijama:
- `--enable=all`: sve vrste provera;
- `--inconclusive`: i nalazi u koje alat nije potpuno siguran;
- `--std=c89`: cJSON je pisan po standardu C89;
- `--suppress=missingIncludeSystem`: bez upozorenja o sistemskim zaglavljima, koja alatu nisu potrebna.

### Rezultati

cppcheck je prijavio **92 nalaza**: 69 `style`, 19 `warning`, 2 `error` i 2 `information`.

Svaka vrsta nalaza je ručno proverena čitanjem koda na prijavljenim linijama (detaljno u `05-cppcheck/rezultati/razvrstavanje.md`):

| Vrsta | Broj | Ocena | Obrazloženje |
|---|---|---|---|
| `unusedFunction` | 58 | lažna uzbuna | javne funkcije biblioteke; pozivaju ih programi korisnika, a ne fajlovi biblioteke |
| `nullPointerRedundantCheck`, `ctunullpointer` | 18 | lažna uzbuna | odbrambene provere na NULL u internim funkcijama koje uvek dobijaju ispravan pokazivač; u `cJSON_Utils.c:1459, 1463, 1464` pokazivači su unutar petlje sigurno različiti od NULL |
| `invalidFunctionArg` (error) | 2 | lažna uzbuna | na Windows-u cJSON namerno definiše `NAN` kao `sqrt(-1.0)` |
| `knownConditionTrueFalse` | 1 | tačno, bezopasno | `cJSON.c:882`: uslov unutar petlje nikad ne može biti tačan (suvišna provera) |
| `uselessAssignmentPtrArg` | 1 | tačno, bezopasno | `cJSON.c:3205`: `object = NULL;` u `cJSON_free` menja samo lokalnu kopiju pokazivača |
| `unreadVariable`, `variableScope`, `const…Pointer` | 10 | tačno, stil | bez uticaja na ponašanje |
| `toomanyconfigs`, `checkersReport` | 2 | obaveštenje | o radu samog alata |

**Ukupno:** 78 lažnih uzbuna, 12 tačnih ali bezopasnih nalaza, 2 obaveštenja i **nijedan stvaran bag**.

#### Neprovereni `malloc`: šta cppcheck ne vidi

Alati 1, 2 i 4 su pokazali 6 mesta u `cJSON_Utils.c` gde se rezultat `cJSON_malloc` koristi bez provere i gde program pada kada alokacija ne uspe (234, 243, 1122 ×2, 1188, 1248). cppcheck **ni na jednoj od tih linija**, kao ni na linijama samih poziva `cJSON_malloc` (224, 242, 1120, 1175, 1246), ne prijavljuje ništa.

Da bih proverila da li je razlog to što cJSON alocira preko sopstvenog `cJSON_malloc` (pokazivač na funkciju u `global_hooks`), napravila sam minimalan primer sa istom greškom i standardnim `malloc`-om (`05-cppcheck/eksperiment_malloc.c`):

```c
char *p = malloc(10);
p[0] = '/';
```

cppcheck ni tu ne prijavljuje mogući NULL pokazivač, nego samo da se funkcija ne poziva (`unusedFunction`), uz napomenu da je aktivno 113 od 592 provere. Verzija 2.13 dakle ne pretpostavlja da `malloc` može da vrati NULL i potpuno je slepa za ovu vrstu greške, bez obzira na `cJSON_malloc`.

### Poređenje sa dinamičkim alatima

| | Lažni `malloc` | Valgrind | ASan + UBSan | cppcheck |
|---|---|---|---|---|
| Upis preko NULL posle neuspelog `malloc`-a | 6 | 6 | 6 | **0** |
| Curenje memorije pri grešci | 13 | 13 | 13 | **0** |
| Logički bagovi 1 i 2 | da (testovi) | ne | ne | ne |
| Lažne uzbune | 0 | 0 | 0 | 78 |

Statička analiza je pročitala ceo kod i dala mnogo nalaza, ali skoro sve su lažne uzbune ili stilske napomene, dok je stvarne greške na putanjama za obradu greške promašila. Dinamički alati su te greške pouzdano pokazali, jer su otkaz memorije stvarno izazvali. Alati se zato **dopunjuju**: statička analiza je brza i ne zahteva testove, ali njene nalaze mora da pregleda čovek i ne može se osloniti samo na nju.

### Reprodukcija

```bash
./05-cppcheck/run_cppcheck.sh
firefox 05-cppcheck/html/index.html
```

Skripta (oko 20 s) pokreće cppcheck, pravi sažetak po nivoima i vrstama, proverava linije neproverenih `malloc`-ova, pokreće eksperiment i pravi HTML izveštaj. Rezultati su u `05-cppcheck/rezultati/` (`verzija.txt`, `cppcheck.txt`, `cppcheck.xml`, `sazetak.txt`, `provera_malloc.txt`, `eksperiment_malloc.txt`, `razvrstavanje.md`), a HTML izveštaj u `05-cppcheck/html/`. Potreban je paket `cppcheck`, koji uključuje i alat `cppcheck-htmlreport`.

### Zaključak

- cppcheck 2.13 na cJSON-u daje 92 nalaza, od kojih nijedan nije stvaran bag. Većina su lažne uzbune, a ostalo su bezopasne stilske napomene i suvišne provere.
- cppcheck ne otkriva neproverene rezultate `malloc`-a, ni u cJSON-u ni u minimalnom primeru, iako su to stvarni padovi potvrđeni sa tri dinamička alata.
- Statička analiza je koristan dodatak, jer vidi i kod koji testovi ne izvršavaju, ali zahteva ručno razvrstavanje nalaza i ne može zameniti dinamičke alate.

### Dopuna: poređenje sa drugim statičkim analizatorima

Da bih proverila da li je slepilo za neproveren `malloc` svojstvo cppcheck-a ili statičke analize uopšte, iste fajlove i isti minimalni primer pustila sam kroz još dva statička analizatora iz LLVM projekta (verzija 18): **Clang Static Analyzer** (`clang --analyze`) i **clang-tidy** sa grupama provera `clang-analyzer-*`, `bugprone-*` i `cert-*` (pravila CERT C standarda za bezbedno programiranje).

| Analizator | Upozorenja ukupno | Minimalan primer (`malloc` pa upis) | 6 mesta pada u `cJSON_Utils.c` |
|---|---|---|---|
| cppcheck 2.13 | 92 | ništa | ništa |
| Clang Static Analyzer | 0 | ništa | ništa |
| clang-tidy | 27 | ništa | 4 od 6 linija (234, 1122, 1188, 1248), ali kao `cert-err33-c` |

clang-tidy na četiri linije pada prijavljuje `cert-err33-c`, tj. da se ignoriše povratna vrednost funkcije `sprintf`, a ne da rezultat `cJSON_malloc` može biti NULL. Nalaz se poklapa sa linijama pada samo zato što se pad dešava unutar `sprintf`-a. Linija 243 (upis bez `sprintf`-a) zato nije prijavljena, linija 1203 (`sprintf` bez pada) jeste, a minimalni primer ne daje nijedno upozorenje. Provera povratne vrednosti `sprintf`-a ne bi sprečila pad, jer program padne pre nego što `sprintf` vrati vrednost.

Nijedan od tri statička analizatora ne prepoznaje neproveren rezultat alokacije. To je svojstvo pristupa, a ne mana jednog alata: statički analizatori pretpostavljaju da alokacija uspeva, da ne bi prijavljivali upozorenje na svakom pozivu `malloc`-a. Za ovu vrstu greške potrebna je dinamička analiza koja otkaz memorije stvarno izazove, kao lažni `malloc` u alatu 1.

Poređenje je deo skripte `05-cppcheck/run_cppcheck.sh` (korak 5), a rezultati su u `05-cppcheck/rezultati/poredjenje_clang_analyzer.txt` i `poredjenje_clang_tidy.txt`. Potrebni su `clang` i `clang-tidy`.

## Alat 6: perf (profilisanje)

### Cilj

Prethodni alati proveravaju ispravnost. Cilj ovog alata je **performanse**: koliko je cJSON brz u tipičnoj upotrebi i, pre svega, **gde** troši vreme. Mere se tri osnovne operacije:
- parsiranje JSON teksta u stablo (`cJSON_Parse`) i brisanje stabla (`cJSON_Delete`);
- ispis stabla u tekst (`cJSON_PrintUnformatted`);
- traženje ključa u objektu (`cJSON_GetObjectItem` i `cJSON_GetObjectItemCaseSensitive`).

Ovaj alat je rađen na vežbama.

### Kako perf radi

perf je alat za profilisanje iz Linux jezgra. Koristi brojače ugrađene u procesor (broj taktova, instrukcija, promašaja keša i slično). Korišćena su dva načina rada:
- `perf stat` broji događaje tokom celog izvršavanja programa i daje ukupnu sliku;
- `perf record` radi **uzorkovanje** (*sampling*): oko 4000 puta u sekundi zabeleži koja se funkcija trenutno izvršava, zajedno sa stekom poziva (`-g`). `perf report` zatim prikazuje procenat uzoraka po funkciji, tj. udeo vremena koje je program proveo u njoj.

Uzorkovanje ne usporava program primetno, ali je rezultat statistički. Procenti zato mogu malo da se razlikuju između dva pokretanja.

Korišćena je verzija **perf 7.0.14**. Da bi običan korisnik mogao da meri svoje programe, potrebno je privremeno podešavanje `sudo sysctl kernel.perf_event_paranoid=1` (podrazumevana vrednost na Ubuntu-u je 4).

### Merni program

cJSON je biblioteka, pa je za merenje napisan poseban program `06-perf/bench_cjson.c`. On se prevodi zajedno sa `cJSON.c` uz `-O2` (optimizovano, kao u stvarnoj upotrebi), `-g` (imena funkcija i linije) i `-fno-omit-frame-pointer` (praćenje steka poziva). Scenario se bira argumentom:

| Scenario | Šta radi |
|---|---|
| `parse n` | pravi JSON niz od `n` objekata (svaki ima 6 polja, među njima i niz od 4 broja) i 20 puta ga parsira i briše |
| `print n` | jednom parsira isti niz i 20 puta ga ispisuje |
| `lookup n` | pravi objekat sa `n` ključeva i svaki ključ traži po jednom (`cJSON_GetObjectItem`) |
| `lookupcs n` | isto, sa `cJSON_GetObjectItemCaseSensitive` |

Program ispisuje i kontrolni zbir, da kompajler ne bi izbacio posao kao nepotreban.

### Rezultati

#### Osnovna vremena

Za `n = 100 000` JSON tekst ima 10 106 114 bajtova (oko 10 MB).

| Scenario | Ukupno (20 puta) | Jednom |
|---|---|---|
| parse | 3501,5 ms | ≈ 175 ms (≈ 58 MB/s) |
| print | 2054,9 ms | ≈ 103 ms |

Traženje svih ključeva u objektu sa `n` ključeva:

| n | `GetObjectItem` | odnos prema prethodnom | `CaseSensitive` |
|---|---|---|---|
| 2 000 | 15,0 ms | — | 8,4 ms |
| 4 000 | 61,8 ms | ×4,1 | 38,7 ms |
| 8 000 | 231,3 ms | ×3,7 | 134,5 ms |
| 16 000 | 952,1 ms | ×4,1 | 584,8 ms |

Kada se broj ključeva udvostruči, vreme se približno **učetvorostruči**. cJSON čuva članove objekta u povezanoj listi i ključ traži redom, pa jedno traženje ima složenost O(n), a traženje svih n ključeva O(n²). Za n = 16 000 to je oko 128 miliona poređenja stringova. Verzija koja ne razlikuje velika i mala slova je oko **1,6×** sporija.

#### `perf stat` za parsiranje

| Događaj | Vrednost |
|---|---|
| task-clock | 3586 ms |
| cycles (taktovi) | 9,56 · 10⁹ |
| instructions | 24,49 · 10⁹ |
| IPC (instrukcija po taktu) | ≈ 2,56 |
| cache-misses | 46,4 miliona |
| branch-misses | 7,7 miliona |
| vreme u jezgru (sys) | 0,05 s od 3,6 s |

IPC od oko 2,6 znači da procesor dobro koristi svoje mogućnosti i da program uglavnom ne čeka memoriju. Parsiranje je sporo zbog **količine posla**: oko 121 instrukcija po bajtu ulaznog teksta. Skoro celo vreme program provodi u korisničkom kodu, a ne u operativnom sistemu.

#### Profil parsiranja (`perf record`)

Funkcije iz `perf report` grupisane po poslu:

| Grupa | Funkcije | Udeo |
|---|---|---|
| zauzimanje i oslobađanje memorije | `_int_malloc`, `malloc`, `_int_free`, `cfree`, `malloc_consolidate` | **≈ 49%** |
| parser cJSON-a | `parse_value`, `parse_string`, `buffer_skip_whitespace` | ≈ 19% |
| pretvaranje teksta u broj | `strtod` i njene pomoćne funkcije | ≈ 13% |
| brisanje stabla | `cJSON_Delete` | ≈ 7% |
| prepoznavanje `null`/`true`/`false` | `strncmp` | ≈ 5% |

**Polovina vremena parsiranja odlazi na `malloc` i `free`.** cJSON za svaki čvor stabla i za svaki string (ključ ili vrednost) posebno zauzima memoriju. U mernim podacima to je oko 20 zauzimanja po objektu, odnosno oko 2 miliona po jednom parsiranju. Sam parser je brz. Skupo je pravljenje velikog broja malih objekata u memoriji.

#### Profil ispisa

| Grupa | Funkcije | Udeo |
|---|---|---|
| pisanje brojeva (`sprintf`) | `__printf_buffer`, `__printf_fp_buffer_1`, `__printf_buffer_write`, `__mpn_mul_1`, `_itoa_word`… | ≈ 33% |
| ponovno čitanje broja (`sscanf`) | `__vfscanf_internal`, `strtod` | ≈ 9% |
| cJSON | `print_value`, `ensure`, `print_string_ptr` | ≈ 27% |
| merenje dužine i kopiranje | `strlen`, `memmove` | ≈ 14% |

Pri ispisu `malloc` nije među skupim funkcijama, jer cJSON piše u jedan bafer koji po potrebi povećava (`ensure`). Najskuplji su **brojevi, oko 41%**. Funkcija `print_number` (`cJSON.c:623–629`) svaki broj ispisuje sa `sprintf("%1.15g")`, zatim ga sa `sscanf` čita nazad i proverava da li je dobijen isti broj. Ako nije, ispisuje ga ponovo sa `"%1.17g"`. Tako se čuva tačnost, ali se svaki broj obrađuje dva ili tri puta. Oko 10% vremena odlazi na `strlen`: posle svakog upisa `update_offset` (`cJSON.c:585`) ponovo meri dužinu upisanog teksta.

#### Profil traženja ključa (n = 16 000)

| Funkcija | Udeo |
|---|---|
| `get_object_item` | ≈ 90% |
| `__ctype_tolower_loc` (deo `tolower`) | ≈ 9% |

Skoro celo vreme je u funkciji `get_object_item` (`cJSON.c:1951`), koja prolazi kroz listu članova i poredi ključeve. Funkcija za poređenje bez razlike slova (`case_insensitive_strcmp`) ne vidi se posebno, jer ju je kompajler zbog `-O2` ugradio u `get_object_item`. Ona za svako slovo poziva `tolower`, pa otuda i razlika u brzini prema `CaseSensitive` verziji.

### Mogućnosti poboljšanja

Ovo su zaključci iz profila. Nisu implementirani ni izmereni:
- **parsiranje:** cJSON dozvoljava zamenu alokatora (`cJSON_InitHooks`). Alokator koji memoriju uzima u velikim blokovima (*arena*, *pool*) smanjio bi trošak od oko 49%;
- **ispis:** brži algoritam za ispis brojeva bez ponovnog čitanja i praćenje dužine bez ponovnog pozivanja `strlen`;
- **traženje ključa:** za objekte sa mnogo ključeva heš tabela umesto povezane liste. Za male objekte, koji su najčešći, linearna pretraga je sasvim dovoljna.

### Reprodukcija

```bash
sudo sysctl kernel.perf_event_paranoid=1
./06-perf/run_perf.sh
sudo sysctl kernel.perf_event_paranoid=4
```

Skripta (oko 30 s) proverava dozvolu za perf, prevodi merni program, meri vremena, pokreće `perf stat` i `perf record` za tri scenarija. Rezultati su u `06-perf/rezultati/` (`verzija.txt`, `vremena.txt`, `perf_stat_parse.txt`, `perf_report_parse.txt`, `perf_report_print.txt`, `perf_report_lookup.txt`). Sirovi podaci (`*.data`) ostaju u `build-perf/` i ne čuvaju se u repozitorijumu. Potrebni su `gcc` i perf (paket `linux-tools-generic`). Apsolutna vremena zavise od računara, ali procenti i zaključci treba da ostanu isti.

### Zaključak

- Kod parsiranja polovinu vremena troše `malloc` i `free`, jer cJSON svaki čvor i string zauzima posebno.
- Kod ispisa najviše košta pretvaranje brojeva u tekst (oko 41%), jer se svaki broj radi provere tačnosti ispisuje i ponovo čita.
- Traženje ključa je linearno, pa traženje svih ključeva raste kao O(n²). Verzija bez razlike slova je oko 1,6× sporija zbog `tolower`.
- Nijedan od ovih nalaza nije bag, već posledica namernih izbora (jednostavnost, tačnost, mala potrošnja memorije). perf je pokazao gde bi se optimizacija isplatila.

## Alat 7: CBMC (ograničeno proveravanje modela)

### Cilj

Testovi i fuzzing proveravaju program na **konkretnim** ulazima. Cilj ovog alata je drugačiji: za funkcije JSON Pointer-a iz `cJSON_Utils.c` proveriti zadato svojstvo za **sve** moguće ulaze do zadate dužine, i tako:
- nezavisno, trećom tehnikom (posle jediničnih testova i libFuzzer-a), potvrditi bag 1 u funkciji `decode_pointer_inplace`;
- pokazati da predložena ispravka taj bag uklanja;
- dokazati da je obrnuta operacija, kodiranje JSON Pointer-a, ispravna.

Ovaj alat je rađen na vežbama.

### Kako CBMC radi

CBMC (*C Bounded Model Checker*) prevodi C program u logičku formulu i pomoću SAT rešavača proverava da li postoji izvršavanje u kome neki `assert` pada. Program se pri tome ne pokreće.
- Vrednost koju vrati funkcija bez tela čije ime počinje sa `nondet_` (npr. `nondet_uchar()`) CBMC tretira kao **proizvoljnu**. String čiji su znakovi dobijeni na taj način predstavlja sve moguće stringove odjednom.
- Petlje se odmotavaju najviše zadati broj puta (`--unwind`), zato je provera **ograničena** (*bounded*). Opcija `--unwinding-assertions` proverava da je granica dovoljna, tj. da nijedno izvršavanje nije odsečeno.
- Pored korisničkih `assert`-ova, CBMC na zahtev dodaje i provere memorije: `--bounds-check` (pristup van granica niza) i `--pointer-check` (neispravan pokazivač).
- Ako svojstvo može da bude narušeno, CBMC daje **kontraprimer**: konkretne vrednosti promenljivih (*trace*) koje do toga vode.

| | Testovi (alat 1) | libFuzzer (alat 3) | CBMC |
|---|---|---|---|
| Ulazi | nekoliko, ručno izabranih | milioni, nasumično izmenjenih | **svi** do zadate dužine |
| Rezultat kad nema greške | „nije nađena“ | „nije nađena“ | **dokaz** do granice |
| Dužina ulaza | proizvoljna | proizvoljna | mala (granica) |

Korišćena je verzija **CBMC 5.95.1** (paket u Ubuntu-u 24.04).

### Postupak

Funkcije JSON Pointer-a su `static`, pa se `cJSON_Utils.c` uključuje u fajl sa proverom (`#include "cJSON_Utils.c"`). Kod cJSON-a se ne menja. U obe provere svojstvo je isto: rezultat cJSON-a mora biti jednak rezultatu **ispravne** funkcije napisane direktno po RFC 6901 (`ocekivano`).

| Fajl | Proverava | Svojstvo |
|---|---|---|
| `provera_dekodiranja.c` | `decode_pointer_inplace` (`~1` → `/`, `~0` → `~`) | rezultat jednak ispravnom dekodiranju; stringovi sa neispravnom escape sekvencom (npr. `~2`) se preskaču |
| `provera_dekodiranja.c` uz `-DISPRAVLJENO` | ispravljena kopija iste funkcije | isto |
| `provera_kodiranja.c` | `pointer_encoded_length` + `encode_string_as_pointer` (`/` → `~1`, `~` → `~0`) | memorija zauzeta prema izračunatoj dužini je dovoljna, a rezultat je jednak ispravnom kodiranju |

Proveravaju se svi stringovi dužine do **N = 6** znakova, bilo kojih bajtova.

### Rezultati

| Provera | Rezultat | Svojstva |
|---|---|---|
| dekodiranje, cJSON | **VERIFICATION FAILED** | 1 od 1271 narušeno |
| dekodiranje, ispravljena verzija | VERIFICATION SUCCESSFUL | 0 od 1325 |
| kodiranje, cJSON | VERIFICATION SUCCESSFUL | 0 od 1285 |

#### Dekodiranje: kontraprimer `~0~1~0`

CBMC je, za manje od sekunde, sam pronašao ulaz `~0~1~0`:

| | Rezultat |
|---|---|
| ispravno (RFC 6901) | `~/~` |
| cJSON | `~0~` |

Narušeno je samo korisničko svojstvo (jednakost sa ispravnim rezultatom), a nijedna provera memorije: funkcija ne izlazi van niza, ali daje **pogrešan rezultat**. Kontraprimer pokazuje obe greške u funkciji:
- za `~1` cJSON upisuje `/` u `decoded_string[1]` umesto u `decoded_string[0]`, pa ga sledeći `~0` pregazi;
- obični znakovi se uopšte ne prepisuju na novo mesto, pa na poziciji 1 ostaje stari znak `0`.

Ispravljena verzija se razlikuje u te dve linije (`decoded_string[0] = '/'` i dodata grana `else { decoded_string[0] = string[0]; }`). Za nju CBMC dokazuje da je rezultat ispravan za svaki string do 6 znakova.

#### Kodiranje: dokazano ispravno

Za svaki string do 6 znakova `pointer_encoded_length` izračuna dovoljno memorije, `encode_string_as_pointer` ne piše van nje, a rezultat je jednak ispravnom kodiranju. **Kodiranje u cJSON-u je ispravno, a dekodiranje nije.** Zato patch koji cJSON sam napravi ispravno (ključ `a/b` kao `/a~1b`), sam pogrešno primeni, što je pokazao test 6 iz alata 1.

#### Poređenje nalaza za bag 1

| Alat | Kako je bag nađen | Ulaz |
|---|---|---|
| 1. jedinični testovi | ručno napisan test, posle uvida da je pokrivenost tog koda 0 | `/a~1b` |
| 3. libFuzzer | nasumičnom pretragom uz proveru svojstva (round-trip) | `{"/":{}}` → `{}` |
| 7. CBMC | iscrpnom simboličkom proverom funkcije | `~0~1~0` |

### Ograničenja

- **Granica.** Dokaz važi samo za stringove do 6 znakova. Granica je izabrana tako da obuhvati sve situacije koje funkcije razlikuju: običan znak, `~0`, `~1` i neispravan `~`, zatim escape na početku, u sredini i na kraju, i do tri escape-a zaredom. Sa većim N vreme brzo raste (kodiranje: oko 5 s za N = 6 i oko 45 s za N = 8), jer broj mogućih stringova raste eksponencijalno.
- **Duži ulazi.** Funkcije obrađuju string znak po znak i gledaju samo trenutni i sledeći znak, pa se dugačak string obrađuje kao niz istih malih koraka. To je neformalan argument, ne dokaz. Hipoteza malog opsega (*small scope hypothesis*) kaže da se većina grešaka pokaže već na malim ulazima, a bag 1 se pokazuje već na 3 znaka (`~0a`). Duže ulaze pokrivaju testovi i fuzzing. Potpun dokaz za sve dužine zahtevao bi invarijantu petlje (formalna verifikacija).
- **Obim.** Provereno je samo kodiranje i dekodiranje JSON Pointer-a. Funkcije koje grade i obilaze stablo (npr. `GenerateMergePatch`, bag 2) za CBMC su prevelike, jer bi zahtevale i simbolički model strukture `cJSON` i alokacije.

### Reprodukcija

```bash
./07-cbmc/run_cbmc.sh
```

Skripta (oko 5 s) pokreće tri provere i pravi sažetak, u kome je kontraprimer pretvoren iz ASCII kodova u string. Rezultati su u `07-cbmc/rezultati/` (`verzija.txt`, `dekodiranje_cjson.txt` sa kompletnim trace-om, `dekodiranje_ispravljeno.txt`, `kodiranje_cjson.txt`, `sazetak.txt`). Potreban je paket `cbmc`.

### Zaključak

- CBMC je samostalno, bez ikakvog nagoveštaja ulaza, pronašao kontraprimer za `decode_pointer_inplace` i tako trećom, nezavisnom tehnikom potvrdio bag 1 (CVE-2026-29036).
- Za ispravljenu verziju i za kodiranje JSON Pointer-a CBMC je **dokazao** ispravnost za sve stringove do 6 znakova, uz proveru da nema pristupa van memorije.
- Prednost u odnosu na testove i fuzzing je iscrpnost: rezultat „nema greške“ je dokaz, a ne samo odsustvo nalaza. Cena je ograničenje na male ulaze i male funkcije, pa se CBMC dopunjuje sa testovima i fuzzingom, ne zamenjuje ih.
