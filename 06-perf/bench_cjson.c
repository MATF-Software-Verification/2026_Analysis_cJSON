/*
 * Program za merenje performansi cJSON-a (alat 6: perf).
 * Pokretanje:  ./bench_cjson <scenario> <n>
 *   parse   n  - napravi JSON niz od n objekata (kao tekst) i 20 puta ga parsira (cJSON_Parse + cJSON_Delete)
 *   print   n  - isti niz parsira jednom, pa 20 puta ispise (cJSON_PrintUnformatted)
 *   lookup  n  - objekat sa n kljuceva; svaki kljuc trazi jednom sa cJSON_GetObjectItem (bez razlike slova)
 *   lookupcs n - isto, ali sa cJSON_GetObjectItemCaseSensitive
 * Na kraju ispise vreme merenog dela u milisekundama.
 */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"

static double sada_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

/* Tekst JSON niza od n objekata, npr. {"id":7,"ime":"korisnik_7","grad":"Beograd","aktivan":true,"ocene":[7,8,9,10],"prosek":8.5} */
static char *napravi_niz(int n)
{
    size_t kapacitet = (size_t)n * 120 + 16, duzina = 0;
    char *s = malloc(kapacitet);
    int i;
    if (s == NULL) { perror("malloc"); exit(1); }
    s[duzina++] = '[';
    for (i = 0; i < n; i++) {
        duzina += (size_t)sprintf(s + duzina,
            "%s{\"id\":%d,\"ime\":\"korisnik_%d\",\"grad\":\"Beograd\",\"aktivan\":%s,"
            "\"ocene\":[%d,%d,%d,%d],\"prosek\":%d.5}",
            i ? "," : "", i, i, (i % 2) ? "true" : "false",
            6 + i % 5, 7 + i % 4, 8 + i % 3, 10, 6 + i % 4);
    }
    s[duzina++] = ']';
    s[duzina] = '\0';
    return s;
}

/* Objekat sa n kljuceva "kljuc_0" ... "kljuc_(n-1)" */
static cJSON *napravi_objekat(int n)
{
    cJSON *o = cJSON_CreateObject();
    char ime[32];
    int i;
    for (i = 0; i < n; i++) {
        sprintf(ime, "kljuc_%d", i);
        cJSON_AddNumberToObject(o, ime, i);
    }
    return o;
}

int main(int argc, char **argv)
{
    const char *scenario;
    int n, i, ponavljanja = 20;
    double pocetak, kraj;
    long kontrola = 0;   /* da kompajler ne bi izbacio "beskoristan" posao */

    if (argc != 3) {
        fprintf(stderr, "Upotreba: %s parse|print|lookup|lookupcs n\n", argv[0]);
        return 1;
    }
    scenario = argv[1];
    n = atoi(argv[2]);

    if (strcmp(scenario, "parse") == 0) {
        char *tekst = napravi_niz(n);
        pocetak = sada_ms();
        for (i = 0; i < ponavljanja; i++) {
            cJSON *koren = cJSON_Parse(tekst);
            kontrola += (koren != NULL);
            cJSON_Delete(koren);
        }
        kraj = sada_ms();
        printf("parse n=%d (%lu bajtova teksta), %d puta: %.1f ms\n", n, (unsigned long)strlen(tekst), ponavljanja, kraj - pocetak);
        free(tekst);
    } else if (strcmp(scenario, "print") == 0) {
        char *tekst = napravi_niz(n);
        cJSON *koren = cJSON_Parse(tekst);
        pocetak = sada_ms();
        for (i = 0; i < ponavljanja; i++) {
            char *ispis = cJSON_PrintUnformatted(koren);
            kontrola += (long)strlen(ispis);
            cJSON_free(ispis);
        }
        kraj = sada_ms();
        printf("print n=%d, %d puta: %.1f ms\n", n, ponavljanja, kraj - pocetak);
        cJSON_Delete(koren);
        free(tekst);
    } else if (strcmp(scenario, "lookup") == 0 || strcmp(scenario, "lookupcs") == 0) {
        int cs = strcmp(scenario, "lookupcs") == 0;
        cJSON *o = napravi_objekat(n);
        char ime[32];
        pocetak = sada_ms();
        for (i = 0; i < n; i++) {
            cJSON *e;
            sprintf(ime, "kljuc_%d", i);
            e = cs ? cJSON_GetObjectItemCaseSensitive(o, ime) : cJSON_GetObjectItem(o, ime);
            kontrola += (long)e->valuedouble;
        }
        kraj = sada_ms();
        printf("%s n=%d (svaki kljuc jednom): %.1f ms\n", scenario, n, kraj - pocetak);
        cJSON_Delete(o);
    } else {
        fprintf(stderr, "Nepoznat scenario: %s\n", scenario);
        return 1;
    }
    fprintf(stderr, "(kontrola: %ld)\n", kontrola);
    return 0;
}
