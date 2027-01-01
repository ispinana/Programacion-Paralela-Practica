#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include "gradiente_cuda.h"
#include "casos_prueba.h"
#include "mediciones.h"

static int leer(const char *s, int max) {
    char *fin;
    errno = 0;
    long x = strtol(s, &fin, 10);
    if (errno || fin == s || *fin || x < 1 || x > max)
        return 0;
    return (int)x;
}

int main(int argc, char **argv) {
    if (argc != 7) {
        fprintf(stderr, "Uso: %s F N M estrategia hilos_bloque repeticiones\n", argv[0]);
        return 2;
    }
    int F = leer(argv[1], 1000000), N = leer(argv[2], 1000000);
    int M = leer(argv[3], 1000000), estrategia = leer(argv[4], 2);
    int B = leer(argv[5], 1024), R = leer(argv[6], 10000);
    if (!F || !N || !M || !estrategia || !B || !R) {
        fprintf(stderr, "Parametros invalidos.\n");
        return 2;
    }

    // Evitar reservas accidentales enormes en el banco automatizado.
    long double exp_bytes = (long double)F * M * N * sizeof(int);
    long double estimado = exp_bytes * 2 + (long double)F * M *
        (sizeof(Monomio) + sizeof(double) + 32) +
        (long double)F * N * sizeof(double) * 3 +
        (long double)F * (sizeof(Function) + 64);
    if (estimado > 256.0L * 1024 * 1024) {
        fprintf(stderr, "El benchmark limita la memoria CPU estimada a 256 MiB.\n");
        return 2;
    }

    Function *funciones = crear_funciones_prueba(F, N, M);
    double *punto = crear_punto(N);
    double **ref = NULL, **gpu = NULL;
    TiemposCUDA t;
    int estado = 1;

    if (!funciones || !punto)
        goto liberar;
    ref = crear_gradientes(funciones, F);
    gpu = crear_gradientes(funciones, F);
    if (!ref || !gpu)
        goto liberar;

    // Calentamiento no medido del contexto CUDA.
    calcular_gradientes(funciones, F, punto, ref);
    if (calcular_gradientes_cuda(funciones, F, punto, gpu, estrategia, B, &t) ||
        !comprobar_gradientes(funciones, F, ref, gpu))
        goto liberar;

    puts("funciones,variables,monomios_por_funcion,estrategia,hilos_bloque,bloques,repeticion,secuencial_ms,h2d_ms,kernel_ms,d2h_ms,total_cuda_ms,speedup");
    for (int r = 1; r <= R; ++r) {
        double inicio = reloj_ms();
        calcular_gradientes(funciones, F, punto, ref);
        double cpu_ms = reloj_ms() - inicio;

        if (calcular_gradientes_cuda(funciones, F, punto, gpu, estrategia, B, &t) ||
            !comprobar_gradientes(funciones, F, ref, gpu))
            goto liberar;

        printf("%d,%d,%d,%d,%d,%zu,%d,%.9f,%.9f,%.9f,%.9f,%.9f,%.6f\n",
               F, N, M, estrategia, B, t.bloques, r, cpu_ms,
               t.transferencia_h2d_ms, t.computo_ms, t.transferencia_d2h_ms,
               t.total_ms, t.total_ms > 0.0 ? cpu_ms / t.total_ms : 0.0);
    }
    estado = 0;

liberar:
    liberar_gradientes(gpu, F);
    liberar_gradientes(ref, F);
    liberar_funciones(funciones, F);
    free(punto);
    return estado;
}
