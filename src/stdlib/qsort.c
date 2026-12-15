/* Copyright (C) 2011 by Lynn Ochs
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#ifdef MUSL_NS_OPT
#define _BSD_SOURCE
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef int (*cmpfun)(const void *, const void *, void *);
typedef int (*cmpfun2)(const void *, const void *);
typedef uint32_t u32_alias __attribute__((__may_alias__));
typedef uint64_t u64_alias __attribute__((__may_alias__));

#ifndef QSORT_CUTOFF
#define QSORT_CUTOFF 12
#endif

static void swap_elem(unsigned char *a, unsigned char *b, size_t width,
                      int fast)
{
	unsigned char tmp[256];
	size_t n;
	u32_alias x32;
	u64_alias x64;

	if (a == b) return;
	if (fast == 4) {
		x32 = *(u32_alias *)a;
		*(u32_alias *)a = *(u32_alias *)b;
		*(u32_alias *)b = x32;
		return;
	}
	if (fast == 8) {
		x64 = *(u64_alias *)a;
		*(u64_alias *)a = *(u64_alias *)b;
		*(u64_alias *)b = x64;
		return;
	}
	if (fast == 16) {
		x64 = *(u64_alias *)a;
		*(u64_alias *)a = *(u64_alias *)b;
		*(u64_alias *)b = x64;
		x64 = *(u64_alias *)(a + 8);
		*(u64_alias *)(a + 8) = *(u64_alias *)(b + 8);
		*(u64_alias *)(b + 8) = x64;
		return;
	}

	while (width) {
		n = width < sizeof(tmp) ? width : sizeof(tmp);
		memcpy(tmp, a, n);
		memcpy(a, b, n);
		memcpy(b, tmp, n);
		a += n;
		b += n;
		width -= n;
	}
}

static void insertion_sort(unsigned char *base, size_t nel, size_t width,
                           cmpfun cmp, void *arg, int fast)
{
	size_t i;
	unsigned char *p;

	for (i = 1; i < nel; i++) {
		p = base + i * width;
		while (p != base && cmp(p - width, p, arg) > 0) {
			swap_elem(p - width, p, width, fast);
			p -= width;
		}
	}
}

static void sift_down(unsigned char *base, size_t nel, size_t width,
                      size_t root, cmpfun cmp, void *arg, int fast)
{
	size_t child;
	unsigned char *r = base + root * width;
	unsigned char *c;

	while (root <= (nel - 2) / 2) {
		child = root * 2 + 1;
		c = base + child * width;
		if (child + 1 < nel &&
		    cmp(c, c + width, arg) < 0) {
			child++;
			c += width;
		}
		if (cmp(r, c, arg) >= 0)
			return;
		swap_elem(r, c, width, fast);
		root = child;
		r = c;
	}
}

static void heapsort(unsigned char *base, size_t nel, size_t width,
                     cmpfun cmp, void *arg, int fast)
{
	size_t i;

	if (nel < 2) return;
	for (i = nel / 2; i; i--)
		sift_down(base, nel, width, i - 1, cmp, arg, fast);
	for (i = nel - 1; i; i--) {
		swap_elem(base, base + i * width, width, fast);
		sift_down(base, i, width, 0, cmp, arg, fast);
	}
}

static size_t depth_limit(size_t nel)
{
	size_t depth = 0;

	while (nel > 1) {
		depth++;
		nel >>= 1;
	}
	return depth * 2;
}

static void introsort(unsigned char *base, size_t nel, size_t width,
                      cmpfun cmp, void *arg, size_t depth, int fast)
{
	unsigned char *mid, *last, *pivot, *i, *j;
	size_t left, right;

	while (nel > QSORT_CUTOFF) {
		if (!depth--) {
			heapsort(base, nel, width, cmp, arg, fast);
			return;
		}

		mid = base + (nel / 2) * width;
		last = base + (nel - 1) * width;
		if (cmp(base, mid, arg) > 0)
			swap_elem(base, mid, width, fast);
		if (cmp(base, last, arg) > 0)
			swap_elem(base, last, width, fast);
		if (cmp(mid, last, arg) > 0)
			swap_elem(mid, last, width, fast);

		pivot = last - width;
		swap_elem(mid, pivot, width, fast);
		i = base;
		j = pivot - width;
		for (;;) {
			while (i < pivot && cmp(i, pivot, arg) < 0)
				i += width;
			while (j > base && cmp(j, pivot, arg) > 0)
				j -= width;
			if (i >= j)
				break;
			swap_elem(i, j, width, fast);
			i += width;
			j -= width;
		}
		swap_elem(i, pivot, width, fast);

		left = (size_t)((i - base) / width);
		right = nel - left - 1;
		if (left < right) {
			introsort(base, left, width, cmp, arg, depth, fast);
			base = i + width;
			nel = right;
		} else {
			introsort(i + width, right, width, cmp, arg, depth, fast);
			nel = left;
		}
	}
	insertion_sort(base, nel, width, cmp, arg, fast);
}

static void insertion_sort2(unsigned char *base, size_t nel, size_t width,
                            cmpfun2 cmp, int fast)
{
	size_t i;
	unsigned char *p;

	for (i = 1; i < nel; i++) {
		p = base + i * width;
		while (p != base && cmp(p - width, p) > 0) {
			swap_elem(p - width, p, width, fast);
			p -= width;
		}
	}
}

static void sift_down2(unsigned char *base, size_t nel, size_t width,
                       size_t root, cmpfun2 cmp, int fast)
{
	size_t child;
	unsigned char *r = base + root * width;
	unsigned char *c;

	while (root <= (nel - 2) / 2) {
		child = root * 2 + 1;
		c = base + child * width;
		if (child + 1 < nel && cmp(c, c + width) < 0) {
			child++;
			c += width;
		}
		if (cmp(r, c) >= 0)
			return;
		swap_elem(r, c, width, fast);
		root = child;
		r = c;
	}
}

static void heapsort2(unsigned char *base, size_t nel, size_t width,
                      cmpfun2 cmp, int fast)
{
	size_t i;

	if (nel < 2) return;
	for (i = nel / 2; i; i--)
		sift_down2(base, nel, width, i - 1, cmp, fast);
	for (i = nel - 1; i; i--) {
		swap_elem(base, base + i * width, width, fast);
		sift_down2(base, i, width, 0, cmp, fast);
	}
}

static void introsort2(unsigned char *base, size_t nel, size_t width,
                       cmpfun2 cmp, size_t depth, int fast)
{
	unsigned char *mid, *last, *pivot, *i, *j;
	size_t left, right;

	while (nel > QSORT_CUTOFF) {
		if (!depth--) {
			heapsort2(base, nel, width, cmp, fast);
			return;
		}

		mid = base + (nel / 2) * width;
		last = base + (nel - 1) * width;
		if (cmp(base, mid) > 0)
			swap_elem(base, mid, width, fast);
		if (cmp(base, last) > 0)
			swap_elem(base, last, width, fast);
		if (cmp(mid, last) > 0)
			swap_elem(mid, last, width, fast);

		pivot = last - width;
		swap_elem(mid, pivot, width, fast);
		i = base;
		j = pivot - width;
		for (;;) {
			while (i < pivot && cmp(i, pivot) < 0)
				i += width;
			while (j > base && cmp(j, pivot) > 0)
				j -= width;
			if (i >= j)
				break;
			swap_elem(i, j, width, fast);
			i += width;
			j -= width;
		}
		swap_elem(i, pivot, width, fast);

		left = (size_t)((i - base) / width);
		right = nel - left - 1;
		if (left < right) {
			introsort2(base, left, width, cmp, depth, fast);
			base = i + width;
			nel = right;
		} else {
			introsort2(i + width, right, width, cmp, depth, fast);
			nel = left;
		}
	}
	insertion_sort2(base, nel, width, cmp, fast);
}

void __qsort(void *base, size_t nel, size_t width, cmpfun2 cmp)
{
	int fast = 0;

	if (width == 4 || width == 8 || width == 16) {
		uintptr_t address = (uintptr_t)base;
		if (!(address & (width - 1)))
			fast = (int)width;
	}
	if (nel > 1 && width)
		introsort2(base, nel, width, cmp, depth_limit(nel), fast);
}

void __qsort_r(void *base, size_t nel, size_t width, cmpfun cmp, void *arg)
{
	int fast = 0;

	if (width == 4 || width == 8 || width == 16) {
		uintptr_t address = (uintptr_t)base;
		if (!(address & (width - 1)))
			fast = (int)width;
	}
	if (nel > 1 && width)
		introsort(base, nel, width, cmp, arg, depth_limit(nel), fast);
}

weak_alias(__qsort_r, qsort_r);
#else
/* Minor changes by Rich Felker for integration in musl, 2011-04-27. */

/* Smoothsort, an adaptive variant of Heapsort.  Memory usage: O(1).
   Run time: Worst case O(n log n), close to O(n) in the mostly-sorted case. */

#define _BSD_SOURCE
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "atomic.h"
#define ntz(x) a_ctz_l((x))

typedef int (*cmpfun)(const void *, const void *, void *);

static inline int pntz(size_t p[2]) {
	int r = ntz(p[0] - 1);
	if(r != 0 || (r = 8*sizeof(size_t) + ntz(p[1])) != 8*sizeof(size_t)) {
		return r;
	}
	return 0;
}

static void cycle(size_t width, unsigned char* ar[], int n)
{
	unsigned char tmp[256];
	size_t l;
	int i;

	if(n < 2) {
		return;
	}

	ar[n] = tmp;
	while(width) {
		l = sizeof(tmp) < width ? sizeof(tmp) : width;
		memcpy(ar[n], ar[0], l);
		for(i = 0; i < n; i++) {
			memcpy(ar[i], ar[i + 1], l);
			ar[i] += l;
		}
		width -= l;
	}
}

/* shl() and shr() need n > 0 */
static inline void shl(size_t p[2], int n)
{
	if(n >= 8 * sizeof(size_t)) {
		n -= 8 * sizeof(size_t);
		p[1] = p[0];
		p[0] = 0;
	}
	p[1] <<= n;
	p[1] |= p[0] >> (sizeof(size_t) * 8 - n);
	p[0] <<= n;
}

static inline void shr(size_t p[2], int n)
{
	if(n >= 8 * sizeof(size_t)) {
		n -= 8 * sizeof(size_t);
		p[0] = p[1];
		p[1] = 0;
	}
	p[0] >>= n;
	p[0] |= p[1] << (sizeof(size_t) * 8 - n);
	p[1] >>= n;
}

static void sift(unsigned char *head, size_t width, cmpfun cmp, void *arg, int pshift, size_t lp[])
{
	unsigned char *rt, *lf;
	unsigned char *ar[14 * sizeof(size_t) + 1];
	int i = 1;

	ar[0] = head;
	while(pshift > 1) {
		rt = head - width;
		lf = head - width - lp[pshift - 2];

		if(cmp(ar[0], lf, arg) >= 0 && cmp(ar[0], rt, arg) >= 0) {
			break;
		}
		if(cmp(lf, rt, arg) >= 0) {
			ar[i++] = lf;
			head = lf;
			pshift -= 1;
		} else {
			ar[i++] = rt;
			head = rt;
			pshift -= 2;
		}
	}
	cycle(width, ar, i);
}

static void trinkle(unsigned char *head, size_t width, cmpfun cmp, void *arg, size_t pp[2], int pshift, int trusty, size_t lp[])
{
	unsigned char *stepson,
	              *rt, *lf;
	size_t p[2];
	unsigned char *ar[14 * sizeof(size_t) + 1];
	int i = 1;
	int trail;

	p[0] = pp[0];
	p[1] = pp[1];

	ar[0] = head;
	while(p[0] != 1 || p[1] != 0) {
		stepson = head - lp[pshift];
		if(cmp(stepson, ar[0], arg) <= 0) {
			break;
		}
		if(!trusty && pshift > 1) {
			rt = head - width;
			lf = head - width - lp[pshift - 2];
			if(cmp(rt, stepson, arg) >= 0 || cmp(lf, stepson, arg) >= 0) {
				break;
			}
		}

		ar[i++] = stepson;
		head = stepson;
		trail = pntz(p);
		shr(p, trail);
		pshift += trail;
		trusty = 0;
	}
	if(!trusty) {
		cycle(width, ar, i);
		sift(head, width, cmp, arg, pshift, lp);
	}
}

void __qsort_r(void *base, size_t nel, size_t width, cmpfun cmp, void *arg)
{
	size_t lp[12*sizeof(size_t)];
	size_t i, size = width * nel;
	unsigned char *head, *high;
	size_t p[2] = {1, 0};
	int pshift = 1;
	int trail;

	if (!size) return;

	head = base;
	high = head + size - width;

	/* Precompute Leonardo numbers, scaled by element width */
	for(lp[0]=lp[1]=width, i=2; (lp[i]=lp[i-2]+lp[i-1]+width) < size; i++);

	while(head < high) {
		if((p[0] & 3) == 3) {
			sift(head, width, cmp, arg, pshift, lp);
			shr(p, 2);
			pshift += 2;
		} else {
			if(lp[pshift - 1] >= high - head) {
				trinkle(head, width, cmp, arg, p, pshift, 0, lp);
			} else {
				sift(head, width, cmp, arg, pshift, lp);
			}

			if(pshift == 1) {
				shl(p, 1);
				pshift = 0;
			} else {
				shl(p, pshift - 1);
				pshift = 1;
			}
		}

		p[0] |= 1;
		head += width;
	}

	trinkle(head, width, cmp, arg, p, pshift, 0, lp);

	while(pshift != 1 || p[0] != 1 || p[1] != 0) {
		if(pshift <= 1) {
			trail = pntz(p);
			shr(p, trail);
			pshift += trail;
		} else {
			shl(p, 2);
			pshift -= 2;
			p[0] ^= 7;
			shr(p, 1);
			trinkle(head - lp[pshift] - width, width, cmp, arg, p, pshift + 1, 1, lp);
			shl(p, 1);
			p[0] |= 1;
			trinkle(head - width, width, cmp, arg, p, pshift, 1, lp);
		}
		head -= width;
	}
}

weak_alias(__qsort_r, qsort_r);
#endif
