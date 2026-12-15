#define _BSD_SOURCE
#include <stdlib.h>

typedef int (*cmpfun)(const void *, const void *);

void __qsort(void *, size_t, size_t, cmpfun);

void qsort(void *base, size_t nel, size_t width, cmpfun cmp)
{
	__qsort(base, nel, width, cmp);
}
