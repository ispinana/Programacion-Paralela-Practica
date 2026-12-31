#ifndef MEDICIONES_H
#define MEDICIONES_H

#include <math.h>
#include <stdio.h>
#include <time.h>
#include "gradiente.h"

static inline double reloj_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1000.0 * (double)t.tv_sec + (double)t.tv_nsec / 1000000.0;
}

/* Tolerancia absoluta + relativa; no aceptar NaN ni infinito. */
static inline int comprobar_gradientes(Function *funciones, int F,
                                       double **referencia, double **cuda) {
    for (int f = 0; f < F; ++f) {
        for (int v = 0; v < funciones[f].num_variables; ++v) {
            double a = referencia[f][v], b = cuda[f][v];
            if (!isfinite(a) || !isfinite(b) ||
                fabs(a-b) > 1e-9 + 1e-8 * fmax(fabs(a), fabs(b))) {
                fprintf(stderr, "Diferencia en f=%d v=%d: CPU=%.17g GPU=%.17g\n",
                        f, v, a, b);
                return 0;
            }
        }
    }
    return 1;
}
#endif
