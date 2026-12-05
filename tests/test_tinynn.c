/* unit tests for the functions in src/TinyNN.c */
#include <stdlib.h>
#include "TinyNN.h"
#include "test_util.h"

#define PI 3.14159265358979323846

static void testSampleSine(void)
{
	NETWORK_DATA_TYPE in[5], out[5];
	sampleSine(in, out, 0, PI, 5);

	/* equidistant, both end points included */
	CHECK_NEAR(in[0], 0.0, 0.0);
	CHECK_NEAR(in[2], PI / 2, 1e-15);
	CHECK_NEAR(in[4], PI, 1e-15);
	CHECK_NEAR(in[3] - in[2], in[1] - in[0], 1e-15);

	unsigned int i;
	for(i = 0; i < 5; ++i)
	{
		CHECK_NEAR(out[i], sin(in[i]), 0.0);
	}
	CHECK_NEAR(out[2], 1.0, 1e-15);

	/* a single sample must not divide by zero */
	sampleSine(in, out, 1.0, 2.0, 1);
	CHECK_NEAR(in[0], 1.0, 0.0);
}

static void testFillArrayNull(void)
{
	NETWORK_DATA_TYPE a[7];
	unsigned int i;
	for(i = 0; i < 7; ++i) a[i] = 42.0;

	fillArrayNull(a, 6);
	for(i = 0; i < 6; ++i) CHECK(a[i] == 0.0);
	CHECK(a[6] == 42.0); /* stays inside the given size */
}

static void testFillArrayRand(void)
{
	enum { N = 1000 };
	NETWORK_DATA_TYPE a[N];
	const NETWORK_DATA_TYPE scale = 0.25;
	fillArrayRand(a, N, scale);

	NETWORK_DATA_TYPE min = a[0], max = a[0], mean = 0;
	unsigned int i, in_range = 0, distinct = 0;
	for(i = 0; i < N; ++i)
	{
		if(a[i] >= -scale && a[i] <= scale) ++in_range;
		if(i > 0 && a[i] != a[i-1]) ++distinct;
		if(a[i] < min) min = a[i];
		if(a[i] > max) max = a[i];
		mean += a[i] / N;
	}

	CHECK(in_range == N);
	CHECK(distinct == N - 1);
	/* roughly uniform over the whole range */
	CHECK(min < -0.9 * scale);
	CHECK(max > 0.9 * scale);
	CHECK_NEAR(mean, 0.0, 0.05 * scale);
}

static void testTrainingConverges(void)
{
	/* with the default settings the network reaches the error threshold */
	CHECK(train(LEARNING_RATE, ERROR_THRESHOLD, BIAS, MOMENTUM) == EXIT_SUCCESS);
}

int main(void)
{
	testSampleSine();
	testFillArrayNull();
	testFillArrayRand();
	testTrainingConverges();
	return TEST_RESULT();
}
