/*
 * unit tests for src/freestanding.c: its replacements are compiled under
 * other names and compared with the real C library
 */
#define exp ff_exp
#define sin ff_sin
#define sqrt ff_sqrt
#define fabs ff_fabs
#define printf ff_printf
#define memset ff_memset
#define memcpy ff_memcpy
#define TINYNN_FREESTANDING_TEST
#include "freestanding.c"
#undef exp
#undef sin
#undef sqrt
#undef fabs
#undef printf
#undef memset
#undef memcpy

#include <string.h>
#include "test_util.h"

static void testExp(void)
{
	double x;
	for(x = -40.0; x <= 40.0; x += 0.0137)
	{
		CHECK_NEAR(ff_exp(x) / exp(x), 1.0, 1e-14);
	}
	CHECK(ff_exp(0.0) == 1.0);
	CHECK(ff_exp(-1000.0) == 0.0);  /* no underflow trouble */
	CHECK(ff_exp(1000.0) > 1e307);  /* clamped, no overflow trouble */
}

static void testSin(void)
{
	double x;
	for(x = -20.0; x <= 20.0; x += 0.0071)
	{
		CHECK_NEAR(ff_sin(x), sin(x), 1e-14);
	}
	CHECK(ff_sin(0.0) == 0.0);
}

static void testSqrtFabs(void)
{
	double x;
	for(x = 0.0; x <= 1000.0; x += 0.37)
	{
		CHECK(ff_sqrt(x) == sqrt(x)); /* the same instruction, so exactly equal */
		CHECK(ff_fabs(-x) == x);
		CHECK(ff_fabs(x) == x);
	}
}

/* runs the own formatting and the C library's snprintf on the same arguments */
#define CHECK_FORMAT(...) do { \
	char expected_[256]; snprintf(expected_, sizeof(expected_), __VA_ARGS__); \
	const char* got_ = formatted(__VA_ARGS__); ++test_checks; \
	if(strcmp(got_, expected_) != 0) { ++test_failures; \
		printf("%s:%d: format %s gives \"%s\", expected \"%s\"\n", \
			__FILE__, __LINE__, #__VA_ARGS__, got_, expected_); } } while(0)

static const char* formatted(const char* f, ...)
{
	static char result[sizeof(out) + 1];
	va_list ap; va_start(ap, f);
	int n = format(f, ap);
	va_end(ap);
	memcpy(result, out, n);
	result[n] = '\0';
	return result;
}

static void testFormat(void)
{
	CHECK_FORMAT("plain text\n");
	CHECK_FORMAT("%u", 0u);
	CHECK_FORMAT("iteration %u of %u", 742u, 4294967295u);
	CHECK_FORMAT("%d %d %d", 0, -17, 123456);
	CHECK_FORMAT("[%s]", "text");
	CHECK_FORMAT("100%%");

	/* the formats and value ranges TinyNN.c prints */
	const double values[] = { 0.0, 1.0, 21.034260123, 0.049192, 0.000093123, 4.656e-07,
		2.817e-03, 4.467e-07, 32246.94645, 0.5149, 1.25e-12, 9.9996, 99.99996, -3.5e-4 };
	unsigned int i;
	for(i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
	{
		CHECK_FORMAT("%f", values[i]);
		CHECK_FORMAT("%.6f", values[i]);
		CHECK_FORMAT("%.3e", values[i]);
		CHECK_FORMAT("%e", values[i]);
	}
}

static void testMemsetMemcpy(void)
{
	unsigned char a[64], b[64];
	unsigned int i;

	CHECK(ff_memset(a, 0xAB, sizeof(a)) == a);
	for(i = 0; i < sizeof(a); ++i) CHECK(a[i] == 0xAB);

	for(i = 0; i < sizeof(b); ++i) b[i] = (unsigned char)i;
	CHECK(ff_memcpy(a, b, 40) == a);
	CHECK(memcmp(a, b, 40) == 0);
	CHECK(a[40] == 0xAB); /* stays inside the given size */
}

int main(void)
{
	testExp();
	testSin();
	testSqrtFabs();
	testFormat();
	testMemsetMemcpy();
	return TEST_RESULT();
}
