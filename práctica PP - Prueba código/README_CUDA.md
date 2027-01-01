# Cálculo de gradientes en CPU y GPU

## Comprobación en Code::Blocks

1. Abre `práctica PP - Prueba código.cbp`. Si ya estaba abierto, cierra el proyecto y vuelve a abrirlo para recargar los objetivos.
2. En la barra de compilación, selecciona un objetivo y pulsa **F9** (Build and run).
3. Introduce cada valor de la fila correspondiente y pulsa Enter después de cada uno.

| Objetivo | Entradas | Qué se prueba |
|---|---|---|
| `secuencial` | `1` | Caso básico |
| `openmp` | `4` → `1` | Cuatro hilos y caso básico |
| `cuda` | `1` → `128` → `1` | Un hilo por derivada, 128 hilos por bloque y caso básico |
| `cuda` | `2` → `128` → `1` | Reducción en memoria compartida sobre el mismo caso |

Los cuatro recorridos deben mostrar los mismos resultados.

```text
Punto de evaluación: x = 1, y = 2, z = 3

f1(x, y, z) = 3xy + 4yz + 2x + 5
  ∂f1/∂x = 8
  ∂f1/∂y = 15
  ∂f1/∂z = 8
  Gradiente de f1 = (8, 15, 8)

f2(x, y, z) = x^2 + yz + 3z
  ∂f2/∂x = 2
  ∂f2/∂y = 3
  ∂f2/∂z = 5
  Gradiente de f2 = (2, 3, 5)
```

OpenMP y CUDA también deben indicar `Comprobacion respecto al secuencial: CORRECTA`.
Pulsa Enter para terminar antes de cambiar de objetivo.

Code::Blocks utiliza el Makefile y pasa el nombre del objetivo como argumento.
Secuencial y OpenMP comparten el ejecutable `gradientes_cpu`. Es normal que
al cambiar entre ellos no se vuelva a compilar. CUDA usa `gradientes_cuda`.
En terminal, ambos ejecutables sin argumentos ofrecen un menú de modos.

## Compilación desde terminal

Desde el directorio que contiene el Makefile:
```bash
make clean
make cpu
./gradientes_cpu
nvcc --version
nvidia-smi
make cuda
./gradientes_cuda
```

El enlace usa la biblioteca compartida `libcudart.so` para evitar el error
`cannot find -lcudart_static` en equipos sin la biblioteca estática.
Si solo está disponible la estática, usa `make clean` y `make cuda CUDART=static`.

Si nvcc está instalado pero no en PATH, especificar `NVCC=/ruta/real/nvcc`.
Si necesita un compilador anfitrión compatible con el toolkit, usar
`make cuda CUDA_HOST_COMPILER=/ruta/real/g++`. Si debe especificarse la
arquitectura, obtener la capacidad de cómputo de la GPU y usar
`make cuda CUDA_ARCH=sm_XX` con el valor real. Ejecutar `make clean` antes
de cambiar opciones de compilación. No inhibir las comprobaciones de NVCC.

## Datos de entrada

La introducción manual exige exponentes enteros no negativos y valores finitos;
se comprueban reservas parciales. El generador automático conserva el patrón
original. Dimensionar los problemas de manera prudente para no agotar RAM/VRAM.

## Algoritmo, de acuerdo con el taller y los ejercicios de examen

- `potencia_cuda` y `derivar_monomio_cuda` son funciones __device__ que
  aplican la misma regla de derivación que la versión secuencial.
- `kernel_gradientes`: __global__, índice global = blockIdx.x * blockDim.x +
  threadIdx.x. Si idx < F*N, f=idx/N, v=idx%N. Un hilo suma todos los monomios
  correspondientes a la derivada parcial. No necesita barreras ni atomics.
- `kernel_gradientes_reduccion`: un bloque completo para cada derivada.
  Cada hilo procesa los monomios inicio[f]+tid, inicio[f]+tid+B, etc. Inicializa
  su parcial en shared memory, incluso si no tiene monomios (cero). Reduce por
  mitades con __syncthreads después de cada nivel. Sólo tid=0 escribe la suma.
  B debe ser potencia de dos. Todos los hilos del bloque llegan a las barreras.
- En ambas: se usa dim3 block/grid, cudaMalloc, cudaMemcpy HostToDevice,
  lanzamiento <<<grid, block>>> (con un tercer parámetro de shared memory
  para la reducción), cudaDeviceSynchronize, copia DeviceToHost y cudaFree.
- El código del host utiliza estilo C (malloc, free, clock_gettime) y el
  archivo .cu lo compila NVCC. extern "C" permite enlazar con main.c.

## Representación de datos

No se copian los punteros internos de Function y Monomio. Se aplanan
coeficientes[M_total], exponentes[M_total*N], inicio[F+1] y punto[N].
Para el caso básico inicio = [0,4,7], pues f1 tiene 4 monomios y f2 tiene 3.
La salida d_grad tiene F*N elementos, y al recuperarla se copia cada fila
al double** original. Se requiere el mismo número N de variables y un punto
común por sistema.

## Parametrización

Denotamos F funciones, N variables, M monomios por función y B hilos por bloque.
Total de componentes = F*N.

| Estrategia | Bloques | Trabajo por hilo |
|---|---:|---|
| 1 | ceil(F*N/B) | Derivada completa |
| 2 | F*N | Parte de los monomios de una derivada |

Ejemplo con F=2, N=3, B=128: estrategia 1 lanza 1 bloque con 6 hilos útiles,
estrategia 2 lanza 6 bloques, cada uno suma su derivada. En reducción se reserva
B*sizeof(double) bytes de memoria compartida por bloque. Se comprueba que la
malla y los bloques caben en el dispositivo; no se recortan silenciosamente.

## Pruebas

```bash
make test-cpu
./test_cpu
make test-cuda
./test_cuda
```

El segundo ejecutable comprueba ambas estrategias CUDA con 32, 64, 128 y 256
hilos por bloque, incluyendo función escalar del enunciado, dos funciones
con diferente M, punto cero/negativo, 1025 monomios y constante.

## Experimentos (en el servidor de prácticas)

```bash
make benchmark
# F, N, M, estrategia (1/2), hilos por bloque, repeticiones
./benchmark_cuda 1 3 4096 1 128 10
./benchmark_cuda 1 3 4096 2 128 10
bash experimentos_cuda.sh 10 resultados_cuda.csv
```

El benchmark hace calentamiento y verifica cada resultado; el CSV registra
separadamente H2D, kernel (eventos CUDA), D2H y total (reloj monotónico).
La generación y la impresión no se incluyen en el cronometraje. El total
CUDA incluye preparación, reservas, transferencia, cómputo, reconstrucción y
liberación. Speedup = tiempo secuencial / tiempo total CUDA.
Los tiempos de la simulación no son tiempos GPU. No asumir que una estrategia
es más rápida sin medirla: la reducción añade trabajo y sincronizaciones,
pero permite explotar monomios cuando apenas hay funciones o variables.
El benchmark tiene un límite preventivo de 256 MiB de memoria CPU estimada.
El experimento completo puede reducirse si algún bloque no es compatible.

Registrar por separado los casos de una función (2.1.2) y de sistemas (2.1.3).
Las pruebas y los resultados de rendimiento definitivos deben realizarse en
el servidor de prácticas, como pide el enunciado.
