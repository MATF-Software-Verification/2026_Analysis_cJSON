// Ovde su testovi otpornosti na nedostatak memorije gde koristim tehniku ubrizgavanja gresaka sa vezbi
// I moguce je da zamenim malloc/free svojim funkcijama uz pomoc cJSON_InitHooks
// Lazni malloc daje memoriju normalno osim jedne izabrane alokacije kada vrati NULL 
// Onda redom isprobam svaku tacku na kojoj alokacija moze da otkaze i proverim dve stvari:
//   1) da program ne padne
//   2) da ne curi memorija
#include <gtest/gtest.h>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include "cJSON.h"
#include "cJSON_Utils.h"


static bool g_ukljucen  = false;  // da li lazni malloc trenutno broji i sme da otkaze
static int  g_poziv     = 0;      // koliko alokacija je trazeno dok je ukljucen
static int  g_otkazi_na = -1;     // redni broj alokacije koja otkazuje (-1 = nijedna)
static long g_zauzeto   = 0;      // koliko blokova memorije je trenutno zauzeto

// fja ce nam vratiti pokazivac na memoriju bas kao pravi malloc
static void *LazniMalloc(size_t velicina) {
    if (g_ukljucen) {
        int ovaj_poziv = g_poziv;
        g_poziv++;
        if (ovaj_poziv == g_otkazi_na) {    // ako je ovaj poziv bas onaj na kom treba da otkaze
            return nullptr;  // kazi namerno da nema memorije
        }
    }
    void *p = malloc(velicina);
    if (p != nullptr) {
        g_zauzeto++;
    }
    return p;
}

// ova fja mi otkriva curenje jer moraju malloc i free da se poklope brojcano a ako je g_zauzeto != 0 onda je problem
static void LazniFree(void *p) {
    if (p != nullptr) {
        g_zauzeto--;
    }
    free(p);
}

static void Ukljuci(int otkazi_na) {
    g_poziv = 0;
    g_otkazi_na = otkazi_na;
    g_ukljucen = true;
}

static void Iskljuci() {
    g_ukljucen = false;
}

// Scenario je mali deo koda za test: pripremi ulaz, Ukljuci(n), pozovi funkciju, Iskljuci(), pocisti
using Scenario = std::function<void(int)>;

enum class Ishod { Uredno, Curenje, Pad };

// Scenario se pokrece u posebnom procesu da pad ne bi srusio ceo test-program
static Ishod PokreniUZasebnomProcesu(const Scenario &scenario, int otkazi_na) {
    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid == 0) {
        // ovde se izvrsava scenario sa laznim malloc-om
        cJSON_Hooks hooks = {LazniMalloc, LazniFree};
        cJSON_InitHooks(&hooks);
        g_zauzeto = 0;
        scenario(otkazi_na);
        exit(g_zauzeto == 0 ? 0 : 3);  // 0 - sve oslobodjeno, 3 - curenje
    }
    // ceka dete i gleda kako se zavrsilo
    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFSIGNALED(status)) {
        return Ishod::Pad;  
    }
    return (WEXITSTATUS(status) == 0) ? Ishod::Uredno : Ishod::Curenje;
}

// Pre svega moramo da znamo koliko puta je fja trazila memoriju jer su sve to potencijalne tacke otkaza
static int BrojAlokacija(const Scenario &scenario) {
    cJSON_Hooks hooks = {LazniMalloc, LazniFree};
    cJSON_InitHooks(&hooks);
    scenario(-1);
    int broj = g_poziv;
    cJSON_InitHooks(nullptr);  // resetujemo da se koriste ugradjeni malloc i free
    return broj;
}

// Redom pusti da otkaze 1., 2., 3., ... alokacija i zabelezi gde ima padova i curenja.
static void ProveriSveTackeOtkaza(const Scenario &scenario) {
    int ukupno = BrojAlokacija(scenario);
    ASSERT_GT(ukupno, 0);

    std::string padovi;
    std::string curenja;
    for (int n = 0; n < ukupno; n++) {
        Ishod ishod = PokreniUZasebnomProcesu(scenario, n);
        if (ishod == Ishod::Pad) {
            padovi += " #" + std::to_string(n);
        } else if (ishod == Ishod::Curenje) {
            curenja += " #" + std::to_string(n);
        }
    }
    EXPECT_TRUE(padovi.empty())
        << "Program pada kad otkaze alokacija:" << padovi << " (od ukupno " << ukupno << ")";
    EXPECT_TRUE(curenja.empty())
        << "Memorija curi kad otkaze alokacija:" << curenja << " (od ukupno " << ukupno << ")";
}

// Sada idu testovi, iznad su pomocne funckije

TEST(MallocOtkaz, Parse) {
    ProveriSveTackeOtkaza([](int n) {

        Ukljuci(n);
        cJSON *json = cJSON_Parse("{\"a\": [1, 2, {\"b\": \"x\"}], \"c\": true}");
        Iskljuci();

        cJSON_Delete(json);
    });
}

TEST(MallocOtkaz, Print) {
    ProveriSveTackeOtkaza([](int n) {
        cJSON *json = cJSON_Parse("{\"a\": [1, 2, 3], \"s\": \"tekst\"}");

        Ukljuci(n);
        char *tekst = cJSON_Print(json);
        Iskljuci();
        
        cJSON_free(tekst);
        cJSON_Delete(json);
    });
}

TEST(MallocOtkaz, FindPointerFromObjectTo) {
    ProveriSveTackeOtkaza([](int n) {
        cJSON *objekat = cJSON_Parse("{\"k\": [1]}");
        cJSON *cilj = cJSON_GetArrayItem(cJSON_GetObjectItem(objekat, "k"), 0);

        Ukljuci(n);
        char *putanja = cJSONUtils_FindPointerFromObjectTo(objekat, cilj);
        Iskljuci();

        cJSON_free(putanja);
        cJSON_Delete(objekat);
    });
}

TEST(MallocOtkaz, GeneratePatches) {
    ProveriSveTackeOtkaza([](int n) {
        cJSON *from = cJSON_Parse("{\"a\": 1, \"x\": [1, 2]}");
        cJSON *to   = cJSON_Parse("{\"b\": 2, \"x\": [1, 3]}");

        Ukljuci(n);
        cJSON *patches = cJSONUtils_GeneratePatchesCaseSensitive(from, to);
        Iskljuci();

        cJSON_Delete(patches);
        cJSON_Delete(from);
        cJSON_Delete(to);
    });
}

TEST(MallocOtkaz, ApplyPatches) {
    ProveriSveTackeOtkaza([](int n) {
        cJSON *dok = cJSON_Parse("{\"a\": 1}");
        cJSON *patches = cJSON_Parse(
            "[{\"op\": \"add\", \"path\": \"/b\", \"value\": 2},"
            " {\"op\": \"remove\", \"path\": \"/a\"}]");

        Ukljuci(n);
        cJSONUtils_ApplyPatchesCaseSensitive(dok, patches);
        Iskljuci();

        cJSON_Delete(patches);
        cJSON_Delete(dok);
    });
}

TEST(MallocOtkaz, GenerateMergePatch) {
    ProveriSveTackeOtkaza([](int n) {
        cJSON *from = cJSON_Parse("{\"a\": 1, \"b\": {\"c\": 1}}");
        cJSON *to   = cJSON_Parse("{\"a\": 2, \"b\": {\"d\": 1}}");

        Ukljuci(n);
        cJSON *patch = cJSONUtils_GenerateMergePatchCaseSensitive(from, to);
        Iskljuci();

        cJSON_Delete(patch);
        cJSON_Delete(from);
        cJSON_Delete(to);
    });
}