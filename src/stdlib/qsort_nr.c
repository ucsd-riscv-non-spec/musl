#ifdef MUSL_NS_OPT
#define _BSD_SOURCE
#include <stdlib.h>

typedef int (*cmpfun)(const void *, const void *);

void __qsort(void *, size_t, size_t, cmpfun);

void qsort(void *base, size_t nel, size_t width, cmpfun cmp)
{
	__qsort(base, nel, width, cmp);
}
#else
#define _BSD_SOURCE
#include <stdlib.h>

typedef int (*cmpfun)(const void *, const void *);

static int wrapper_cmp(const void *v1, const void *v2, void *cmp)
{
	return ((cmpfun)cmp)(v1, v2);
}

void qsort(void *base, size_t nel, size_t width, cmpfun cmp)
{
	__qsort_r(base, nel, width, wrapper_cmp, (void *)cmp);
}
#endif
