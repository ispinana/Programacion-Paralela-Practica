#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"

static int leer_entero(const char *mensaje, int minimo, int maximo) {
    int valor;
    int c;

    while (1) {
        printf("%s", mensaje);
        fflush(stdout);
        int leidos = scanf("%d", &valor);
        if (leidos == EOF)
            exit(EXIT_FAILURE);

        if (leidos == 1 && valor >= minimo && valor <= maximo) {
            while ((c = getchar()) != '\n' && c != EOF) {}
            return valor;
        }
        while ((c = getchar()) != '\n' && c != EOF) {}
        printf("Opcion no valida. Intentalo de nuevo.\n");
    }
}

static int elegir_modo(int argc, char **argv) {
    const char *modos[] = {"secuencial", "openmp",
#ifdef CON_CUDA
                           "cuda",
#endif
    };
    const int cantidad = sizeof(modos) / sizeof(modos[0]);

    printf("\n=== MODO DE EJECUCION ===\n");
    if (argc == 1) {
        for (int i = 0; i < cantidad; ++i)
            printf("%d. %s\n", i + 1, modos[i]);
        return leer_entero("Elige una opcion: ", 1, cantidad);
    }

    // Code::Blocks pasa el modo correspondiente al objetivo seleccionado.
    for (int i = 0; i < cantidad; ++i) {
        if (argc == 2 && strcmp(argv[1], modos[i]) == 0) {
            printf("%s\n", modos[i]);
            return i + 1;
        }
    }
    fprintf(stderr, "Modo no valido. Ejecuta %s sin argumentos para ver el menu.\n", argv[0]);
    exit(EXIT_FAILURE);
}

OpcionesMenu mostrar_menu(int argc, char **argv) {
    OpcionesMenu opciones = {0};
    opciones.modo = elegir_modo(argc, argv);

    if (opciones.modo == 2) {
        opciones.num_hilos_omp = leer_entero("Numero de hilos OpenMP: ", 1, 256);
    }
#ifdef CON_CUDA
    if (opciones.modo == 3) {
        printf("\n=== ESTRATEGIA CUDA ===\n");
        printf("1. Un hilo por derivada parcial\n");
        printf("2. Reduccion de monomios en memoria compartida\n");
        opciones.estrategia_cuda = leer_entero("Elige una opcion: ", 1, 2);

        do {
            opciones.hilos_por_bloque = leer_entero(
                "Hilos por bloque (ej. 32, 64, 128, 256, 512): ", 1, 1024);

            if (opciones.estrategia_cuda == 1 ||
                (opciones.hilos_por_bloque &
                 (opciones.hilos_por_bloque - 1)) == 0)
                break;

            printf("Para la reduccion, usa una potencia de dos.\n");
        } while (1);
    }
#endif

    printf("\n=== TIPO DE PROBLEMA ===\n");
    printf("1. Caso basico conocido\n2. Problema personalizado\n");
    opciones.tipo_problema = leer_entero("Elige una opcion: ", 1, 2);

    if (opciones.tipo_problema == 2) {
        printf("\nEjemplo: f(x, y, z) = 3xy + 4yz + 5\n");
        printf("  1 FUNCIÓN con 3 VARIABLES (x, y, z) y 3 MONOMIOS (3xy, 4yz, 5).\n");
        printf("  En 3xy, el COEFICIENTE es 3 y los EXPONENTES son x=1, y=1, z=0.\n\n");
        opciones.num_funciones = leer_entero("Numero de funciones: ", 1, 1000000);
        opciones.num_variables = leer_entero("Numero de variables: ", 1, 1000000);
        opciones.num_monomios = leer_entero("Numero de monomios por funcion: ", 1, 1000000);

        printf("\n=== COMO CREAR LAS FUNCIONES ===\n");
        printf("1. Generar automaticamente\n2. Introducir manualmente\n");
        opciones.opcion_funciones = leer_entero("Elige una opcion: ", 1, 2);

        printf("\n=== COMO CREAR EL PUNTO ===\n");
        printf("1. Generar automaticamente\n2. Introducir manualmente\n");
        opciones.opcion_punto = leer_entero("Elige una opcion: ", 1, 2);
    }

    return opciones;
}
