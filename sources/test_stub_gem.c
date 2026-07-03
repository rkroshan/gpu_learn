#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <stdint.h>

#include "my_stub_drm.h"

int main(void) 
{
    int fd;
    struct drm_my_stub_create_bo create_args = {0};
    struct drm_my_stub_map_bo map_args = {0};
    struct drm_my_stub_execbuf exec_args = {0};
    uint32_t *cmd_stream = NULL;

    printf("========================================================\n");
    printf("[USERSPACE] Starting Stage 6 Command Execution Test App\n");
    printf("========================================================\n\n");

    /* 1. Open the device node */
    fd = open("/dev/dri/card1", O_RDWR);
    if (fd < 0) {
        perror("[!] ERROR: Failed to open device file");
        return -1;
    }
    printf("[USERSPACE] Phase 1: Device opened successfully.\n");

    /* 2. Allocate a small 4KB buffer to hold our command stream */
    create_args.size = 4096; 
    if (ioctl(fd, DRM_IOCTL_MY_STUB_CREATE_BO, &create_args) < 0) {
        perror("[!] ERROR: Buffer creation failed");
        close(fd);
        return -1;
    }
    printf("[USERSPACE] Phase 2: Created command buffer (Handle ID: %u).\n", create_args.handle);

    /* 3. Retrieve the fake offset ticket for mapping */
    map_args.handle = create_args.handle;
    if (ioctl(fd, DRM_IOCTL_MY_STUB_MAP_BO, &map_args) < 0) {
        perror("[!] ERROR: Map ticket retrieval failed");
        close(fd);
        return -1;
    }

    /* 4. Map the buffer so the CPU can write instructions to it */
    cmd_stream = mmap(NULL, create_args.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, map_args.offset);
    if (cmd_stream == MAP_FAILED) {
        perror("[!] ERROR: mmap failed");
        close(fd);
        return -1;
    }
    printf("[USERSPACE] Phase 3: Mapped command buffer to virtual pointer %p.\n", cmd_stream);

    /* 5. Bake the graphics hardware payload into the buffer */
    printf("[USERSPACE] Phase 4: Writing hardware instructions into stream...\n");
    cmd_stream[0] = MY_STUB_OP_NOP;
    cmd_stream[1] = MY_STUB_OP_CLEAR_COLOR;
    cmd_stream[2] = MY_STUB_OP_DRAW_TRIANGLE;
    cmd_stream[3] = MY_STUB_OP_FLUSH;  /* Hardware execution barrier */

    /* 6. Dispatch the command packet sequence using EXECBUF */
    exec_args.handle = create_args.handle;
    exec_args.num_commands = 4; // We wrote exactly 4 opcodes
    
    printf("[USERSPACE] Phase 5: Dispatched EXECBUF submission ring request to kernel...\n\n");
    if (ioctl(fd, DRM_IOCTL_MY_STUB_EXECBUF, &exec_args) < 0) {
        perror("[!] ERROR: EXECBUF submission failed");
        munmap(cmd_stream, create_args.size);
        close(fd);
        return -1;
    }
    printf("[USERSPACE] SUCCESS6: Kernel parser completed job processing successfully!\n\n");

    /* 7. Teardown resource footprint */
    munmap(cmd_stream, create_args.size);
    close(fd);

    printf("========================================================\n");
    printf("[USERSPACE] Test sequence finalized cleanly. Exiting.\n");
    printf("========================================================\n");

    return 0;
}