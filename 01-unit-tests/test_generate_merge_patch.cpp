// Ovo su testovi za cJSONUtils_GenerateMergePatch (obicna verzija, NE razlikuje velika i mala slova).
// Sumnja: kljucevi se sortiraju bez razlike slova, a porede sa strcmp (koji razlikuje slova),
// pa poredjenje "dva prsta" kroz sortirane kljuceve moze da se razidje.
#include <gtest/gtest.h>
#include <string>
#include "cJSON.h"
#include "cJSON_Utils.h"

static bool IstiJson(const cJSON *a, const cJSON *b) {
    return cJSON_Compare(a, b, 1) != 0;
}

static std::string Tekst(const cJSON *json) {
    char *s = cJSON_PrintUnformatted(json);
    std::string rezultat = (s != nullptr) ? s : "NULL";
    cJSON_free(s);
    return rezultat;
}


// Samo kontrolni test kada su sve mala slova
TEST(GenerateMergePatch, ObicnaIzmenaRadi) {
    cJSON *from = cJSON_Parse("{\"a\": 1, \"b\": 2}");
    cJSON *to   = cJSON_Parse("{\"a\": 1, \"b\": 3}");

    cJSON *patch = cJSONUtils_GenerateMergePatch(from, to);
    ASSERT_NE(patch, nullptr);

    cJSON *ocekivano = cJSON_Parse("{\"b\": 3}");
    EXPECT_TRUE(IstiJson(patch, ocekivano)) << "Patch: " << Tekst(patch);

    cJSON_Delete(ocekivano);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// Ovaj test proverava da su 'a' i 'A' ista slova
TEST(GenerateMergePatch, MaloIVelikoSlovoNijeIzmena) {
    cJSON *from = cJSON_Parse("{\"a\": 1}");
    cJSON *to   = cJSON_Parse("{\"A\": 1}");

    cJSON *patch = cJSONUtils_GenerateMergePatch(from, to);
    EXPECT_EQ(patch, nullptr) << "Patch: " << Tekst(patch);

    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// Ovaj test proverava  da se nece dirati kljuc koji je ostao isti
TEST(GenerateMergePatch, NepromenjenKljucNijeUPatchu) {
    cJSON *from = cJSON_Parse("{\"a\": 1, \"C\": 1}");
    cJSON *to   = cJSON_Parse("{\"B\": 1, \"C\": 1}");

    cJSON *patch = cJSONUtils_GenerateMergePatch(from, to);
    ASSERT_NE(patch, nullptr);

    cJSON *ocekivano = cJSON_Parse("{\"B\": 1, \"a\": null}");
    EXPECT_TRUE(IstiJson(patch, ocekivano)) << "Patch: " << Tekst(patch);

    cJSON_Delete(ocekivano);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// Nadovezuje se na prethodni bag gde proevrava da podaci nestaju
TEST(GenerateMergePatch, PrimenaPatchaNeGubiPodatke) {
    cJSON *from = cJSON_Parse("{\"a\": 1, \"C\": 1}");
    cJSON *to   = cJSON_Parse("{\"B\": 1, \"C\": 1}");

    cJSON *patch = cJSONUtils_GenerateMergePatch(from, to);
    ASSERT_NE(patch, nullptr);

    cJSON *rezultat = cJSONUtils_MergePatch(cJSON_Duplicate(from, 1), patch);
    ASSERT_NE(rezultat, nullptr);
    EXPECT_TRUE(IstiJson(rezultat, to))
        << "Patch: " << Tekst(patch)
        << "\nDobijeno: " << Tekst(rezultat);

    cJSON_Delete(rezultat);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// Test proverava sta se desi kad primenimo izmene za nesto sto se nije promenilo da podaatak mora ostati
TEST(GenerateMergePatch, MaloIVelikoSlovoNeBriseKljuc) {
    cJSON *from = cJSON_Parse("{\"a\": 1}");
    cJSON *to   = cJSON_Parse("{\"A\": 1}");

    cJSON *patch = cJSONUtils_GenerateMergePatch(from, to);

    cJSON *rezultat = cJSON_Duplicate(from, 1);
    if (patch != nullptr) {
        rezultat = cJSONUtils_MergePatch(rezultat, patch);
    }
    ASSERT_NE(rezultat, nullptr);
    EXPECT_TRUE(cJSON_Compare(rezultat, to, 0))
        << "Patch: " << Tekst(patch)
        << "\nDobijeno: " << Tekst(rezultat);

    cJSON_Delete(rezultat);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}