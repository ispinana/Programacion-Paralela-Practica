#ifndef MEDICIONES_H
#define MEDICIONES_H

#include <math.h>
#include <stdio.h>
#include <time.h>
#include "gradiente.h"

/* Reloj monotono de CPU: no cambia al ajustar la hora del sistema. */
static inline double reloj_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return 1000.0 * t.tv_sec + t.tv_nsec / 1000000.0;
}

/* Comparar todos los resultados, considerando el redondeo de double. */
static inline int comprobar_gradientes(const Function *funciones, int F,
                                       double **referencia, double **resultado) {
    for (int f = 0; f < F; ++f) {
        for (int v = 0; v < funciones[f].num_variables; ++v) {
            double a = referencia[f][v], b = resultado[f][v];
            if (!isfinite(a) || !isfinite(b) ||
                fabs(a-b) > 1e-9 + 1e-8 * fmax(fabs(a), fabs(b))) {
                fprintf(stderr, "Diferencia en funcion %d, variable %d: %.17g / %.17g\n",
                        f, v, a, b);
                return 0;
            }
        }
    }
    return 1;
}
#endif
