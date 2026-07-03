
#!/usr/bin/env bash

set -e

# TARGET="${1:-host}" # Default to 'host' if no argument is provided
TARGET=$1 # Default to 'host' if no argument is provided
KERNEL_DIR="$(pwd)/linux"
BUILD_DIR="${KERNEL_DIR}/build_output"
INITRAMFS_DIR="$(pwd)/rootfs"
INITRAMFS_IMG="${INITRAMFS_DIR}/../initramfs.cpio"
SOURCES_DIR="/home/rkroshan/gpu_learn/sources"

usage() {
    echo "Usage: $0 [host|arm]"
    echo "Default target is 'host' if omitted."
    exit 1
}

if [ "${TARGET}" != "host" ] && [ "${TARGET}" != "arm" ]; then
    echo "Invalid target: ${TARGET}"
    usage
fi

# -----------------------------------------------------------------
# 1. Build a Quick, Minimal Root Filesystem (initramfs)
# -----------------------------------------------------------------
build_initramfs() {
    sh build_ram_rootfs.sh ${TARGET}
    echo "Initramfs built successfully at: ${INITRAMFS_IMG}"
}

build_sources() {
    make -C ${SOURCES_DIR} INITRAMFS_DIR=${INITRAMFS_DIR} TARGET=${TARGET}
}

# -----------------------------------------------------------------
# 2. Launch QEMU Based on Argument
# -----------------------------------------------------------------
launch_qemu() {
    build_sources
    build_initramfs

    case "${TARGET}" in
        host)
            echo "=========================================="
            echo "Launching QEMU for Native Host (x86_64)"
            echo "=========================================="
            
            KERNEL_BIN="${BUILD_DIR}/bzImage-host"
            if [ ! -f "${KERNEL_BIN}" ]; then
                # Fallback check inside the local kernel architecture tree
                KERNEL_BIN="arch/x86/boot/bzImage"
            fi

            if [ ! -f "${KERNEL_BIN}" ]; then
                echo "Error: Host kernel binary not found! Please run your build script first."
                exit 1
            fi

            qemu-system-x86_64 \
                -kernel "${KERNEL_BIN}" \
                -initrd "${INITRAMFS_IMG}" \
                -append "console=ttyS0" \
                -nographic \
                -m 1G
            ;;

        arm)
            echo "=========================================="
            echo "Launching QEMU for ARM64 (aarch64)"
            echo "=========================================="

            KERNEL_BIN="${BUILD_DIR}/Image-arm64"
            if [ ! -f "${KERNEL_BIN}" ]; then
                KERNEL_BIN="arch/arm64/boot/Image"
            fi

            if [ ! -f "${KERNEL_BIN}" ]; then
                echo "Error: ARM64 kernel binary not found! Please run your build script first."
                exit 1
            fi

            qemu-system-aarch64 \
                -cpu cortex-a57 \
                -M virt \
                -smp 2 \
                -m 2G \
                -kernel "${KERNEL_BIN}" \
                -initrd "${INITRAMFS_IMG}" \
                -append "console=ttyAMA0 earlycon=pl011,mmio32,0x09000000" \
                -nographic
            ;;
    esac
}

launch_qemu