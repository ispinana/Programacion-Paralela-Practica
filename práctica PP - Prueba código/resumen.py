"""Agrupa las repeticiones por problema y bloque y calcula medianas."""

import csv
import statistics
import sys
from collections import defaultdict

origen = sys.argv[1] if len(sys.argv) > 1 else "resultados_cuda.csv"
claves = ["funciones", "variables", "monomios_por_funcion", "hilos_bloque"]
tiempos = ["secuencial_ms", "h2d_ms", "kernel_ms", "d2h_ms", "total_cuda_ms"]
grupos = defaultdict(list)

with open(origen, newline="", encoding="utf-8") as entrada:
    for fila in csv.DictReader(entrada):
        if fila["correcto"] != "1":
            raise ValueError("Hay un resultado incorrecto")
        grupos[tuple(int(fila[k]) for k in claves)].append(fila)

destino = csv.writer(sys.stdout, lineterminator="\n")
destino.writerow(claves + ["bloques", "repeticiones"] +
                 [f"mediana_{t}" for t in tiempos] + ["speedup_total"])
for clave, filas in sorted(grupos.items()):
    m = [statistics.median(float(f[t]) for f in filas) for t in tiempos]
    speedup = m[0] / m[-1] if m[-1] > 0 else float("nan")
    destino.writerow([*clave, filas[0]["bloques"], len(filas),
                      *(f"{v:.9f}" for v in m), f"{speedup:.6f}"])
