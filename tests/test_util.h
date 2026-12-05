/* minimal test helpers for the CTest unit tests */
#ifndef TEST_UTIL_H_
#define TEST_UTIL_H_

#include <stdio.h>
#include <math.h>

static int test_failures = 0;
static int test_checks = 0;

#define CHECK(cond) do { ++test_checks; if(!(cond)) { ++test_failures; \
	printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); } } while(0)

#define CHECK_NEAR(a, b, tol) do { double ca_ = (a), cb_ = (b); ++test_checks; \
	if(!(fabs(ca_ - cb_) <= (tol))) { ++test_failures; \
	printf("%s:%d: %s = %.17g, expected %s = %.17g (tolerance %g)\n", \
		__FILE__, __LINE__, #a, ca_, #b, cb_, (double)(tol)); } } while(0)

#define TEST_RESULT() (printf("%d checks, %d failed\n", test_checks, test_failures), \
	test_failures == 0 ? 0 : 1)

#endif
