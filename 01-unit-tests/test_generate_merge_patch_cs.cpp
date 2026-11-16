// Testovi su namenjei za funkciju cJSONUtils_GenerateMergePatchCaseSensitive
// Jer je polazna pokrivenost je pokazala da ovu funkciju ne poziva nijedan postojeci test
#include <gtest/gtest.h>
#include "cJSON.h"
#include "cJSON_Utils.h"

// Pomocna funkcija koja ce da poredi dva JSON-a i razlikuje velika i mala slova u kljucevima
static bool IstiJson(const cJSON *a, const cJSON *b) {
    return cJSON_Compare(a, b, 1) != 0;
}

// Jedna vrednost se menja, jedna se dodaje.
TEST(GenerateMergePatchCS, MenjaIDodajeVrednost) {
    cJSON *from = cJSON_Parse("{\"a\": 1, \"b\": 2}");
    cJSON *to   = cJSON_Parse("{\"a\": 1, \"b\": 3, \"c\": 4}");
    ASSERT_NE(from, nullptr);
    ASSERT_NE(to, nullptr);

    cJSON *patch = cJSONUtils_GenerateMergePatchCaseSensitive(from, to);
    ASSERT_NE(patch, nullptr);

    cJSON *ocekivano = cJSON_Parse("{\"b\": 3, \"c\": 4}");
    EXPECT_TRUE(IstiJson(patch, ocekivano));

    cJSON_Delete(ocekivano);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// Kljuc koji postoji u from a ne postoji u to dobija vrednost null
TEST(GenerateMergePatchCS, UklonjenKljucDobijaNull) {
    cJSON *from = cJSON_Parse("{\"a\": 1, \"b\": 2}");
    cJSON *to   = cJSON_Parse("{\"a\": 1}");

    cJSON *patch = cJSONUtils_GenerateMergePatchCaseSensitive(from, to);
    ASSERT_NE(patch, nullptr);

    cJSON *ocekivano = cJSON_Parse("{\"b\": null}");
    EXPECT_TRUE(IstiJson(patch, ocekivano));

    cJSON_Delete(ocekivano);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// Ako nema razlike funkcija vraca NULL
TEST(GenerateMergePatchCS, IstiObjektiVracajuNull) {
    cJSON *from = cJSON_Parse("{\"a\": 1, \"b\": \"x\"}");
    cJSON *to   = cJSON_Parse("{\"a\": 1, \"b\": \"x\"}");

    cJSON *patch = cJSONUtils_GenerateMergePatchCaseSensitive(from, to);
    EXPECT_EQ(patch, nullptr);

    cJSON_Delete(patch); 
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// "ime" i "Ime" su razliciti kljucevi
TEST(GenerateMergePatchCS, RazlikujeVelikaIMalaSlova) {
    cJSON *from = cJSON_Parse("{\"ime\": 1}");
    cJSON *to   = cJSON_Parse("{\"Ime\": 1}");

    cJSON *patch = cJSONUtils_GenerateMergePatchCaseSensitive(from, to);
    ASSERT_NE(patch, nullptr);

    cJSON *ocekivano = cJSON_Parse("{\"Ime\": 1, \"ime\": null}");
    EXPECT_TRUE(IstiJson(patch, ocekivano));

    cJSON_Delete(ocekivano);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}

// Primena generisanog patch-a na from 
TEST(GenerateMergePatchCS, PrimenaPatchaDajeCilj) {
    cJSON *from = cJSON_Parse("{\"a\": 1, \"b\": {\"x\": 1}, \"c\": [1, 2]}");
    cJSON *to   = cJSON_Parse("{\"a\": 2, \"b\": {\"y\": 2}, \"d\": true}");

    cJSON *patch = cJSONUtils_GenerateMergePatchCaseSensitive(from, to);
    ASSERT_NE(patch, nullptr);

    // MergePatch menja svoj prvi argument i vraca novi pokazivac, zato radimo nad kopijom
    cJSON *kopija   = cJSON_Duplicate(from, 1);
    cJSON *rezultat = cJSONUtils_MergePatchCaseSensitive(kopija, patch);
    ASSERT_NE(rezultat, nullptr);
    EXPECT_TRUE(IstiJson(rezultat, to));

    cJSON_Delete(rezultat);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);
}