savedcmd_hello.ko := ld -r -m elf_x86_64 --fatal-warnings -z noexecstack --build-id=sha1  -T /home/rkroshan/gpu_learn/linux/scripts/module.lds -o hello.ko hello.o hello.mod.o .module-common.o
