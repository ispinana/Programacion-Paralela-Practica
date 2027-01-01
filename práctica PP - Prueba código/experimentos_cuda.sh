#!/usr/bin/env bash
# Ejecutar tras make benchmark. Los resultados son CSV de mediciones reales.
set -euo pipefail

rep="${1:-10}"
salida="${2:-resultados_cuda.csv}"
tmp=$(mktemp)
fila=$(mktemp)
trap 'rm -f "$tmp" "$fila"' EXIT
primera=1

# F N M. Primero escalares y despues sistemas.
casos=(
    "1 3 4"
    "1 3 4096"
    "1 128 512"
    "32 64 256"
    "128 128 256"
)
for caso in "${casos[@]}"; do
    read -r F N M <<< "$caso"
    for estrategia in 1 2; do
        for B in 32 64 128 256 512; do
            echo "F=$F N=$N M=$M estrategia=$estrategia B=$B" >&2
            ./benchmark_cuda "$F" "$N" "$M" "$estrategia" "$B" "$rep" > "$fila"
            if (( primera )); then
                cat "$fila" >> "$tmp"
                primera=0
            else
                tail -n +2 "$fila" >> "$tmp"
            fi
        done
    done
done
mv "$tmp" "$salida"
echo "CSV guardado: $salida" >&2
