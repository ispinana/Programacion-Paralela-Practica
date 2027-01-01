#ifndef GRADIENTE_CUDA_H
#define GRADIENTE_CUDA_H

#include <stddef.h>
#include "gradiente.h"

/* El main se compila en C y el archivo .cu con NVCC (CUDA C++). */
#ifdef __cplusplus
extern "C" {
#endif

enum {
    CUDA_POR_DERIVADA = 1,
    CUDA_REDUCCION_MONOMIOS = 2
};

typedef struct {
    double transferencia_h2d_ms;
    double computo_ms;
    double transferencia_d2h_ms;
    double total_ms;
    size_t bloques;
    int hilos_por_bloque;
} TiemposCUDA;

/* El problema comparte punto y numero de variables; admite distintos
   numeros de monomios. Devuelve 0 o -1 en caso de error.
   La salida gradientes debe estar reservada en CPU. */
int calcular_gradientes_cuda(Function *funciones, int num_funciones,
                             double *punto, double **gradientes,
                             int estrategia, int hilos_por_bloque,
                             TiemposCUDA *tiempos);

#ifdef __cplusplus
}
#endif

#endif
