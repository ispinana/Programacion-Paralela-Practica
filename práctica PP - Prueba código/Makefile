CC = gcc
NVCC ?= nvcc
CFLAGS ?= -O2 -Wall -Wextra -std=c11
CPPFLAGS += -D_POSIX_C_SOURCE=200809L
NVCCFLAGS ?= -O2 -std=c++14
# Usar OPENMP=1 si se integra con una version local que ya usa OpenMP.
ifeq ($(OPENMP),1)
CFLAGS += -fopenmp
LDLIBS += -fopenmp
NVCCFLAGS += -Xcompiler=-fopenmp
endif
# Ejemplo: make cuda CUDA_ARCH=sm_86 (ajustar a la GPU del servidor).
ifneq ($(strip $(CUDA_ARCH)),)
NVCCFLAGS += -arch=$(CUDA_ARCH)
endif

COMMON = gradiente.o casos_prueba.o
.PHONY: all cpu cuda benchmark test clean
all: cuda
cpu: gradientes_cpu
cuda: gradientes_cuda
benchmark: benchmark_cuda
test: test_cuda

gradientes_cpu: main_cpu.o menu_cpu.o $(COMMON)
	$(CC) $^ $(LDLIBS) -lm -o $@

gradientes_cuda: main_cuda.o menu_cuda.o $(COMMON) gradiente_cuda.o
	$(NVCC) $(NVCCFLAGS) $^ -o $@

benchmark_cuda: benchmark_cuda.o $(COMMON) gradiente_cuda.o
	$(NVCC) $(NVCCFLAGS) $^ -o $@

test_cuda: test_cuda.o $(COMMON) gradiente_cuda.o
	$(NVCC) $(NVCCFLAGS) $^ -o $@

main_cpu.o: main.c menu.h gradiente.h casos_prueba.h mediciones.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
menu_cpu.o: menu.c menu.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
main_cuda.o: main.c menu.h gradiente.h casos_prueba.h gradiente_cuda.h mediciones.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -DCON_CUDA -c $< -o $@
menu_cuda.o: menu.c menu.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -DCON_CUDA -c $< -o $@
gradiente_cuda.o: gradiente_cuda.cu gradiente_cuda.h gradiente.h
	$(NVCC) $(NVCCFLAGS) -c $< -o $@
gradiente.o: gradiente.c gradiente.h
casos_prueba.o: casos_prueba.c casos_prueba.h gradiente.h
benchmark_cuda.o: benchmark_cuda.c gradiente_cuda.h mediciones.h casos_prueba.h
test_cuda.o: test_cuda.c gradiente_cuda.h mediciones.h casos_prueba.h

clean:
	rm -f *.o gradientes_cpu gradientes_cuda benchmark_cuda test_cuda
