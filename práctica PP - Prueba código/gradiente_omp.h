#ifndef GRADIENTE_OMP_H
#define GRADIENTE_OMP_H
#include "gradiente.h"

/* Comparacion CPU: una iteracion paralela por (funcion, variable).
   Todas las funciones deben tener el mismo numero de variables. */
void calcular_gradientes_omp(Function *funciones, int num_funciones,
                             double *punto, double **gradientes, int num_hilos);
#endif
