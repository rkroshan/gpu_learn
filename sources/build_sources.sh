rm -rf *.output
gcc -static render.c -o render.output
gcc -static -I/home/rkroshan/gpu_learn/modules/my_stub_drm test_stub_gem.c -o test_stub_gem.output

cp -a *.output $2/.
