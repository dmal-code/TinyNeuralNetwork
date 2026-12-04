/*
 ============================================================================
 Name        : TinyNN.c
 Author      : Darius Malysiak
 Version     : 0.02
 Copyright   : It's mine
 Description : A tiny neural network (1 input, one hidden sigmoid layer,
               1 linear output) trained with online backpropagation and
               momentum to approximate sin(x) on [0, pi].
 ============================================================================
 */

#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "TinyNN.h"

/* general NN params, each can be overridden at compile time with -D... */
#ifndef NEURON_COUNT
#define NEURON_COUNT 10
#endif
#ifndef SAMPLE_COUNT
#define SAMPLE_COUNT 200
#endif
#ifndef MAX_ITERATIONS
#define MAX_ITERATIONS 10000
#endif
#ifndef LEARNING_RATE
#define LEARNING_RATE 0.01
#endif
#ifndef MOMENTUM
#define MOMENTUM 0.9
#endif
#ifndef ERROR_THRESHOLD
#define ERROR_THRESHOLD 0.0001
#endif
#ifndef BIAS
#define BIAS 1.0
#endif
#ifndef RANDOM_SEED
#define RANDOM_SEED 2463534242u
#endif
#ifndef REPORT_EVERY
#define REPORT_EVERY 100
#endif

#define PI 3.14159265358979323846

/* flavor! */
/* #define MEASURE_TIME */
/* #define FANCY */

#ifdef MEASURE_TIME
#include <time.h>
#define TIC struct timespec tic_start, tic_end; \
	clock_gettime(CLOCK_MONOTONIC, &tic_start);
#define TOC clock_gettime(CLOCK_MONOTONIC, &tic_end); \
	printf("Process took = %.9f s\n", (double)(tic_end.tv_sec - tic_start.tv_sec) \
		+ 1e-9 * (double)(tic_end.tv_nsec - tic_start.tv_nsec));
#endif

/*
 * own pseudo random generator (xorshift32): the network starts with the same
 * weights no matter which C library (glibc, musl, ...) the program is linked with
 */
static unsigned int random_state = RANDOM_SEED;

static unsigned int nextRandom(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return random_state;
}

/* uniform value from [0,1] */
static NETWORK_DATA_TYPE uniformRandom(void)
{
	return (NETWORK_DATA_TYPE)nextRandom() / (NETWORK_DATA_TYPE)0xFFFFFFFFu;
}

/*
 * the sigmoid function
 */
static inline NETWORK_DATA_TYPE g(NETWORK_DATA_TYPE a)
{
	return 1.0 / (1.0 + exp(-a));
}

/*
 * the derivative of the sigmoid function, expressed through its value g(a)
 */
static inline NETWORK_DATA_TYPE g_deriv_from_g(NETWORK_DATA_TYPE g_a)
{
	return g_a * (1.0 - g_a);
}

void sampleSine(NETWORK_DATA_TYPE* input, NETWORK_DATA_TYPE* output, NETWORK_DATA_TYPE start, NETWORK_DATA_TYPE end, unsigned int size)
{
	NETWORK_DATA_TYPE step = (size > 1) ? (end - start) / (NETWORK_DATA_TYPE)(size - 1) : 0;

	unsigned int i;
	for(i = 0; i < size; ++i)
	{
		input[i] = start + step * (NETWORK_DATA_TYPE)i;
		output[i] = sin(input[i]);
	}
}

void fillArrayRand(NETWORK_DATA_TYPE* array, unsigned int size, NETWORK_DATA_TYPE scale)
{
	unsigned int i;
	for(i = 0; i < size; ++i)
	{
		array[i] = (uniformRandom() - 0.5) * 2.0 * scale;
	}
}

void fillArrayNull(NETWORK_DATA_TYPE* array, unsigned int size)
{
	unsigned int i;
	for(i = 0; i < size; ++i)
	{
		array[i] = (NETWORK_DATA_TYPE)0;
	}
}

/* random order of the training samples (Fisher-Yates) */
static void shuffle(unsigned int* order, unsigned int size)
{
	unsigned int i;
	for(i = size - 1; i > 0; --i)
	{
		unsigned int j = nextRandom() % (i + 1);
		unsigned int tmp = order[i];
		order[i] = order[j];
		order[j] = tmp;
	}
}

/* the network: weights plus the last change of every weight (momentum) */
static NETWORK_DATA_TYPE weights_layer0_1[NEURON_COUNT*2]; /* format = [input_w, bias_w, input_w, bias_w, ...] */
static NETWORK_DATA_TYPE weights_layer1_2[NEURON_COUNT + 1]; /* last entry: bias of the output neuron */
static NETWORK_DATA_TYPE delta_weights_layer0_1[NEURON_COUNT*2];
static NETWORK_DATA_TYPE delta_weights_layer1_2[NEURON_COUNT + 1];

/* output of the hidden layer for the last propagated sample */
static NETWORK_DATA_TYPE g_layer_1[NEURON_COUNT];

/* propagates one input through the network */
static NETWORK_DATA_TYPE forward(NETWORK_DATA_TYPE x, NETWORK_DATA_TYPE bias)
{
	NETWORK_DATA_TYPE NN_output = weights_layer1_2[NEURON_COUNT] * bias;

	unsigned int j;
	for(j = 0; j < NEURON_COUNT; ++j)
	{
		g_layer_1[j] = g(x * weights_layer0_1[2*j] + bias * weights_layer0_1[2*j+1]);
		NN_output += weights_layer1_2[j] * g_layer_1[j];
	}

	return NN_output;
}

/* w(t+1) = w(t) + dw(t) with dw(t) = -eta * dE/dw + alpha * dw(t-1) */
static inline void updateWeight(NETWORK_DATA_TYPE* w, NETWORK_DATA_TYPE* dw, NETWORK_DATA_TYPE gradient, NETWORK_DATA_TYPE eta, NETWORK_DATA_TYPE alpha)
{
	*dw = -eta * gradient + alpha * (*dw);
	*w += *dw;
}

/* sum of squared errors of the network on sin(x) at 'size' points of [0, pi] */
static NETWORK_DATA_TYPE evaluate(unsigned int size, NETWORK_DATA_TYPE bias, NETWORK_DATA_TYPE* max_error)
{
	NETWORK_DATA_TYPE sse = 0;
	*max_error = 0;

	unsigned int i;
	for(i = 0; i < size; ++i)
	{
		NETWORK_DATA_TYPE x = PI * (NETWORK_DATA_TYPE)i / (NETWORK_DATA_TYPE)(size - 1);
		NETWORK_DATA_TYPE error = forward(x, bias) - sin(x);

		sse += error * error;
		if(fabs(error) > *max_error)
		{
			*max_error = fabs(error);
		}
	}

	return sse;
}

int train(NETWORK_DATA_TYPE eta, NETWORK_DATA_TYPE error_threshold, NETWORK_DATA_TYPE bias, NETWORK_DATA_TYPE alpha)
{
	/* training data */
	NETWORK_DATA_TYPE input[SAMPLE_COUNT];
	NETWORK_DATA_TYPE output[SAMPLE_COUNT];
	unsigned int order[SAMPLE_COUNT];

	/* init the network: hidden weights from [-1,1], output weights scaled by the fan-in */
	fillArrayRand(weights_layer0_1, NEURON_COUNT*2, 1.0);
	fillArrayRand(weights_layer1_2, NEURON_COUNT + 1, 1.0 / sqrt((NETWORK_DATA_TYPE)NEURON_COUNT));

	fillArrayNull(delta_weights_layer0_1, NEURON_COUNT*2);
	fillArrayNull(delta_weights_layer1_2, NEURON_COUNT + 1);

	/* create the training data */
	sampleSine(input, output, 0, PI, SAMPLE_COUNT);

	unsigned int i;
	for(i = 0; i < SAMPLE_COUNT; ++i)
	{
		order[i] = i;
	}

	/* train the network */
	NETWORK_DATA_TYPE total_error = error_threshold + 1.0; /* make sure we enter the loop */
	unsigned int iteration_count = 0;
	NETWORK_DATA_TYPE max_error;

	#ifdef MEASURE_TIME
		TIC
	#endif

	while(total_error > error_threshold && iteration_count < MAX_ITERATIONS)
	{
		/* present the data to the NN in random order */
		shuffle(order, SAMPLE_COUNT);

		for(i = 0; i < SAMPLE_COUNT; ++i)
		{
			unsigned int k = order[i];

			/* propagate the sample forward */
			NETWORK_DATA_TYPE NN_output = forward(input[k], bias);

			/* calculate the error */
			NETWORK_DATA_TYPE delta_layer_2 = NN_output - output[k];

			/* backpropagate the deltas and update the weights */
			unsigned int j;
			for(j = 0; j < NEURON_COUNT; ++j)
			{
				/* uses the output weight before its update */
				NETWORK_DATA_TYPE delta_layer_1 = g_deriv_from_g(g_layer_1[j]) * weights_layer1_2[j] * delta_layer_2;

				updateWeight(&weights_layer1_2[j], &delta_weights_layer1_2[j], delta_layer_2 * g_layer_1[j], eta, alpha);
				updateWeight(&weights_layer0_1[2*j], &delta_weights_layer0_1[2*j], delta_layer_1 * input[k], eta, alpha);
				updateWeight(&weights_layer0_1[2*j+1], &delta_weights_layer0_1[2*j+1], delta_layer_1 * bias, eta, alpha);
			}
			updateWeight(&weights_layer1_2[NEURON_COUNT], &delta_weights_layer1_2[NEURON_COUNT], delta_layer_2 * bias, eta, alpha);

			#ifdef FANCY
			printf("sample error %f, should %f is %f\n", delta_layer_2, output[k], NN_output);
			#endif
		}

		++iteration_count;

		/* error of the network after this round (not the sum collected while the weights still changed) */
		total_error = evaluate(SAMPLE_COUNT, bias, &max_error);

		if(iteration_count % REPORT_EVERY == 0 || iteration_count == 1)
		{
			printf("iteration %u Total error %f\n", iteration_count, total_error);
		}
	}

	#ifdef MEASURE_TIME
		TOC
	#endif

	/* error of the trained network on the training data and between the training points */
	NETWORK_DATA_TYPE train_sse = evaluate(SAMPLE_COUNT, bias, &max_error);
	printf("\nfinished after %u iterations\n", iteration_count);
	printf("training data: total error %.6f, mean squared error %.3e, max error %.3e\n",
		train_sse, train_sse / SAMPLE_COUNT, max_error);

	NETWORK_DATA_TYPE test_sse = evaluate(10 * SAMPLE_COUNT, bias, &max_error);
	printf("test data (%u points): mean squared error %.3e, max error %.3e\n",
		10 * SAMPLE_COUNT, test_sse / (10 * SAMPLE_COUNT), max_error);

	return (train_sse <= error_threshold) ? EXIT_SUCCESS : EXIT_FAILURE;
}

int main(void)
{
	return train(LEARNING_RATE, ERROR_THRESHOLD, BIAS, MOMENTUM);
}
