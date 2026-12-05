/* TinyNN, MIT License, see LICENSE */
#ifndef TINY_NN_H_
#define TINY_NN_H_

#define NETWORK_DATA_TYPE double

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

/*
 * samples the sin function from 'start' to 'end' (both included) with 'size' equidistant steps
 */
void sampleSine(NETWORK_DATA_TYPE* input, NETWORK_DATA_TYPE* output, NETWORK_DATA_TYPE start, NETWORK_DATA_TYPE end, unsigned int size);

/*
 * fills the array with values from [-scale,scale]
 */
void fillArrayRand(NETWORK_DATA_TYPE* array, unsigned int size, NETWORK_DATA_TYPE scale);

/*
 * fills the array with 0
 */
void fillArrayNull(NETWORK_DATA_TYPE* array, unsigned int size);

/*
 * trains the network on sin(x), x in [0, pi]; returns EXIT_SUCCESS if the
 * total squared error on the training data ends up below 'error_threshold'
 */
int train(NETWORK_DATA_TYPE eta, NETWORK_DATA_TYPE error_threshold, NETWORK_DATA_TYPE bias, NETWORK_DATA_TYPE alpha);

#endif
