#include "stdio_impl.h"
#include "pthread_impl.h"

#ifdef __GNUC__
__attribute__((__noinline__))
#endif
static int locking_putc(int c, FILE *f)
{
	if (a_cas(&f->lock, 0, MAYBE_WAITERS-1)) __lockfile(f);
	c = putc_unlocked(c, f);
	if (a_swap(&f->lock, 0) & MAYBE_WAITERS)
		__wake(&f->lock, 1, 1);
	return c;
}

static inline int do_putc(int c, FILE *f)
{
	int l = f->lock;
#ifdef MUSL_NS_OPT
	/* Unlocked stream, room in the buffer, not a line-buffered newline:
	 * one test */
	if (ONE_BRANCH((l < 0) & ((unsigned char)c != f->lbf) & (f->wpos != f->wend)))
		return *f->wpos++ = (unsigned char)c;
#endif
	if (l < 0 || l && (l & ~MAYBE_WAITERS) == __pthread_self()->tid)
		return putc_unlocked(c, f);
	return locking_putc(c, f);
}
