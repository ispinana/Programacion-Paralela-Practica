#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "gradiente_omp.h"
#include "casos_prueba.h"
#include "mediciones.h"
#ifdef CON_CUDA
#include "gradiente_cuda.h"
#endif

static int probar(const char *nombre, Function *fs, int F, double *punto,
                  const double *esperado) {
    double **cpu = NULL, **resultado = NULL;
    int ok = 0;

    if (!fs || !punto)
        goto salida;
    cpu = crear_gradientes(fs, F);
    resultado = crear_gradientes(fs, F);
    if (!cpu || !resultado)
        goto salida;
    calcular_gradientes(fs, F, punto, cpu);

    if (esperado) {
        size_t k = 0;
        for (int f = 0; f < F; ++f)
            for (int v = 0; v < fs[f].num_variables; ++v, ++k)
                if (fabs(cpu[f][v] - esperado[k]) > 1e-10)
                    goto salida;
    }

    for (int hilos = 1; hilos <= 4; hilos *= 2) {
        calcular_gradientes_omp(fs, F, punto, resultado, hilos);
        if (!comprobar_gradientes(fs, F, cpu, resultado))
            goto salida;
    }

#ifdef CON_CUDA
    const int bloques[] = {32, 64, 128, 256};
    for (int estrategia = 1; estrategia <= 2; ++estrategia) {
        for (size_t i = 0; i < sizeof(bloques)/sizeof(bloques[0]); ++i) {
            TiemposCUDA t;
            if (calcular_gradientes_cuda(fs, F, punto, resultado,
                    estrategia, bloques[i], &t) ||
                !comprobar_gradientes(fs, F, cpu, resultado)) {
                fprintf(stderr, "Fallo en estrategia %d con %d hilos por bloque.\n",
                        estrategia, bloques[i]);
                goto salida;
            }
        }
    }
#endif
    ok = 1;
salida:
    liberar_gradientes(cpu, F);
    liberar_gradientes(resultado, F);
    printf("%s: %s\n", nombre, ok ? "OK" : "ERROR");
    return ok;
}

int main(void) {
    int F = 0;
    Function *fs = crear_caso_basico(&F);
    double *punto = crear_punto_basico();
    const double esperado[] = {8, 15, 8, 2, 3, 5};
    int ok = probar("Funcion escalar del enunciado", fs, 1, punto, esperado);
    ok &= probar("Jacobiana, distinto numero de monomios", fs, F, punto, esperado);
    liberar_funciones(fs, F);
    free(punto);

    fs = crear_funciones_prueba(33, 7, 9);
    punto = crear_punto(7);
    if (punto) {
        punto[0] = 0;
        punto[1] = -2;
    }
    ok &= probar("231 derivadas, punto cero/negativo", fs, 33, punto, NULL);
    liberar_funciones(fs, 33);
    free(punto);

    fs = crear_funciones_prueba(1, 3, 1025);
    punto = crear_punto(3);
    ok &= probar("1025 monomios (mas monomios que hilos)", fs, 1, punto, NULL);
    liberar_funciones(fs, 1);
    free(punto);

    int exponente[1] = {0};
    Monomio mon = {5, exponente};
    Function constante = {1, 1, &mon};
    double cero = 0, derivada_cero[] = {0};
    ok &= probar("Funcion constante", &constante, 1, &cero, derivada_cero);

    return ok ? 0 : 1;
}
