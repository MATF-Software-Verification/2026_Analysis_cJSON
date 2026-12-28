/*
 * Alat 7 CBMC
 *
 * decode_pointer_inplace dekodira jedan deo JSON Pointer-a:
 *   "~1" treba da postane "/", a "~0" treba da postane "~"
 * Funkcija je static, pa se ceo cJSON_Utils.c ukljucuje u ovaj fajl
 *
 * Ideja: string duzine do N je "proizvoljan" - CBMC razmatra sve
 * moguce vrednosti odjednom. Rezultat cJSON-a se poredi sa ispravnim
 * dekodiranjem (funkcija ocekivano).
 * Ako postoji string za koji se razlikuju, CBMC prijavljuje FAILURE
 * i ispisuje taj string.
 *
 * Ako je definisano ISPRAVLJENO, umesto cJSON-ove funkcije proverava se
 * ispravljena verzija (provera da bi ispravka resila problem).
 */
#include "cJSON_Utils.c"

#ifndef N
#define N 4
#endif

unsigned char nondet_uchar(void);

/* Ispravno dekodiranje po RFC 6901. Vraca 0 ako string sadrzi neispravnu
 * escape sekvencu (npr. "~2"); takve stringove ne proveravamo. */
static int ocekivano(const unsigned char *ulaz, unsigned char *izlaz)
{
    int i, j = 0;
    for (i = 0; ulaz[i] != '\0'; i++)
    {
        if (ulaz[i] == '~')
        {
            if (ulaz[i + 1] == '0')      { izlaz[j++] = '~'; }
            else if (ulaz[i + 1] == '1') { izlaz[j++] = '/'; }
            else                         { return 0; }
            i++;
        }
        else
        {
            izlaz[j++] = ulaz[i];
        }
    }
    izlaz[j] = '\0';
    return 1;
}

#ifdef ISPRAVLJENO
/* Ispravljena verzija */
static void dekodiraj(unsigned char *string)
{
    unsigned char *decoded_string = string;
    if (string == NULL) { return; }
    for (; *string; (void)decoded_string++, string++)
    {
        if (string[0] == '~')
        {
            if (string[1] == '0')      { decoded_string[0] = '~'; }
            else if (string[1] == '1') { decoded_string[0] = '/'; }
            else                       { return; }
            string++;
        }
        else
        {
            decoded_string[0] = string[0];
        }
    }
    decoded_string[0] = '\0';
}
#else
#define dekodiraj decode_pointer_inplace
#endif

int main(void)
{
    unsigned char s[N + 1], original[N + 1], ocek[N + 1];
    int i;

    /* proizvoljan string duzine do N (bilo koji bajtovi, kraj na '\0') */
    for (i = 0; i < N; i++)
    {
        s[i] = nondet_uchar();
        original[i] = s[i];
    }
    s[N] = '\0';
    original[N] = '\0';

    if (!ocekivano(original, ocek))
    {
        return 0;   /* neispravna escape sekvenca - ne proveravamo */
    }

    dekodiraj(s);

    /* rezultat mora biti jednak ispravnom dekodiranju */
    for (i = 0; i <= N; i++)
    {
        assert(s[i] == ocek[i]);
        if (ocek[i] == '\0') { break; }
    }
    return 0;
}
