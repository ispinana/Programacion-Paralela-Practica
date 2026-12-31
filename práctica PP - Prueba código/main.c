#include <stdio.h>
#include <stdlib.h>
#include "menu.h"
#include "gradiente.h"
#include "casos_prueba.h"
#include "mediciones.h"
#ifdef CON_CUDA
#include "gradiente_cuda.h"
#endif

int main(void) {
    OpcionesMenu opciones = mostrar_menu();
    int num_funciones = opciones.num_funciones;
    Function *funciones = NULL;
    double *punto = NULL;
    double **gradientes = NULL;
    int estado = 0;

    /* CREAR FUNCIONES Y PUNTO SEGUN LO ELEGIDO EN EL MENU */
    if (opciones.tipo_problema == 1) {
        funciones = crear_caso_basico(&num_funciones);
        punto = crear_punto_basico();
    } else {
        if (opciones.opcion_funciones == 1) {
            funciones = crear_funciones_prueba(num_funciones,
                       opciones.num_variables, opciones.num_monomios);
        } else {
            funciones = crear_funciones_usuario(num_funciones,
                       opciones.num_variables, opciones.num_monomios);
        }

        if (funciones == NULL) {
            fprintf(stderr, "Error al crear las funciones.\n");
            return 1;
        }

        if (opciones.opcion_punto == 1) {
            punto = crear_punto(opciones.num_variables);
        } else {
            punto = crear_punto_usuario(opciones.num_variables);
        }
    }

    if (funciones == NULL || punto == NULL) {
        fprintf(stderr, "Error al crear el problema.\n");
        if (funciones != NULL) liberar_funciones(funciones, num_funciones);
        free(punto);
        return 1;
    }

    /* CALCULAR GRADIENTES */
    gradientes = crear_gradientes(funciones, num_funciones);
    if (gradientes == NULL) {
        fprintf(stderr, "Error al reservar memoria para gradientes.\n");
        liberar_funciones(funciones, num_funciones);
        free(punto);
        return 1;
    }

    if (opciones.modo == 1) {
        double inicio = reloj_ms();
        calcular_gradientes(funciones, num_funciones, punto, gradientes);
        printf("Tiempo secuencial: %.6f ms\n", reloj_ms() - inicio);

    } else if (opciones.modo == 2) {
        printf("\nAviso: OpenMP todavia no esta implementado.\n");
        printf("Se ejecutara el calculo secuencial.\n");

        calcular_gradientes(funciones, num_funciones, punto, gradientes);
    }
#ifdef CON_CUDA
    else if (opciones.modo == 3) {
        // Mismos datos para comprobar que la GPU resuelve el mismo problema.
        double **referencia = crear_gradientes(funciones, num_funciones);
        TiemposCUDA tiempos;

        if (referencia == NULL) {
            fprintf(stderr, "No se pudo reservar el gradiente de referencia.\n");
            estado = 1;
            goto liberar;
        }

        double inicio = reloj_ms();
        calcular_gradientes(funciones, num_funciones, punto, referencia);
        double tiempo_cpu = reloj_ms() - inicio;

        if (calcular_gradientes_cuda(funciones, num_funciones, punto,
                                     gradientes, opciones.hilos_por_bloque,
                                     &tiempos) != 0) {
            liberar_gradientes(referencia, num_funciones);
            estado = 1;
            goto liberar;
        }

        printf("\n=== COMPARACION CPU / GPU ===\n");
        printf("Bloques: %zu | Hilos por bloque: %d\n",
               tiempos.bloques, tiempos.hilos_por_bloque);
        printf("Secuencial: %.6f ms\n", tiempo_cpu);
        printf("Transferencia CPU -> GPU: %.6f ms\n", tiempos.transferencia_h2d_ms);
        printf("Computo GPU (kernel): %.6f ms\n", tiempos.computo_ms);
        printf("Transferencia GPU -> CPU: %.6f ms\n", tiempos.transferencia_d2h_ms);
        printf("Total CUDA: %.6f ms\n", tiempos.total_ms);
        if (tiempos.total_ms > 0.0)
            printf("Speedup total CPU/CUDA: %.3fx\n", tiempo_cpu / tiempos.total_ms);

        int iguales = comprobar_gradientes(funciones, num_funciones,
                                           referencia, gradientes);
        liberar_gradientes(referencia, num_funciones);
        printf("Comprobacion: %s\n", iguales ? "CORRECTA" : "ERROR");
        if (!iguales) {
            estado = 1;
            goto liberar;
        }
    }
#endif

    /* MOSTRAR RESULTADOS */
    printf("\n=== RESULTADOS ===\n");
    for (int f = 0; f < num_funciones; f++) {
        printf("Gradiente funcion %d: ", f);
        for (int v = 0; v < funciones[f].num_variables; v++) {
            printf("%.2f ", gradientes[f][v]);
        }
        printf("\n");
    }

    /* LIBERAR MEMORIA */
#ifdef CON_CUDA
liberar:
#endif
    liberar_gradientes(gradientes, num_funciones);
    liberar_funciones(funciones, num_funciones);
    free(punto);
    return estado;
}
