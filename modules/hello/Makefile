# 1. Find the first .c file in the current directory
SRC_FILE := $(wildcard *.c)

# 2. Strip the '.c' extension and append '.o' (e.g., hello.c -> hello.o)
# obj-m expects the object file name to register the module target
obj-m := $(SRC_FILE:.c=.o)
objko := $(obj-m:.o=.ko)

# KDIR defaults to host, but can be overridden by the parent Makefile
KDIR ?= /lib/modules/$(shell uname -r)/build

all: clean build copy

build:
	$(MAKE) -C $(KDIR) M=$(shell pwd) modules

clean:
	$(MAKE) -C $(KDIR) M=$(shell pwd) clean

copy:
	cp -a $(shell pwd)/$(objko) $(INITRAMFS_DIR)/.
	