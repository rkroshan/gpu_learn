
sh build_ram_rootfs.sh
qemu-system-x86_64   -kernel linux/arch/x86/boot/bzImage   -initrd initramfs.cpio   -nographic   -append console=ttyS0
