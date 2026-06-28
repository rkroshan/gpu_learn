
TARGET ?= host

all : build run

build: build_kernel build_modules

build_kernel:
	./build_kernel.sh $(TARGET)

build_modules:
	make -C /home/rkroshan/gpu_learn/modules TARGET=$(TARGET)

run:
	./run.sh $(TARGET)