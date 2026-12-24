# Razvrstavanje nalaza cppcheck-a (ručna analiza)

Alat: Cppcheck 2.13.0, `--enable=all --inconclusive --std=c89`, fajlovi `cJSON/cJSON.c` i `cJSON/cJSON_Utils.c` (commit `6d9f244`).
Ukupno 92 nalaza (69 style, 19 warning, 2 error, 2 information). Svaka vrsta nalaza je proverena čitanjem koda na prijavljenim linijama.

| Vrsta (`[id]`) | Broj | Nivo | Šta cppcheck tvrdi | Ocena | Obrazloženje |
|---|---|---|---|---|---|
| `unusedFunction` | 58 | style | funkcija se nigde ne poziva | lažna uzbuna | javne funkcije biblioteke (API); pozivaju ih programi korisnika, a cppcheck vidi samo dva fajla biblioteke |
| `nullPointerRedundantCheck` | 17 | warning | „ili je provera na NULL suvišna, ili je moguć NULL pokazivač“ | lažna uzbuna | u `cJSON.c` (14) makro `buffer_at_offset` koristi bafer bez provere, a makro `can_access_at_index` ga kasnije proverava; interne (`static`) funkcije uvek dobijaju ispravan bafer, pa je provera samo odbrambena. U `cJSON_Utils.c:1459, 1463, 1464` pokazivači `from_child`/`to_child` su unutar petlje sigurno različiti od NULL |
| `ctunullpointer` | 1 | warning | moguća dereferenca NULL (`cJSON.c:826`) | lažna uzbuna | isti slučaj kao iznad (bafer u `parse_string`) |
| `invalidFunctionArg` | 2 | error | `sqrt(-1)` nije dozvoljen argument (`cJSON.c:113, 415`) | lažna uzbuna | na Windows-u cJSON namerno definiše `NAN` kao `sqrt(-1.0)` da bi dobio vrednost „nije broj“ |
| `knownConditionTrueFalse` | 1 | style | uslov `(input_end - input_pointer) < 1` je uvek netačan (`cJSON.c:882`) | tačno, bezopasno | unutar petlje `while (input_pointer < input_end)` uslov ne može biti tačan; suvišna (mrtva) provera |
| `uselessAssignmentPtrArg` | 1 | warning | dodela parametru nema efekta (`cJSON.c:3205`) | tačno, bezopasno | u `cJSON_free` linija `object = NULL;` menja samo lokalnu kopiju pokazivača, ne pokazivač pozivaoca |
| `unreadVariable` | 3 | style | vrednost promenljive se ne čita | tačno, stil | `cJSON.c:1598`, `cJSON_Utils.c:1041, 1070` |
| `variableScope` | 2 | style | promenljiva može imati uži opseg | tačno, stil | `cJSON_Utils.c:1041, 1070` |
| `constParameterPointer`, `constVariablePointer` | 5 | style | pokazivač može biti `const` | tačno, stil | bez uticaja na ponašanje |
| `toomanyconfigs`, `checkersReport` | 2 | information | obaveštenja o radu alata | — | nisu nalazi u kodu |

**Ukupno:** 78 lažnih uzbuna, 12 tačnih ali bezopasnih nalaza (stil i suvišan kod), 2 obaveštenja, **0 stvarnih bagova**.

**Promašaji:** cppcheck ne prijavljuje nijedno od 6 mesta u `cJSON_Utils.c` gde se rezultat `cJSON_malloc` koristi bez provere (234, 243, 1122 ×2, 1188, 1248), koja su lažni `malloc`, Valgrind i sanitizeri pokazali kao stvarne padove. Minimalan primer (`05-cppcheck/eksperiment_malloc.c`, običan `malloc` pa odmah upis) pokazuje da cppcheck 2.13 tu vrstu greške ne prijavljuje ni za standardni `malloc` (uključeno 113 od 592 provere).

## Poređenje sa drugim statičkim analizatorima

Isti fajlovi i isti minimalni primer provereni su sa još dva statička analizatora iz LLVM projekta (verzija 18):

| Analizator | Upozorenja ukupno | Minimalan primer (`malloc` pa upis) | 6 mesta pada u `cJSON_Utils.c` |
|---|---|---|---|
| cppcheck 2.13 | 92 | ništa | ništa |
| Clang Static Analyzer (`clang --analyze`) | 0 | ništa | ništa |
| clang-tidy (`clang-analyzer-*`, `bugprone-*`, `cert-*`) | 27 | ništa | 4 od 6 linija (234, 1122, 1188, 1248), ali kao `cert-err33-c` |

`cert-err33-c` prijavljuje ignorisanu povratnu vrednost funkcije `sprintf`, a ne neproveren rezultat `cJSON_malloc`. Nalaz se poklapa sa linijama pada samo zato što se pad dešava unutar `sprintf`-a: linija 243 (upis bez `sprintf`-a) nije prijavljena, linija 1203 (`sprintf` bez pada) jeste, a minimalni primer bez `sprintf`-a ne daje nijedno upozorenje. Provera povratne vrednosti `sprintf`-a ne bi sprečila pad, jer program padne pre nego što `sprintf` vrati vrednost.

**Zaključak:** nijedan od tri statička analizatora ne prepoznaje neproveren rezultat alokacije. To je svojstvo pristupa (alati pretpostavljaju da alokacija uspeva, da ne bi prijavljivali upozorenje na svakom `malloc`-u), a ne mana jednog alata.
