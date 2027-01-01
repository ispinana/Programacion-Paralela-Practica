#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <errno.h>
#include <limits.h>
#include <ctype.h>
#include <string.h>

#include "casos_prueba.h"

/* Inicializar punteros a NULL permite liberar una reserva parcial. */
static int reservar_monomios(Function *f, int num_variables, int num_monomios) {
    f->num_variables = num_variables;
    f->num_monomios = num_monomios;
    f->monomios = calloc(num_monomios, sizeof(Monomio));
    if (!f->monomios)
        return 0;
    for (int m = 0; m < num_monomios; ++m) {
        f->monomios[m].exponentes = calloc(num_variables, sizeof(int));
        if (!f->monomios[m].exponentes)
            return 0;
    }
    return 1;
}

/* Leer una linea completa impide que quede un Enter pendiente. */
static int leer_linea(char *linea, size_t tam) {
    if (!fgets(linea, tam, stdin))
        return 0;
    if (!strchr(linea, '\n') && !feof(stdin)) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {}
        return -1;
    }
    return 1;
}

static int resto_valido(const char *p) {
    while (isspace((unsigned char)*p))
        ++p;
    return *p == '\0';
}

static int leer_double(double *valor) {
    char linea[256], *fin;
    int leido;
    while ((leido = leer_linea(linea, sizeof(linea))) != 0) {
        errno = 0;
        double x = strtod(linea, &fin);
        if (leido == 1 && fin != linea && !errno && isfinite(x) && resto_valido(fin)) {
            *valor = x;
            return 1;
        }
        printf("Valor numerico no valido. Repita: ");
        fflush(stdout);
    }
    return 0;
}

static int leer_exponente(int *valor) {
    char linea[256], *fin;
    int leido;
    while ((leido = leer_linea(linea, sizeof(linea))) != 0) {
        errno = 0;
        long x = strtol(linea, &fin, 10);
        if (leido == 1 && fin != linea && !errno &&
            x >= 0 && x <= INT_MAX && resto_valido(fin)) {
            *valor = (int)x;
            return 1;
        }
        printf("Introduzca un exponente entero no negativo: ");
        fflush(stdout);
    }
    return 0;
}


Function *crear_caso_basico(int *num_funciones) {
    *num_funciones = 2;
    Function *funciones = calloc(*num_funciones, sizeof(Function));
    if (!funciones)
        return NULL;

    /* ============================================================
       FUNCIÓN 0
       f1(x,y,z) = 3xy + 4yz + 2x + 5
       ============================================================ */
    if (!reservar_monomios(&funciones[0], 3, 4)) {
        liberar_funciones(funciones, *num_funciones);
        return NULL;
    }

    // 3xy
    funciones[0].monomios[0].coeficiente = 3;
    funciones[0].monomios[0].exponentes[0] = 1;
    funciones[0].monomios[0].exponentes[1] = 1;

    // 4yz
    funciones[0].monomios[1].coeficiente = 4;
    funciones[0].monomios[1].exponentes[1] = 1;
    funciones[0].monomios[1].exponentes[2] = 1;

    // 2x
    funciones[0].monomios[2].coeficiente = 2;
    funciones[0].monomios[2].exponentes[0] = 1;

    // 5
    funciones[0].monomios[3].coeficiente = 5;

    /* ============================================================
       FUNCIÓN 1
       f2(x,y,z) = x² + yz + 3z
       ============================================================ */
    if (!reservar_monomios(&funciones[1], 3, 3)) {
        liberar_funciones(funciones, *num_funciones);
        return NULL;
    }

    // x²
    funciones[1].monomios[0].coeficiente = 1;
    funciones[1].monomios[0].exponentes[0] = 2;

    // yz
    funciones[1].monomios[1].coeficiente = 1;
    funciones[1].monomios[1].exponentes[1] = 1;
    funciones[1].monomios[1].exponentes[2] = 1;

    // 3z
    funciones[1].monomios[2].coeficiente = 3;
    funciones[1].monomios[2].exponentes[2] = 1;

    return funciones;
}

double *crear_punto_basico() {
    double *punto = malloc(3 * sizeof(double));
    if (!punto)
        return NULL;

    punto[0] = 1.0;
    punto[1] = 2.0;
    punto[2] = 3.0;

    return punto;
}


Function *crear_funciones_prueba(int num_funciones, int num_variables, int num_monomios) {
    Function *funciones = calloc(num_funciones, sizeof(Function));
    if (!funciones)
        return NULL;

    for(int f = 0; f < num_funciones; f++) {
        if (!reservar_monomios(&funciones[f], num_variables, num_monomios)) {
            liberar_funciones(funciones, num_funciones);
            return NULL;
        }

        for(int m = 0; m < num_monomios; m++) {

            // Coeficiente entre 1 y 5, dependiendo de "f" y "m" para que no todos los monomios sean iguales
            funciones[f].monomios[m].coeficiente = (double) (((f + m) % 5) + 1);

            int variable1 = (f + m) % num_variables;

            funciones[f].monomios[m].exponentes[variable1] = 1 + ((f + m) % 2);

            if(num_variables > 1 && m % 2 == 0) {
                int desplazamiento = 1 + (m % (num_variables - 1));
                int variable2 = (variable1 + desplazamiento) % num_variables;

                funciones[f].monomios[m].exponentes[variable2] = 1;
            }
        }
    }

    return funciones;
}

static void mostrar_variable(int v, int n) {
    if (n <= 3)
        putchar("xyz"[v]);
    else
        printf("x%d", v + 1);
}

static void mostrar_firma(int f, int n) {
    printf("f%d(", f + 1);
    for (int v = 0; v < n; ++v) {
        if (v) printf(", ");
        mostrar_variable(v, n);
    }
    printf(")");
}

static void mostrar_monomio(const Monomio *m, int n, int primero) {
    double c = m->coeficiente;
    if (c == 0) {
        printf("0");
        return;
    }
    if (!primero)
        printf(c < 0 ? " - " : " + ");
    else if (c < 0)
        printf("-");

    int tiene_factor = fabs(c) != 1;
    if (tiene_factor) printf("%.15g", fabs(c));
    for (int v = 0; v < n; ++v) {
        int e = m->exponentes[v];
        if (!e) continue;
        if (n > 3 && tiene_factor) printf("*");
        mostrar_variable(v, n);
        if (e > 1) printf("^%d", e);
        tiene_factor = 1;
    }
    if (!tiene_factor) printf("1");
}

void mostrar_resultados(const Function *funciones, int cantidad,
                        const double *punto, double **gradientes) {
    int n = funciones[0].num_variables;
    printf("\n=== RESULTADOS ===\nPunto de evaluación: ");
    for (int v = 0; v < n; ++v) {
        if (v) printf(", ");
        mostrar_variable(v, n);
        printf(" = %.15g", punto[v]);
    }
    printf("\n");

    for (int f = 0; f < cantidad; ++f) {
        printf("\n");
        mostrar_firma(f, n);
        printf(" = ");
        int primero = 1;
        for (int m = 0; m < funciones[f].num_monomios; ++m) {
            const Monomio *mon = &funciones[f].monomios[m];
            if (mon->coeficiente == 0) continue;
            mostrar_monomio(mon, n, primero);
            primero = 0;
        }
        if (primero) printf("0");
        printf("\n");
        for (int v = 0; v < n; ++v) {
            printf("  ∂f%d/∂", f + 1);
            mostrar_variable(v, n);
            printf(" = %.15g\n", gradientes[f][v]);
        }
        printf("  Gradiente de f%d = (", f + 1);
        for (int v = 0; v < n; ++v)
            printf("%s%.15g", v ? ", " : "", gradientes[f][v]);
        printf(")\n");
    }
}

Function *crear_funciones_usuario(int num_funciones, int num_variables, int num_monomios) {
    Function *funciones = calloc(num_funciones, sizeof(Function));

    if(funciones == NULL) {
        printf("Error reservando memoria para las funciones.\n");
        return NULL;
    }

    for(int f = 0; f < num_funciones; f++) {
        if (!reservar_monomios(&funciones[f], num_variables, num_monomios)) {
            liberar_funciones(funciones, num_funciones);
            return NULL;
        }

        printf("\n=== FUNCIÓN ");
        mostrar_firma(f, num_variables);
        printf(" ===\n");
        printf("Usa exponente 0 si la variable no aparece y 1 si aparece sin potencia.\n");
        printf("Para una constante, introduce 0 en todos los exponentes.\n");

        for(int m = 0; m < num_monomios; m++) {
            printf("\nMONOMIO %d de %d de f%d\n", m + 1, num_monomios, f + 1);
            printf("COEFICIENTE (incluye el signo): ");
            fflush(stdout);
            if (!leer_double(&funciones[f].monomios[m].coeficiente)) {
                liberar_funciones(funciones, num_funciones);
                return NULL;
            }


            for(int v = 0; v < num_variables; v++) {
                printf("EXPONENTE de ");
                mostrar_variable(v, num_variables);
                printf(": ");
                fflush(stdout);
                if (!leer_exponente(&funciones[f].monomios[m].exponentes[v])) {
                    liberar_funciones(funciones, num_funciones);
                    return NULL;
                }
            }
            printf("El MONOMIO %d es: ", m + 1);
            mostrar_monomio(&funciones[f].monomios[m], num_variables, 1);
            printf("\n");
        }
    }

    return funciones;
}

double *crear_punto(int num_variables) {
    double *punto = calloc(num_variables, sizeof(double));
    if (!punto)
        return NULL;

    for(int i = 0; i < num_variables; i++) {
        // Patrón: x0 = 1 | x1 = 2 | x2 = 3 | x3 = 1 | x4 = 2 | x5 = 3
        punto[i] = (double) ((i % 3) + 1);
    }

    return punto;
}

double *crear_punto_usuario(int num_variables) {
    double *punto = malloc(num_variables * sizeof(double));

    if(punto == NULL) {
        printf("Error reservando memoria para el punto.\n");
        return NULL;
    }

    printf("\nIntroduzca el valor de cada variable: \n");

    for(int i = 0; i < num_variables; i++) {
        mostrar_variable(i, num_variables);
        printf(" = ");
        fflush(stdout);
        if (!leer_double(&punto[i])) {
            free(punto);
            return NULL;
        }
    }

    return punto;
}


double **crear_gradientes(Function *funciones, int num_funciones) {
    double **gradientes = calloc(num_funciones, sizeof(double *));
    if (!gradientes)
        return NULL;

    for(int f = 0; f < num_funciones; f++) {
        gradientes[f] = calloc(funciones[f].num_variables, sizeof(double));
        if (!gradientes[f]) {
            liberar_gradientes(gradientes, num_funciones);
            return NULL;
        }
    }

    return gradientes;
}


void liberar_funciones(Function *funciones, int num_funciones) {
    if (!funciones)
        return;
    for(int f = 0; f < num_funciones; f++) {
        if (!funciones[f].monomios)
            continue;
        for(int m = 0; m < funciones[f].num_monomios; m++){
            free(funciones[f].monomios[m].exponentes);
        }

        free(funciones[f].monomios);
    }

    free(funciones);
}

void liberar_gradientes(double **gradientes, int num_funciones){
    if (!gradientes)
        return;
    for(int f = 0; f < num_funciones; f++) {
        free(gradientes[f]);
    }

    free(gradientes);
}
