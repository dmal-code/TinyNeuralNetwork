#!/bin/sh
# Builds the TinyNN executable './nn' in the project root.
set -e
cd "$(dirname "$0")"
${CC:-gcc} -O2 -Wall -Wextra -o nn src/TinyNN.c -lm
