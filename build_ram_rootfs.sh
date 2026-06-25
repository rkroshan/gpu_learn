#using busybox-static
cd rootfs
make -C /home/rkroshan/gpu_learn/modules TARGET=$1
find . | cpio -o --format=newc > ../initramfs.cpio
cd -