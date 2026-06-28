#using busybox-static
cd rootfs
find . | cpio -o --format=newc > ../initramfs.cpio
cd -