// Ovo su testovi za escape sekvence u JSON Pointer putanjama gde "~1" znaci "/", a "~0" znaci "~"
// Polazna pokrivenost je pokazala da deo funkcije decode_pointer_inplace za '~' nikad nije izvrsen
#include <gtest/gtest.h>
#include <string>
#include "cJSON.h"
#include "cJSON_Utils.h"

static bool IstiJson(const cJSON *a, const cJSON *b) {
    return cJSON_Compare(a, b, 1) != 0;
}

// Funkcija koja mi prevodi JSON u tekst da ako test padne vidim sta je cJSON uradio
static std::string Tekst(const cJSON *json) {
    char *s = cJSON_PrintUnformatted(json);
    std::string rezultat = (s != nullptr) ? s : "NULL";
    cJSON_free(s);
    return rezultat;
}

// Ova funkcija rimeni JSON Patch koji je dat kao tekst na dokument i vrati status
static int PrimeniPatch(cJSON *dokument, const char *patch_tekst) {
    cJSON *patch = cJSON_Parse(patch_tekst);
    int status = cJSONUtils_ApplyPatchesCaseSensitive(dokument, patch);
    cJSON_Delete(patch);
    return status;
}


// Ovaj test je samo kontrolni i on radi
TEST(JsonPointerEscape, AddObicanKljuc) {
    cJSON *dok = cJSON_Parse("{}");
    EXPECT_EQ(PrimeniPatch(dok, "[{\"op\": \"add\", \"path\": \"/ime\", \"value\": 1}]"), 0);

    cJSON *ocekivano = cJSON_Parse("{\"ime\": 1}");
    EXPECT_TRUE(IstiJson(dok, ocekivano));

    cJSON_Delete(ocekivano);
    cJSON_Delete(dok);
}


// Ovaj test je za situaciju kada u kljucu imamo '/' pa je citamo preko putanje "/a~1b" i onradi
TEST(JsonPointerEscape, GetPointerSaTilda1) {
    cJSON *dok = cJSON_Parse("{\"a/b\": 1}");

    cJSON *element = cJSONUtils_GetPointerCaseSensitive(dok, "/a~1b");
    ASSERT_NE(element, nullptr);
    EXPECT_EQ(element->valueint, 1);

    cJSON_Delete(dok);
}

// Dodavanje kljuca sa '/', ovo "/a~1b" treba da napravi kljuc "a/b"
TEST(JsonPointerEscape, AddKljucSaKosomCrtom) {
    cJSON *dok = cJSON_Parse("{}");
    EXPECT_EQ(PrimeniPatch(dok, "[{\"op\": \"add\", \"path\": \"/a~1b\", \"value\": 1}]"), 0);

    cJSON *ocekivano = cJSON_Parse("{\"a/b\": 1}");
    EXPECT_TRUE(IstiJson(dok, ocekivano))
        << "Dobijeno: " << Tekst(dok);

    cJSON_Delete(ocekivano);
    cJSON_Delete(dok);
}


// Dodavanje kljuca sa '~', ovo "/a~0b" treba da napravi kljuc "a~b"
TEST(JsonPointerEscape, AddKljucSaTildom) {
    cJSON *dok = cJSON_Parse("{}");
    EXPECT_EQ(PrimeniPatch(dok, "[{\"op\": \"add\", \"path\": \"/a~0b\", \"value\": 1}]"), 0);

    cJSON *ocekivano = cJSON_Parse("{\"a~b\": 1}");
    EXPECT_TRUE(IstiJson(dok, ocekivano))
        << "Dobijeno: " << Tekst(dok);

    cJSON_Delete(ocekivano);
    cJSON_Delete(dok);
}

// Brisanje kljuca sa '/', ovo"/a~1b" treba da obrise kljuc "a/b"
TEST(JsonPointerEscape, RemoveKljucSaKosomCrtom) {
    cJSON *dok = cJSON_Parse("{\"a/b\": 1}");
    EXPECT_EQ(PrimeniPatch(dok, "[{\"op\": \"remove\", \"path\": \"/a~1b\"}]"), 0);

    cJSON *ocekivano = cJSON_Parse("{}");
    EXPECT_TRUE(IstiJson(dok, ocekivano))
        << "Dobijeno: " << Tekst(dok);

    cJSON_Delete(ocekivano);
    cJSON_Delete(dok);
}


// Ovaj test trreba da proveri da li cJSON ume da napravi patch, primeni ga i ocekuje nesto a dobije pogresan izlaz
TEST(JsonPointerEscape, GenerisanPatchSePrimenjujeNaCilj) {
    cJSON *from = cJSON_Parse("{}");
    cJSON *to   = cJSON_Parse("{\"a/b\": 1}");

    cJSON *patches = cJSONUtils_GeneratePatchesCaseSensitive(from, to);
    ASSERT_NE(patches, nullptr);

    EXPECT_EQ(cJSONUtils_ApplyPatchesCaseSensitive(from, patches), 0);
    EXPECT_TRUE(IstiJson(from, to))
        << "Patch: " << Tekst(patches)
        << "\nDobijeno: " << Tekst(from);

    cJSON_Delete(patches);
    cJSON_Delete(from);
    cJSON_Delete(to);
}