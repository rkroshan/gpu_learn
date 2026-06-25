TARGET ?= host
# Find all Makefiles inside subdirectories under modules/
MODULE_MAKEFILES := $(wildcard */Makefile)

# Extract just the directory paths (e.g., "modules/hello/" becomes "modules/hello")
MODULES := $(patsubst %/,%,$(dir $(MODULE_MAKEFILES)))

KDIR := /home/rkroshan/gpu_learn/linux
INITRAMFS_DIR := /home/rkroshan/gpu_learn/rootfs

# 1. Setup Architecture-Specific Variables Dynamically
ifeq ($(TARGET),host)
    ARCH_FLAGS := ARCH=$(shell uname -m)
else ifeq ($(TARGET),arm)
    ARCH_FLAGS := ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-
endif

.PHONY: all clean $(MODULES)

# Default target builds all discovered modules
all: clean $(MODULES)

# Rule to build each dynamically discovered module directory
$(MODULES):
	@echo "=========================================="
	@echo "Dynamically building module in: $@"
	@echo "=========================================="
	$(MAKE) -C $@ KDIR=$(KDIR) $(ARCH_FLAGS) INITRAMFS_DIR=$(INITRAMFS_DIR)

# Rule to clean all discovered module directories
clean:
	@for dir in $(MODULES); do \
		$(MAKE) -C $$dir KDIR=$(KDIR) $(ARCH_FLAGS) INITRAMFS_DIR=$(INITRAMFS_DIR) clean; \
	done

debug:
	@echo "Found Makefiles: $(MODULE_MAKEFILES)"
	@echo "Extracted Modules: $(MODULES)"