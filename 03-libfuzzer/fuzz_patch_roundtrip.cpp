// libFuzzer harness: JSON Patch
// Ulaz fuzzera se deli na dva JSON-a: from i to
// Svojstvo koje mora da vazi: ako cJSON napravi patch od from ka to 
// i primeni ga na from mora da se dobije tacno to
// Ako svojstvo ne vazi, pozivamo abort() i fuzzer prijavljuje nalaz
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include "cJSON.h"
#include "cJSON_Utils.h"

// Proveravam da li neki objekat ima dva kljuca sa istim imenom posto
// takve ulaze preskacemo jer za takav JSON nije jasno ni sta je "tacan" rezultat
// pa bi fuzzer prijavljivao lazne nalaze
static bool ImaDupliraneKljuceve(const cJSON *json) {
    if (json == nullptr) return false;
    for (const cJSON *a = json->child; a != nullptr; a = a->next) {
        if (cJSON_IsObject(json)) {
            for (const cJSON *b = a->next; b != nullptr; b = b->next) {
                if (strcmp(a->string, b->string) == 0) return true;
            }
        }
        if (ImaDupliraneKljuceve(a)) return true;
    }
    return false;
}

// extern C da C++ ne menja ime funckije jer inace interno menja
// Ovu fju libFuzzer poziva milion puta
extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    std::string ulaz(reinterpret_cast<const char *>(data), size);
    size_t novi_red = ulaz.find('\n');
    if (novi_red == std::string::npos) return 0;
 
    cJSON *from = cJSON_Parse(ulaz.substr(0, novi_red).c_str());
    cJSON *to   = cJSON_Parse(ulaz.substr(novi_red + 1).c_str());
    if (from == nullptr || to == nullptr || !cJSON_IsObject(from) || !cJSON_IsObject(to) ||
        ImaDupliraneKljuceve(from) || ImaDupliraneKljuceve(to)) {
        cJSON_Delete(from);
        cJSON_Delete(to);
        return 0;  
    }
 
    cJSON *patches = cJSONUtils_GeneratePatchesCaseSensitive(from, to);
    cJSON *rezultat = cJSON_Duplicate(from, 1);
    int status = cJSONUtils_ApplyPatchesCaseSensitive(rezultat, patches);
 
    bool ispravno = (status == 0) && cJSON_Compare(rezultat, to, 1);
 
    cJSON_Delete(rezultat);
    cJSON_Delete(patches);
    cJSON_Delete(from);
    cJSON_Delete(to);
 
    if (!ispravno) {
        abort();  // patch primenjen na from ne daje to
    }
    return 0;
}