#include <stdio.h>
#include <stdlib.h>
#include "menu.h"
#include "gradiente.h"
#include "gradiente_omp.h"
#include "casos_prueba.h"
#include "mediciones.h"

#ifdef CON_CUDA
#include "gradiente_cuda.h"
#endif

static void esperar_enter(void) {
    int c;
    printf("\nPulsa ENTER para finalizar...");
    fflush(stdout);
    while ((c = getchar()) != '\n' && c != EOF) {
    }
}

int main(int argc, char **argv) {
    OpcionesMenu opciones = mostrar_menu(argc, argv);
    int num_funciones = opciones.num_funciones;
    Function *funciones = NULL;
    double *punto = NULL;
    double **gradientes = NULL;
    double **referencia = NULL;
    int estado = 1;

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
            goto liberar;
        }

        if (opciones.opcion_punto == 1) {
            punto = crear_punto(opciones.num_variables);
        } else {
            punto = crear_punto_usuario(opciones.num_variables);
        }
    }

    if (funciones == NULL || punto == NULL) {
        fprintf(stderr, "Error al crear el problema.\n");
        goto liberar;
    }

    gradientes = crear_gradientes(funciones, num_funciones);
    if (gradientes == NULL) {
        fprintf(stderr, "Error al reservar memoria para gradientes.\n");
        goto liberar;
    }

    /* CALCULAR GRADIENTES */
    if (opciones.modo == 1) {
        double inicio = reloj_ms();
        calcular_gradientes(funciones, num_funciones, punto, gradientes);
        printf("Tiempo secuencial: %.6f ms\n", reloj_ms() - inicio);
    } else {
        // La referencia usa exactamente las mismas funciones y punto.
        referencia = crear_gradientes(funciones, num_funciones);
        if (!referencia) {
            fprintf(stderr, "Error al reservar la referencia secuencial.\n");
            goto liberar;
        }

        double inicio = reloj_ms();
        calcular_gradientes(funciones, num_funciones, punto, referencia);
        double tiempo_cpu = reloj_ms() - inicio;
        printf("\nTiempo secuencial: %.6f ms\n", tiempo_cpu);

        if (opciones.modo == 2) {
            inicio = reloj_ms();
            calcular_gradientes_omp(funciones, num_funciones, punto,
                                     gradientes, opciones.num_hilos_omp);
            double tiempo_omp = reloj_ms() - inicio;
            printf("Tiempo OpenMP (%d hilos solicitados): %.6f ms\n",
                   opciones.num_hilos_omp, tiempo_omp);
            if (tiempo_omp > 0.0)
                printf("Speedup CPU/OpenMP: %.3fx\n", tiempo_cpu / tiempo_omp);
        }
#ifdef CON_CUDA
        else if (opciones.modo == 3) {
            TiemposCUDA tiempos;

            if (calcular_gradientes_cuda(funciones, num_funciones, punto,
                    gradientes, opciones.estrategia_cuda,
                    opciones.hilos_por_bloque, &tiempos) != 0)
                goto liberar;

            printf("\n=== TIEMPOS CUDA ===\n");
            printf("Estrategia: %s\n", opciones.estrategia_cuda == 1 ?
                   "Un hilo por derivada" : "Reduccion de monomios");
            printf("Bloques: %zu | Hilos por bloque: %d\n",
                   tiempos.bloques, tiempos.hilos_por_bloque);
            printf("Transferencia CPU -> GPU: %.6f ms\n", tiempos.transferencia_h2d_ms);
            printf("Computo GPU (kernel): %.6f ms\n", tiempos.computo_ms);
            printf("Transferencia GPU -> CPU: %.6f ms\n", tiempos.transferencia_d2h_ms);
            printf("Tiempo total CUDA: %.6f ms\n", tiempos.total_ms);
            if (tiempos.total_ms > 0.0)
                printf("Speedup CPU/CUDA total: %.3fx\n", tiempo_cpu / tiempos.total_ms);
        }
#endif
        else {
            fprintf(stderr, "Modo no disponible.\n");
            goto liberar;
        }

        int correctos = comprobar_gradientes(funciones, num_funciones,
                                             referencia, gradientes);
        printf("Comprobacion respecto al secuencial: %s\n",
               correctos ? "CORRECTA" : "ERROR");
        if (!correctos)
            goto liberar;
    }

    mostrar_resultados(funciones, num_funciones, punto, gradientes);
    estado = 0;

liberar:
    liberar_gradientes(referencia, num_funciones);
    liberar_gradientes(gradientes, num_funciones);
    liberar_funciones(funciones, num_funciones);
    free(punto);
    esperar_enter();
    return estado;
}
