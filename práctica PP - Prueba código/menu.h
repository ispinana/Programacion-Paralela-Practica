#ifndef MENU_H
#define MENU_H

typedef struct {
    int modo;
    int num_hilos_omp;
    int estrategia_cuda;
    int hilos_por_bloque;
    int tipo_problema;
    int num_funciones;
    int num_variables;
    int num_monomios;
    int opcion_funciones;
    int opcion_punto;
} OpcionesMenu;

OpcionesMenu mostrar_menu(int argc, char **argv);

#endif
