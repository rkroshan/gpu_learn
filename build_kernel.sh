#!/usr/bin/env bash

set -e

KERNEL_DIR="$(pwd)/linux"
CONFIG_DIR="$(pwd)/configs"
OUTPUT_DIR="${KERNEL_DIR}/build_output"
NUM_CORES=$(nproc)

usage() {
    echo "Usage: $0 [host|arm]"
    echo "  host  - Build for local host ($(uname -m))"
    echo "  arm   - Build for ARM64 (aarch64)"
    exit 1
}

if [ "$#" -ne 1 ]; then
    usage
fi

TARGET=$1
mkdir -p "${OUTPUT_DIR}"

cd ${KERNEL_DIR}

case "${TARGET}" in
    host)
        echo "=========================================="
        echo "Building Linux Kernel for Host ($(uname -m))"
        echo "=========================================="
        
        # Explicitly enforce host architecture inline to override any environment pollution
        # make ARCH=$(uname -m) defconfig
        cp -a ${CONFIG_DIR}/x86_config.config ${KERNEL_DIR}/.config
        make ARCH=$(uname -m) -j"${NUM_CORES}"
        
        if [ -f "arch/x86/boot/bzImage" ]; then
            cp arch/x86/boot/bzImage "${OUTPUT_DIR}/bzImage-host"
            echo "Success! Host kernel copied to: ${OUTPUT_DIR}/bzImage-host"
        fi
        ;;

    arm)
        echo "=========================================="
        echo "Cross-Compiling Linux Kernel for ARM64"
        echo "=========================================="
        
        if ! command -v aarch64-linux-gnu-gcc &> /dev/null; then
            echo "Error: aarch64-linux-gnu-gcc not found."
            exit 1
        fi
        
        # Variables passed inline to make commands, keeping your environment clean
        # make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- defconfig
        cp -a ${CONFIG_DIR}/arm_config.config ${KERNEL_DIR}/.config
        make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j"${NUM_CORES}"
        
        cp arch/arm64/boot/Image "${OUTPUT_DIR}/Image-arm64"
        echo "Success! ARM64 kernel copied to: ${OUTPUT_DIR}/Image-arm64"
        ;;

    *)
        echo "Invalid argument: ${TARGET}"
        usage
        ;;
esac

cd -
