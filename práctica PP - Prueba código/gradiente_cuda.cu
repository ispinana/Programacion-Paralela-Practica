#include <cuda_runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gradiente_cuda.h"
#include "mediciones.h"

/* ============================================================
   DEVICE: mismas operaciones que gradiente.c
   ============================================================ */

__device__ double potencia_cuda(double base, int exponente) {
    double resultado = 1.0;
    for (int i = 0; i < exponente; ++i)
        resultado *= base;
    return resultado;
}

__device__ double derivar_monomio_cuda(double coeficiente,
                                      const int *exponentes,
                                      const double *punto,
                                      int num_variables, int variable) {
    if (exponentes[variable] == 0)
        return 0.0;

    double resultado = coeficiente * exponentes[variable];
    for (int i = 0; i < num_variables; ++i) {
        int exponente = exponentes[i];
        if (i == variable)
            --exponente;

        resultado *= potencia_cuda(punto[i], exponente);
    }
    return resultado;
}

/* KERNEL 1: un hilo calcula una derivada completa.
   Equivalente a paralelizar los dos primeros bucles (f, v). */
__global__ void kernel_gradientes(const double *coeficientes,
                                 const int *exponentes,
                                 const size_t *inicio,
                                 const double *punto,
                                 int num_variables, size_t total,
                                 double *gradientes) {
    size_t idx = (size_t)blockIdx.x * blockDim.x + threadIdx.x;

    if (idx < total) {
        size_t f = idx / num_variables;
        int v = idx % num_variables;
        double derivada = 0.0;

        for (size_t m = inicio[f]; m < inicio[f + 1]; ++m) {
            derivada += derivar_monomio_cuda(coeficientes[m],
                         exponentes + m * num_variables,
                         punto, num_variables, v);
        }

        // Cada hilo escribe en una posicion distinta.
        gradientes[idx] = derivada;
    }
}

/* KERNEL 2: un bloque por derivada; sus hilos se reparten monomios.
   Reduccion en arbol como en los ejercicios de suma/maximo. */
__global__ void kernel_gradientes_reduccion(const double *coeficientes,
                                           const int *exponentes,
                                           const size_t *inicio,
                                           const double *punto,
                                           int num_variables, size_t total,
                                           double *gradientes) {
    extern __shared__ double parciales[];
    unsigned int tid = threadIdx.x;
    size_t idx = blockIdx.x;       // Un bloque por componente.

    // Todos los hilos del bloque toman la misma decision.
    if (idx >= total)
        return;

    size_t f = idx / num_variables;
    int v = idx % num_variables;
    double suma = 0.0;

    // Cada hilo calcula uno o varios monomios. Si no tiene ninguno: 0.
    for (size_t m = inicio[f] + tid; m < inicio[f + 1]; m += blockDim.x) {
        suma += derivar_monomio_cuda(coeficientes[m],
                    exponentes + m * num_variables,
                    punto, num_variables, v);
    }

    parciales[tid] = suma;
    __syncthreads();

    // Se exige una potencia de dos de hilos por bloque.
    for (unsigned int salto = blockDim.x / 2; salto > 0; salto /= 2) {
        if (tid < salto)
            parciales[tid] += parciales[tid + salto];

        // La barrera queda fuera del if: TODOS los hilos deben alcanzarla.
        __syncthreads();
    }

    if (tid == 0)
        gradientes[idx] = parciales[0];
}

/* ============================================================
   HOST: reservar, copiar, lanzar, sincronizar, copiar y liberar
   ============================================================ */

/* Evita que una multiplicacion desborde size_t antes de reservar. */
static int multiplicar(size_t a, size_t b, size_t *resultado) {
    if (b != 0 && a > SIZE_MAX / b)
        return 0;
    *resultado = a * b;
    return 1;
}

/* Una llamada CUDA que falle imprime su error y libera lo reservado. */
#define CUDA_OK(llamada) do { \
    cudaError_t error = (llamada); \
    if (error != cudaSuccess) { \
        fprintf(stderr, "CUDA: %s: %s\n", #llamada, cudaGetErrorString(error)); \
        goto liberar; \
    } \
} while (0)

extern "C" int calcular_gradientes_cuda(Function *funciones, int num_funciones,
                                        double *punto, double **gradientes,
                                        int estrategia, int hilos_por_bloque,
                                        TiemposCUDA *tiempos) {
    int estado = -1;
    int num_variables = 0, dispositivo = 0;
    size_t F = 0, N = 0, M = 0, total = 0, nexp = 0, k = 0;
    size_t bcoef = 0, bexp = 0, binicio = 0, bpunto = 0, bgrad = 0;
    size_t num_bloques = 0, memoria_compartida = 0;
    double comienzo = reloj_ms(), t = 0.0;
    float kernel_ms = 0.0f;

    // Vectores auxiliares del host.
    double *h_coef = NULL, *h_grad = NULL;
    int *h_exp = NULL;
    size_t *h_inicio = NULL;

    // Vectores del device.
    double *d_coef = NULL, *d_punto = NULL, *d_grad = NULL;
    int *d_exp = NULL;
    size_t *d_inicio = NULL;

    cudaDeviceProp prop;
    cudaEvent_t inicio_kernel = NULL, fin_kernel = NULL;
    dim3 block, grid;

    if (!tiempos)
        return -1;

    memset(tiempos, 0, sizeof(*tiempos));
    tiempos->hilos_por_bloque = hilos_por_bloque;

    if (!funciones || !punto || !gradientes || num_funciones <= 0 ||
        funciones[0].num_variables <= 0 || hilos_por_bloque <= 0 ||
        (estrategia != CUDA_POR_DERIVADA &&
         estrategia != CUDA_REDUCCION_MONOMIOS)) {
        fprintf(stderr, "Parametros CUDA no validos.\n");
        goto liberar;
    }

    if (estrategia == CUDA_REDUCCION_MONOMIOS &&
        (hilos_por_bloque & (hilos_por_bloque - 1)) != 0) {
        fprintf(stderr, "La reduccion requiere una potencia de dos de hilos por bloque.\n");
        goto liberar;
    }

    num_variables = funciones[0].num_variables;
    F = num_funciones;
    N = num_variables;

    // El caso basico tiene diferente numero de monomios por funcion.
    for (size_t f = 0; f < F; ++f) {
        if (funciones[f].num_variables != num_variables ||
            funciones[f].num_monomios <= 0 || !funciones[f].monomios ||
            !gradientes[f] ||
            (size_t)funciones[f].num_monomios > SIZE_MAX - M) {
            fprintf(stderr, "Funciones CUDA incompatibles.\n");
            goto liberar;
        }
        M += funciones[f].num_monomios;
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

    // 1. Configuracion de malla y bloques como en el taller.
    CUDA_OK(cudaGetDevice(&dispositivo));
    CUDA_OK(cudaGetDeviceProperties(&prop, dispositivo));

    if (hilos_por_bloque > prop.maxThreadsPerBlock ||
        hilos_por_bloque > prop.maxThreadsDim[0]) {
        fprintf(stderr, "Tamanio de bloque no soportado por %s.\n", prop.name);
        goto liberar;
    }

    if (estrategia == CUDA_POR_DERIVADA) {
        // ceil(total/hilos), sin desbordar la suma total+hilos-1.
        num_bloques = (total - 1) / hilos_por_bloque + 1;
    } else {
        num_bloques = total; // Un bloque entero por derivada.
        memoria_compartida = (size_t)hilos_por_bloque * sizeof(double);
        if (memoria_compartida > prop.sharedMemPerBlock) {
            fprintf(stderr, "Memoria compartida insuficiente.\n");
            goto liberar;
        }
    }

    // No recortar la malla silenciosamente: el kernel debe cubrir todo.
    if (num_bloques > (size_t)prop.maxGridSize[0]) {
        fprintf(stderr, "El numero de bloques supera la capacidad del dispositivo.\n");
        goto liberar;
    }

    block = dim3((unsigned int)hilos_por_bloque);
    grid = dim3((unsigned int)num_bloques);
    tiempos->bloques = num_bloques;

    // 2. Aplanado de estructuras CPU (los punteros originales no se copian).
    h_coef = (double *)malloc(bcoef);
    h_exp = (int *)malloc(bexp);
    h_inicio = (size_t *)malloc(binicio);
    h_grad = (double *)malloc(bgrad);
    if (!h_coef || !h_exp || !h_inicio || !h_grad) {
        fprintf(stderr, "Memoria auxiliar CPU insuficiente.\n");
        goto liberar;
    }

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
                    fprintf(stderr, "Los exponentes deben ser enteros no negativos.\n");
                    goto liberar;
                }
            }

            h_coef[k] = mon->coeficiente;
            memcpy(h_exp + k * N, mon->exponentes, N * sizeof(int));
        }
    }
    h_inicio[F] = k;   // Centinela final, por ejemplo [0,4,7].

    // 3. Reservar memoria device.
    CUDA_OK(cudaMalloc((void **)&d_coef, bcoef));
    CUDA_OK(cudaMalloc((void **)&d_exp, bexp));
    CUDA_OK(cudaMalloc((void **)&d_inicio, binicio));
    CUDA_OK(cudaMalloc((void **)&d_punto, bpunto));
    CUDA_OK(cudaMalloc((void **)&d_grad, bgrad));

    // 4. Transferir datos de host a device.
    t = reloj_ms();
    CUDA_OK(cudaMemcpy(d_coef, h_coef, bcoef, cudaMemcpyHostToDevice));
    CUDA_OK(cudaMemcpy(d_exp, h_exp, bexp, cudaMemcpyHostToDevice));
    CUDA_OK(cudaMemcpy(d_inicio, h_inicio, binicio, cudaMemcpyHostToDevice));
    CUDA_OK(cudaMemcpy(d_punto, punto, bpunto, cudaMemcpyHostToDevice));
    CUDA_OK(cudaDeviceSynchronize());
    tiempos->transferencia_h2d_ms = reloj_ms() - t;

    // 5. Lanzamiento y sincronizacion. Eventos para medir solo el kernel.
    CUDA_OK(cudaEventCreate(&inicio_kernel));
    CUDA_OK(cudaEventCreate(&fin_kernel));
    CUDA_OK(cudaEventRecord(inicio_kernel));

    if (estrategia == CUDA_POR_DERIVADA) {
        kernel_gradientes<<<grid, block>>>(
            d_coef, d_exp, d_inicio, d_punto, num_variables, total, d_grad);
    } else {
        kernel_gradientes_reduccion<<<grid, block, memoria_compartida>>>(
            d_coef, d_exp, d_inicio, d_punto, num_variables, total, d_grad);
    }

    CUDA_OK(cudaGetLastError());
    CUDA_OK(cudaEventRecord(fin_kernel));
    CUDA_OK(cudaDeviceSynchronize());
    CUDA_OK(cudaEventElapsedTime(&kernel_ms, inicio_kernel, fin_kernel));
    tiempos->computo_ms = kernel_ms;

    // 6. Recuperar las derivadas desde device a host.
    t = reloj_ms();
    CUDA_OK(cudaMemcpy(h_grad, d_grad, bgrad, cudaMemcpyDeviceToHost));
    tiempos->transferencia_d2h_ms = reloj_ms() - t;

    // Volver al formato double ** original.
    for (size_t f = 0; f < F; ++f)
        memcpy(gradientes[f], h_grad + f * N, bpunto);

    estado = 0;

liberar:
    // 7. Liberar lo reservado, incluso si una llamada CUDA falla.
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

    tiempos->total_ms = reloj_ms() - comienzo;
    return estado;
}
