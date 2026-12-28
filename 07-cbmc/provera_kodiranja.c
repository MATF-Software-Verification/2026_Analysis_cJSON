/*
 * Alat 7 CBMC - kodiranje
 *
 * Kodiranje je obrnut posao od dekodiranja: "/" postaje "~1", a "~" postaje "~0"
 * cJSON prvo izracuna duzinu rezultata (pointer_encoded_length), zauzme
 * toliko memorije (+1 za '\0') i onda upise rezultat
 *
 * Proveravaju se dva svojstva, za sve stringove duzine do N:
 *   1) upis ne izlazi van zauzete memorije
 *   2) rezultat je jednak ispravnom kodiranju po RFC 6901
 */
#include "cJSON_Utils.c"

#ifndef N
#define N 4
#endif

unsigned char nondet_uchar(void);

/* Ispravno kodiranje po RFC 6901 */
static void ocekivano(const unsigned char *ulaz, unsigned char *izlaz)
{
    int i, j = 0;
    for (i = 0; ulaz[i] != '\0'; i++)
    {
        if (ulaz[i] == '/')      { izlaz[j++] = '~'; izlaz[j++] = '1'; }
        else if (ulaz[i] == '~') { izlaz[j++] = '~'; izlaz[j++] = '0'; }
        else                     { izlaz[j++] = ulaz[i]; }
    }
    izlaz[j] = '\0';
}

int main(void)
{
    unsigned char s[N + 1], ocek[2 * N + 1];
    unsigned char *rezultat;
    size_t duzina;
    int i;

    for (i = 0; i < N; i++)
    {
        s[i] = nondet_uchar();
    }
    s[N] = '\0';

    duzina = pointer_encoded_length(s);
    rezultat = (unsigned char *)malloc(duzina + 1);   /* tacno koliko cJSON zauzima */
    __CPROVER_assume(rezultat != NULL);
    encode_string_as_pointer(rezultat, s);

    ocekivano(s, ocek);
    for (i = 0; i <= 2 * N; i++)
    {
        assert(rezultat[i] == ocek[i]);
        if (ocek[i] == '\0') { break; }
    }
    free(rezultat);
    return 0;
}
