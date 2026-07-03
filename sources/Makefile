
TARGET ?= host

INITRAMFS_DIR ?= /home/rkroshan/gpu_learn/rootfs

all : clean build

build:
	./build_sources.sh $(TARGET) $(INITRAMFS_DIR)

clean:
	rm -rf $(INITRAMFS_DIR)/*.output
