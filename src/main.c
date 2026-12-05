/*
 ============================================================================
 Name        : main.c
 Author      : Darius Malysiak
 License     : MIT, see LICENSE
 Description : Trains the network with the compile time settings from TinyNN.h.
               Exit code 0 if the error threshold was reached, 1 otherwise.
 ============================================================================
 */

#include "TinyNN.h"

int main(void)
{
	return train(LEARNING_RATE, ERROR_THRESHOLD, BIAS, MOMENTUM);
}
