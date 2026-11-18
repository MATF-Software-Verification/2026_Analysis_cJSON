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