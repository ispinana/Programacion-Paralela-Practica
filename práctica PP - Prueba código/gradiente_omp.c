#include "gradiente_omp.h"

void calcular_gradientes_omp(Function *funciones, int num_funciones,
                             double *punto, double **gradientes, int num_hilos) {
    int num_variables = funciones[0].num_variables;

    // Funciones y derivadas independientes; no se comparte el acumulador.
    #pragma omp parallel for collapse(2) num_threads(num_hilos) schedule(static)
    for (int f = 0; f < num_funciones; ++f) {
        for (int v = 0; v < num_variables; ++v) {
            double derivada = 0.0;
            for (int m = 0; m < funciones[f].num_monomios; ++m) {
                derivada += derivar_monomio(&funciones[f].monomios[m],
                                           punto, num_variables, v);
            }
            gradientes[f][v] = derivada;
        }
    }
}
