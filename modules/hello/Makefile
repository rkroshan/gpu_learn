obj-m += hello.o

KDIR := /home/rkroshan/gpu_learn/linux

all:
	make -C $(KDIR) M=$(PWD) modules

clean:
	make -C $(KDIR) M=$(PWD) clean