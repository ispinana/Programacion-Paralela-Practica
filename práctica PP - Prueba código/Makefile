CC = gcc
NVCC ?= nvcc
CFLAGS ?= -O2 -Wall -Wextra -std=c11
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
NVCCFLAGS ?= -O2 -std=c++14
CUDART ?= shared
OMPFLAGS = -fopenmp

# Opcionales, segun el equipo: CUDA_ARCH=sm_XX o CUDA_HOST_COMPILER=/ruta/g++
ifneq ($(strip $(CUDA_ARCH)),)
NVCCFLAGS += -arch=$(CUDA_ARCH)
endif
ifneq ($(strip $(CUDA_HOST_COMPILER)),)
NVCCFLAGS += -ccbin="$(CUDA_HOST_COMPILER)"
endif

COMMON = gradiente.o casos_prueba.o gradiente_omp.o

.PHONY: all secuencial openmp cpu cuda test-cpu test-cuda benchmark clean
all: cpu
cpu secuencial openmp: gradientes_cpu
cuda: gradientes_cuda
test-cpu: test_cpu
test-cuda: test_cuda
benchmark: benchmark_cuda

gradientes_cpu: main_cpu.o menu_cpu.o $(COMMON)
	$(CC) $(OMPFLAGS) $^ -lm -o $@

gradientes_cuda: main_cuda.o menu_cuda.o $(COMMON) gradiente_cuda.o
	$(NVCC) $(NVCCFLAGS) --cudart=$(CUDART) -Xcompiler=$(OMPFLAGS) $^ -lm -o $@

test_cpu: test_cpu.o $(COMMON)
	$(CC) $(OMPFLAGS) $^ -lm -o $@

test_cuda: test_cuda.o $(COMMON) gradiente_cuda.o
	$(NVCC) $(NVCCFLAGS) --cudart=$(CUDART) -Xcompiler=$(OMPFLAGS) $^ -lm -o $@

benchmark_cuda: benchmark_cuda.o gradiente.o casos_prueba.o gradiente_cuda.o
	$(NVCC) $(NVCCFLAGS) --cudart=$(CUDART) $^ -lm -o $@

main_cpu.o: main.c menu.h gradiente.h gradiente_omp.h casos_prueba.h mediciones.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -c $< -o $@
menu_cpu.o: menu.c menu.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
main_cuda.o: main.c menu.h gradiente.h gradiente_omp.h casos_prueba.h mediciones.h gradiente_cuda.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -DCON_CUDA -c $< -o $@
menu_cuda.o: menu.c menu.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -DCON_CUDA -c $< -o $@

gradiente_omp.o: gradiente_omp.c gradiente_omp.h gradiente.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -c $< -o $@
gradiente_cuda.o: gradiente_cuda.cu gradiente_cuda.h gradiente.h mediciones.h
	$(NVCC) $(NVCCFLAGS) $(CPPFLAGS) -c $< -o $@
gradiente.o: gradiente.c gradiente.h
casos_prueba.o: casos_prueba.c casos_prueba.h gradiente.h

test_cpu.o: test_gradientes.c gradiente_omp.h casos_prueba.h mediciones.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -c $< -o $@
test_cuda.o: test_gradientes.c gradiente_omp.h gradiente_cuda.h casos_prueba.h mediciones.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -DCON_CUDA -c $< -o $@
benchmark_cuda.o: benchmark_cuda.c gradiente_cuda.h casos_prueba.h mediciones.h

clean:
	rm -f *.o gradientes_cpu gradientes_cuda test_cpu test_cuda benchmark_cuda
