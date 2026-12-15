/*
 * ReplicantX0X - portable DSP core
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#include "rx_math.h"

float rx_sine_table[RX_SINE_SIZE + 1];

void rx_math_init(void)
{
    static int done = 0;
    int i;
    if (done)
        return;
    for (i = 0; i <= RX_SINE_SIZE; ++i)
        rx_sine_table[i] = sinf((float)i * RX_TWO_PI / (float)RX_SINE_SIZE);
    done = 1;
}
