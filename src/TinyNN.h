#ifndef TINY_NN_H_
#define TINY_NN_H_

#define NETWORK_DATA_TYPE double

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
