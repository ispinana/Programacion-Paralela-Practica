#include "gradiente_cuda.h"

#include <cuda_runtime.h>
#include <chrono>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* La GPU ejecuta la misma regla de derivacion que gradiente.c. */
__device__ static double potencia_cuda(double base, int exponente) {
    double resultado = 1.0;
    for (int i = 0; i < exponente; ++i)
        resultado *= base;
    return resultado;
}

__global__ static void kernel_gradientes(
    const double *coeficientes, const int *exponentes,
    const size_t *inicio, const double *punto,
    int num_variables, size_t total, double *gradientes)
{
    size_t id = (size_t)blockIdx.x * blockDim.x + threadIdx.x;
    size_t paso = (size_t)blockDim.x * gridDim.x;

    // Normalmente un hilo calcula una componente. Si la malla llega
    // al limite del dispositivo, cada hilo procesa varias por turnos.
    for (; id < total; ) {
        size_t f = id / (size_t)num_variables;
        int v = (int)(id % (size_t)num_variables);
        double derivada = 0.0;

        for (size_t m = inicio[f]; m < inicio[f + 1]; ++m) {
            const int *exp = exponentes + m * (size_t)num_variables;
            int a = exp[v];

            if (a == 0)
                continue;

            double termino = coeficientes[m] * a;
            for (int i = 0; i < num_variables; ++i) {
                int e = exp[i] - (i == v ? 1 : 0);
                termino *= potencia_cuda(punto[i], e);
            }
            derivada += termino;
        }
        gradientes[id] = derivada;

        if (total - id <= paso)
            break;
        id += paso;
    }
}

using Reloj = std::chrono::steady_clock;

static double ms(Reloj::time_point desde, Reloj::time_point hasta) {
    return std::chrono::duration<double, std::milli>(hasta - desde).count();
}

static bool multiplicar(size_t a, size_t b, size_t *resultado) {
    if (b != 0 && a > SIZE_MAX / b)
        return false;
    *resultado = a * b;
    return true;
}

#define CUDA_OK(llamada) do { \
    cudaError_t error = (llamada); \
    if (error != cudaSuccess) { \
        fprintf(stderr, "CUDA: %s: %s\n", #llamada, cudaGetErrorString(error)); \
        goto liberar; \
    } \
} while (0)

extern "C" int calcular_gradientes_cuda(
    Function *funciones, int num_funciones, double *punto,
    double **gradientes, int hilos_por_bloque, TiemposCUDA *tiempos)
{
    const auto comienzo = Reloj::now();
    Reloj::time_point t;
    int estado = -1;
    int n = 0, dispositivo = 0;
    size_t F = 0, N = 0, M = 0, total = 0, nexp = 0;
    size_t bcoef = 0, bexp = 0, binicio = 0, bpunto = 0, bgrad = 0;
    size_t k = 0, bloques = 0;
    float kernel_ms = 0.0f;

    // Host: representacion plana temporal.
    double *h_coef = NULL, *h_grad = NULL;
    int *h_exp = NULL;
    size_t *h_inicio = NULL;
    // Device: buffers independientes, sin punteros internos del host.
    double *d_coef = NULL, *d_punto = NULL, *d_grad = NULL;
    int *d_exp = NULL;
    size_t *d_inicio = NULL;
    cudaDeviceProp prop = {};
    cudaEvent_t inicio_kernel = NULL, fin_kernel = NULL;

    if (!tiempos) return -1;
    *tiempos = {};
    tiempos->hilos_por_bloque = hilos_por_bloque;

    if (!funciones || !punto || !gradientes || num_funciones <= 0 ||
        hilos_por_bloque <= 0 || funciones[0].num_variables <= 0) {
        fprintf(stderr, "Parametros CUDA no validos.\n");
        goto liberar;
    }

    n = funciones[0].num_variables;
    F = (size_t)num_funciones;
    N = (size_t)n;

    // Validar el problema; el caso basico tiene M diferente por funcion.
    for (size_t f = 0; f < F; ++f) {
        if (funciones[f].num_variables != n ||
            funciones[f].num_monomios <= 0 || !funciones[f].monomios ||
            !gradientes[f] ||
            (size_t)funciones[f].num_monomios > SIZE_MAX - M) {
            fprintf(stderr, "Funciones CUDA incompatibles.\n");
            goto liberar;
        }
        M += (size_t)funciones[f].num_monomios;
    }

    if (!multiplicar(F, N, &total) ||
        !multiplicar(M, N, &nexp) ||
        !multiplicar(M, sizeof(double), &bcoef) ||
        !multiplicar(nexp, sizeof(int), &bexp) ||
        F == SIZE_MAX || !multiplicar(F + 1, sizeof(size_t), &binicio) ||
        !multiplicar(N, sizeof(double), &bpunto) ||
        !multiplicar(total, sizeof(double), &bgrad)) {
        fprintf(stderr, "Tamano del problema demasiado grande.\n");
        goto liberar;
    }

    CUDA_OK(cudaGetDevice(&dispositivo));
    CUDA_OK(cudaGetDeviceProperties(&prop, dispositivo));
    if (hilos_por_bloque > prop.maxThreadsPerBlock ||
        hilos_por_bloque > prop.maxThreadsDim[0]) {
        fprintf(stderr, "Tamanio de bloque no soportado por %s.\n", prop.name);
        goto liberar;
    }
    bloques = (total - 1) / (size_t)hilos_por_bloque + 1;
    if (bloques > (size_t)prop.maxGridSize[0])
        bloques = (size_t)prop.maxGridSize[0];
    tiempos->bloques = bloques;

    h_coef = (double *)malloc(bcoef);
    h_exp = (int *)malloc(bexp);
    h_inicio = (size_t *)malloc(binicio);
    h_grad = (double *)malloc(bgrad);
    if (!h_coef || !h_exp || !h_inicio || !h_grad) {
        fprintf(stderr, "Memoria insuficiente en CPU.\n");
        goto liberar;
    }

    // Conservar los indices de las funciones aunque tengan distinto M.
    for (size_t f = 0; f < F; ++f) {
        h_inicio[f] = k;
        for (int m = 0; m < funciones[f].num_monomios; ++m, ++k) {
            Monomio *mon = &funciones[f].monomios[m];
            if (!mon->exponentes) {
                fprintf(stderr, "Monomio sin exponentes.\n");
                goto liberar;
            }
            for (size_t v = 0; v < N; ++v) {
                if (mon->exponentes[v] < 0) {
                    fprintf(stderr, "Solo se admiten exponentes enteros no negativos.\n");
                    goto liberar;
                }
            }
            h_coef[k] = mon->coeficiente;
            memcpy(h_exp + k * N, mon->exponentes, N * sizeof(int));
        }
    }
    h_inicio[F] = k;

    // Reservar los buffers GPU.
    CUDA_OK(cudaMalloc((void **)&d_coef, bcoef));
    CUDA_OK(cudaMalloc((void **)&d_exp, bexp));
    CUDA_OK(cudaMalloc((void **)&d_inicio, binicio));
    CUDA_OK(cudaMalloc((void **)&d_punto, bpunto));
    CUDA_OK(cudaMalloc((void **)&d_grad, bgrad));

    // 1. CPU -> GPU. Medicion de pared de la fase de copia.
    t = Reloj::now();
    CUDA_OK(cudaMemcpy(d_coef, h_coef, bcoef, cudaMemcpyHostToDevice));
    CUDA_OK(cudaMemcpy(d_exp, h_exp, bexp, cudaMemcpyHostToDevice));
    CUDA_OK(cudaMemcpy(d_inicio, h_inicio, binicio, cudaMemcpyHostToDevice));
    CUDA_OK(cudaMemcpy(d_punto, punto, bpunto, cudaMemcpyHostToDevice));
    CUDA_OK(cudaDeviceSynchronize());
    tiempos->transferencia_h2d_ms = ms(t, Reloj::now());

    // 2. Kernel: medir en el dispositivo y esperar a su finalizacion.
    CUDA_OK(cudaEventCreate(&inicio_kernel));
    CUDA_OK(cudaEventCreate(&fin_kernel));
    CUDA_OK(cudaEventRecord(inicio_kernel));
    kernel_gradientes<<<(unsigned int)bloques, hilos_por_bloque>>>(
        d_coef, d_exp, d_inicio, d_punto, n, total, d_grad);
    CUDA_OK(cudaGetLastError());
    CUDA_OK(cudaEventRecord(fin_kernel));
    CUDA_OK(cudaEventSynchronize(fin_kernel));
    CUDA_OK(cudaEventElapsedTime(&kernel_ms, inicio_kernel, fin_kernel));
    tiempos->computo_ms = (double)kernel_ms;

    // 3. GPU -> CPU. cudaMemcpy sincrona devuelve todos los resultados.
    t = Reloj::now();
    CUDA_OK(cudaMemcpy(h_grad, d_grad, bgrad, cudaMemcpyDeviceToHost));
    tiempos->transferencia_d2h_ms = ms(t, Reloj::now());

    // Mantener la salida double ** del programa original.
    for (size_t f = 0; f < F; ++f)
        memcpy(gradientes[f], h_grad + f * N, bpunto);

    estado = 0;

liberar:
    // Un unico punto de limpieza, incluso si falla una reserva o copia.
    if (fin_kernel) cudaEventDestroy(fin_kernel);
    if (inicio_kernel) cudaEventDestroy(inicio_kernel);
    if (d_grad) cudaFree(d_grad);
    if (d_punto) cudaFree(d_punto);
    if (d_inicio) cudaFree(d_inicio);
    if (d_exp) cudaFree(d_exp);
    if (d_coef) cudaFree(d_coef);
    free(h_grad);
    free(h_inicio);
    free(h_exp);
    free(h_coef);
    tiempos->total_ms = ms(comienzo, Reloj::now());
    return estado;
}
