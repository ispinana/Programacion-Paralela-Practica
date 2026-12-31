#!/usr/bin/env bash
# Ejecutar desde la carpeta de los .c, tras make benchmark.
set -euo pipefail

rep="${1:-10}"
salida="${2:-resultados_cuda.csv}"
tmp=$(mktemp)
fila=$(mktemp)
trap 'rm -f "$tmp" "$fila"' EXIT
primera=1

# F N M: primero funcion escalar; luego matriz jacobiana.
casos=(
    "1 3 4"
    "1 64 256"
    "1 512 1024"
    "32 64 256"
    "128 128 256"
    "256 128 256"
)
for caso in "${casos[@]}"; do
    read -r F N M <<< "$caso"
    for B in 32 64 128 256 512; do
        echo "F=$F N=$N M=$M B=$B" >&2
        ./benchmark_cuda "$F" "$N" "$M" "$B" "$rep" > "$fila"
        if (( primera )); then
            cat "$fila" >> "$tmp"
            primera=0
        else
            tail -n +2 "$fila" >> "$tmp"
        fi
    done
done
mv "$tmp" "$salida"
echo "CSV guardado: $salida" >&2
