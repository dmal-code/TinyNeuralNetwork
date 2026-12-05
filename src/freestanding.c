/*
 ============================================================================
 Name        : freestanding.c
 Author      : Darius Malysiak
 License     : MIT, see LICENSE
 Description : Replacements for everything TinyNN.c takes from the C library
               (exp, sin, sqrt, fabs, printf, memset, memcpy, program start
               and exit), used when building with -nostdlib
               (CMake option TINYNN_NOSTDLIB). x86_64 Linux only.

               The functions only cover what TinyNN.c needs: printf knows
               %u %d %s %f %e (with precision), exp and sin use series
               expansions and are less exact in the last digits than libm.

               With TINYNN_FREESTANDING_TEST defined the program start is
               left out, so the unit tests can include this file.
 ============================================================================
 */

#include <stdarg.h>
#include <stddef.h>  /* size_t; stdarg.h and stddef.h come with the compiler, not with libc */

static long sys3(long n, long a, long b, long c)
{ long r; __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory"); return r; }

double fabs(double x) { return x < 0 ? -x : x; }
double sqrt(double x) { double r; __asm__("sqrtsd %1, %0" : "=x"(r) : "x"(x)); return r; }

/* exp(x) = 2^k * exp(r), |r| <= ln2/2, Taylor series for exp(r) */
double exp(double x)
{
	if(x > 709.0) x = 709.0;
	if(x < -708.0) return 0.0;
	double kf = x * 1.4426950408889634;
	long k = (long)(kf + (kf >= 0 ? 0.5 : -0.5));
	double r = x - (double)k * 0.6931471805599453;
	double t = 1.0, s = 1.0;
	for(int i = 1; i < 16; ++i) { t *= r / i; s += t; }
	union { double d; unsigned long u; } p; p.u = (unsigned long)(k + 1023) << 52;
	return s * p.d;
}

/* sin(x), reduced to [-pi/2, pi/2], Taylor series */
double sin(double x)
{
	const double pi = 3.14159265358979323846;
	long n = (long)(x / pi + (x >= 0 ? 0.5 : -0.5));
	x -= (double)n * pi;
	double t = x, s = x;
	for(int i = 1; i < 12; ++i) { t *= -x * x / ((2.0 * i) * (2.0 * i + 1.0)); s += t; }
	return (n & 1) ? -s : s;
}

/* minimal printf: %u %d %s %%, %f/%e with precision */
static char out[256]; static int pos;
static void put(char c) { if(pos < (int)sizeof(out)) out[pos++] = c; }
static void putu(unsigned long v, int minw) { char t[24]; int n = 0; do t[n++] = '0' + v % 10; while(v /= 10); while(n < minw) t[n++] = '0'; while(n) put(t[--n]); }
static void putf(double v, int prec)
{
	if(v < 0) { put('-'); v = -v; }
	unsigned long scale = 1; for(int i = 0; i < prec; ++i) scale *= 10;
	unsigned long all = (unsigned long)(v * scale + 0.5);
	putu(all / scale, 1);
	if(prec) { put('.'); putu(all % scale, prec); }
}
static void pute(double v, int prec)
{
	if(v < 0) { put('-'); v = -v; }
	int e = 0;
	if(v != 0) { while(v >= 10) { v /= 10; ++e; } while(v < 1) { v *= 10; --e; } }
	unsigned long scale = 1; for(int i = 0; i < prec; ++i) scale *= 10;
	if((unsigned long)(v * scale + 0.5) >= 10 * scale) { v /= 10; ++e; }
	putf(v, prec); put('e'); put(e < 0 ? '-' : '+'); putu(e < 0 ? -e : e, 2);
}
/* formats into 'out', returns the length */
static int format(const char* f, va_list ap)
{
	pos = 0;
	for(; *f; ++f)
	{
		if(*f != '%') { put(*f); continue; }
		int prec = 6; ++f;
		if(*f == '.') { prec = 0; for(++f; *f >= '0' && *f <= '9'; ++f) prec = prec * 10 + (*f - '0'); }
		switch(*f)
		{
			case 'u': putu(va_arg(ap, unsigned), 1); break;
			case 'd': { int v = va_arg(ap, int); if(v < 0) { put('-'); v = -v; } putu(v, 1); } break;
			case 'f': putf(va_arg(ap, double), prec); break;
			case 'e': pute(va_arg(ap, double), prec); break;
			case 's': for(const char* s = va_arg(ap, const char*); *s; ++s) put(*s); break;
			default: put(*f);
		}
	}
	return pos;
}

int printf(const char* f, ...)
{
	va_list ap; va_start(ap, f);
	int n = format(f, ap);
	va_end(ap);
	sys3(1, 1, (long)out, n);
	return n;
}

/*
 * the compiler may emit calls to these itself; the volatile pointers stop it from
 * recognizing the loops and turning them back into calls to memset/memcpy (endless recursion)
 */
void* memset(void* d, int c, size_t n) { volatile unsigned char* p = d; while(n--) *p++ = (unsigned char)c; return d; }
void* memcpy(void* d, const void* s, size_t n) { volatile unsigned char* p = d; const unsigned char* q = s; while(n--) *p++ = *q++; return d; }

#ifndef TINYNN_FREESTANDING_TEST
int main(void);
__attribute__((noreturn)) void _start_c(void) { sys3(60, main(), 0, 0); __builtin_unreachable(); }
__asm__(".globl _start\n_start:\n\txor %rbp,%rbp\n\tand $-16,%rsp\n\tcall _start_c\n");
#endif
