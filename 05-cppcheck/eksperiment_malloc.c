#include <stdlib.h>
/* Isti obrazac kao u cJSON_Utils.c:242-243: malloc bez provere pa odmah upis */
void primer(void)
{
    char *p = malloc(10);
    p[0] = '/';
    free(p);
}
