
TARGET ?= host

all : build run

build:
	./build_kernel.sh $(TARGET)

run:
	./run.sh $(TARGET)