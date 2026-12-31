#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "gradiente_cuda.h"
#include "casos_prueba.h"
#include "mediciones.h"

static int probar(Function *fs, int F, double *punto, const double *esperado) {
    const int bloques[] = {32, 64, 128, 256};
    double **cpu = crear_gradientes(fs, F);
    double **gpu = crear_gradientes(fs, F);
    int ok = 1;
    calcular_gradientes(fs, F, punto, cpu);

    if (esperado) {
        size_t k = 0;
        for (int f = 0; f < F; ++f)
            for (int v = 0; v < fs[f].num_variables; ++v, ++k)
                if (fabs(cpu[f][v] - esperado[k]) > 1e-10) ok = 0;
    }

    for (size_t i = 0; i < sizeof(bloques)/sizeof(bloques[0]); ++i) {
        TiemposCUDA t;
        if (calcular_gradientes_cuda(fs, F, punto, gpu, bloques[i], &t) ||
            !comprobar_gradientes(fs, F, cpu, gpu)) {
            ok = 0;
            break;
        }
    }

    liberar_gradientes(cpu, F);
    liberar_gradientes(gpu, F);
    return ok;
}

int main(void) {
    int F;
    Function *fs = crear_caso_basico(&F);
    double *p = crear_punto_basico();
    const double esperado[] = {8, 15, 8, 2, 3, 5};
    int ok = probar(fs, F, p, esperado);
    printf("Caso basico y monomios de distinto numero: %s\n", ok ? "OK" : "ERROR");
    liberar_funciones(fs, F);
    free(p);

    /* Casos con grid no divisible, constantes, punto con cero y negativos. */
    fs = crear_funciones_prueba(33, 7, 9);
    p = crear_punto(7);
    p[0] = 0;
    p[1] = -2;
    int irregular = probar(fs, 33, p, NULL);
    printf("231 componentes, punto cero/negativo: %s\n", irregular ? "OK" : "ERROR");
    ok &= irregular;
    liberar_funciones(fs, 33);
    free(p);

    int exponente[1] = {0};
    Monomio mon = {5, exponente};
    Function constante = {1, 1, &mon};
    double cero = 0, derivada_cero[] = {0};
    int c = probar(&constante, 1, &cero, derivada_cero);
    printf("Constante: %s\n", c ? "OK" : "ERROR");
    ok &= c;
    return ok ? 0 : 1;
}
