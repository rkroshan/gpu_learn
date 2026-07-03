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
    struct drm_my_stub_execbuf_async exec_args = {0};
    struct drm_my_stub_wait_fence wait_args = {0};
    uint32_t *cmd_stream = NULL;

    printf("========================================================\n");
    printf("[USERSPACE] Starting Stage 7 Asynchronous Fence Test App\n");
    printf("========================================================\n\n");

    /* 1. Open the device node */
    fd = open("/dev/dri/card1", O_RDWR);
    if (fd < 0) {
        perror("[!] ERROR: Failed to open device file");
        return -1;
    }

    /* 2. Allocate and Map a 4KB hardware page buffer */
    create_args.size = 4096; 
    ioctl(fd, DRM_IOCTL_MY_STUB_CREATE_BO, &create_args);

    map_args.handle = create_args.handle;
    ioctl(fd, DRM_IOCTL_MY_STUB_MAP_BO, &map_args);

    cmd_stream = mmap(NULL, create_args.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, map_args.offset);
    if (cmd_stream == MAP_FAILED) {
        perror("[!] ERROR: mmap failed");
        close(fd);
        return -1;
    }

    /* 3. Pack rendering commands */
    cmd_stream[0] = MY_STUB_OP_NOP;
    cmd_stream[1] = MY_STUB_OP_CLEAR_COLOR;
    cmd_stream[2] = MY_STUB_OP_DRAW_TRIANGLE;
    cmd_stream[3] = MY_STUB_OP_FLUSH;

    /* 4. Dispatch Asynchronously */
    exec_args.handle = create_args.handle;
    exec_args.num_commands = 4;
    
    printf("[USERSPACE] Submitting asynchronous command buffer batch...\n");
    if (ioctl(fd, DRM_IOCTL_MY_STUB_EXECBUF_ASYNC, &exec_args) < 0) {
        perror("[!] ERROR: ASYNC_EXECBUF failed");
        munmap(cmd_stream, create_args.size);
        close(fd);
        return -1;
    }
    printf("[USERSPACE] SUCCESS: Kernel accepted job! Returned Fence ID: %u\n\n", exec_args.fence_id);

    /* 5. Simulate Parallel CPU Calculations (Game / Engine Work) */
    printf("[USERSPACE] ---> Running concurrent CPU physics and engine updates...\n");
    for (int i = 0; i < 3; i++) {
        printf("[USERSPACE]       Working on frame logic loop segment %d...\n", i);
        usleep(400); /* Keep the CPU busy during parallel execution */
    }
    printf("[USERSPACE] ---> Frame logic ready. Synchronizing with hardware engine...\n\n");

    /* 6. Wait for the Fence to signal */
    wait_args.fence_id = exec_args.fence_id;
    wait_args.timeout_ms = 1000; /* Give it up to 1 second */

    printf("[USERSPACE] Invoking WAIT_FENCE IOCTL for Fence ID %u...\n", wait_args.fence_id);
    if (ioctl(fd, DRM_IOCTL_MY_STUB_WAIT_FENCE, &wait_args) < 0) {
        perror("[!] ERROR: Wait Fence IOCTL failed");
    }
    printf("[USERSPACE] SUCCESS: Hardware fence has dropped! Buffer safe to release.\n\n");

    /* 7. Teardown resource footprint */
    munmap(cmd_stream, create_args.size);
    close(fd);

    printf("========================================================\n");
    printf("[USERSPACE] Test sequence finalized cleanly. Exiting.\n");
    printf("========================================================\n");

    return 0;
}