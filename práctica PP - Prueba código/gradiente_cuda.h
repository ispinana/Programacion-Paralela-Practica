#ifndef GRADIENTE_CUDA_H
#define GRADIENTE_CUDA_H

#include <stddef.h>
#include "gradiente.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double transferencia_h2d_ms;
    double computo_ms;          // Tiempo del kernel medido con eventos CUDA.
    double transferencia_d2h_ms;
    double total_ms;            // Tiempo extremo a extremo desde CPU.
    size_t bloques;
    int hilos_por_bloque;
} TiemposCUDA;

/* 0: correcto; -1: error. Todas las funciones deben compartir el numero
   de variables y el punto, pero pueden tener distinto numero de monomios.
   gradientes debe estar reservado mediante crear_gradientes(). */
int calcular_gradientes_cuda(Function *funciones, int num_funciones,
                             double *punto, double **gradientes,
                             int hilos_por_bloque, TiemposCUDA *tiempos);

#ifdef __cplusplus
}
#endif

#endif
