// libFuzzer harness: JSON Merge Patch 
// Ulaz fuzzera se deli na dva JSON-a: from i to
// Svojstvo koje mora da vazi: GenerateMergePatch(from, to) primenjen na from
// mora da da dokument jednak to, kada se poredi bez razlike velikih i malih slova
#include <cstdint>
#include <cstdlib>
#include <string>
#include <strings.h>
#include "cJSON.h"
#include "cJSON_Utils.h"

// Kljucevi koji se razlikuju samo u velikim/malim slovima su za ovu verziju isti kljuc,
// pa takve ulaze preskacem jer za takav JSON nije jasno ni sta je "tacan" rezultat
// pa bi fuzzer prijavljivao lazne nalaze
static bool ImaDupliraneKljuceve(const cJSON *json) {
    if (json == nullptr) return false;
    for (const cJSON *a = json->child; a != nullptr; a = a->next) {
        if (cJSON_IsObject(json)) {
            for (const cJSON *b = a->next; b != nullptr; b = b->next) {
                if (strcasecmp(a->string, b->string) == 0) return true;
            }
        }
        if (ImaDupliraneKljuceve(a)) return true;
    }
    return false;
}

// Merge Patch po standardu ne moze da izrazi vrednost null u ciljnom dokumentu
// jer null znaci obrisi pa takve ulaze preskacem
static bool ImaNull(const cJSON *json) {
    if (json == nullptr) return false;
    if (cJSON_IsNull(json)) return true;
    for (const cJSON *c = json->child; c != nullptr; c = c->next) {
        if (ImaNull(c)) return true;
    }
    return false;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    std::string ulaz(reinterpret_cast<const char *>(data), size);
    size_t novi_red = ulaz.find('\n');
    if (novi_red == std::string::npos) return 0;

    cJSON *from = cJSON_Parse(ulaz.substr(0, novi_red).c_str());
    cJSON *to   = cJSON_Parse(ulaz.substr(novi_red + 1).c_str());
    if (from == nullptr || to == nullptr || !cJSON_IsObject(from) || !cJSON_IsObject(to) ||
        ImaDupliraneKljuceve(from) || ImaDupliraneKljuceve(to) || ImaNull(to)) {
        cJSON_Delete(from);
        cJSON_Delete(to);
        return 0;
    }

    cJSON *patch = cJSONUtils_GenerateMergePatch(from, to);
    cJSON *rezultat = cJSON_Duplicate(from, 1);
    if (patch != nullptr) {
        rezultat = cJSONUtils_MergePatch(rezultat, patch);
    }

    bool ispravno = cJSON_Compare(rezultat, to, 0);

    cJSON_Delete(rezultat);
    cJSON_Delete(patch);
    cJSON_Delete(from);
    cJSON_Delete(to);

    if (!ispravno) {
        abort();
    }
    return 0;
}