#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <string.h>
#include <stdint.h>

#include "my_stub_drm.h"

int main(void) 
{
    int fd;
    struct drm_my_stub_create_bo create_args = {0};
    struct drm_my_stub_map_bo map_args = {0};
    void *map_ptr = NULL;

    printf("========================================================\n");
    printf("[USERSPACE] Starting Stage 5 GEM mmap Verification App\n");
    printf("========================================================\n\n");

    /* Phase 1: Open the device */
    printf("[USERSPACE] Phase 1: Opening '/dev/dri/card1'...\n");
    fd = open("/dev/dri/card1", O_RDWR);
    if (fd < 0) {
        perror("[!] ERROR: Failed to open device file");
        return -1;
    }
    printf("[USERSPACE] SUCCESS: Device opened. File Descriptor: %d\n\n", fd);

    /* Phase 2: Allocate 4MB of Video Memory */
    create_args.size = 4 * 1024 * 1024; // 4 Megabytes
    printf("[USERSPACE] Phase 2: Requesting %llu-byte allocation via IOCTL...\n", create_args.size);
    if (ioctl(fd, DRM_IOCTL_MY_STUB_CREATE_BO, &create_args) < 0) {
        perror("[!] ERROR: Allocation IOCTL failed");
        close(fd);
        return -1;
    }
    printf("[USERSPACE] SUCCESS: Memory allocated. Assigned Handle ID: %u\n\n", create_args.handle);

    /* Phase 3: Retrieve the Fake Offset Ticket */
    map_args.handle = create_args.handle;
    printf("[USERSPACE] Phase 3: Requesting fake mmap offset for Handle %u...\n", map_args.handle);
    if (ioctl(fd, DRM_IOCTL_MY_STUB_MAP_BO, &map_args) < 0) {
        perror("[!] ERROR: Map IOCTL failed");
        close(fd);
        return -1;
    }
    printf("[USERSPACE] SUCCESS: Kernel returned fake offset: 0x%llx\n\n", map_args.offset);

    /* Phase 4: Map the buffer using standard system mmap */
    printf("[USERSPACE] Phase 4: Executing mmap system call with fake offset...\n");
    map_ptr = mmap(NULL, create_args.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, map_args.offset);
    if (map_ptr == MAP_FAILED) {
        perror("[!] ERROR: mmap() failed");
        close(fd);
        return -1;
    }
    printf("[USERSPACE] SUCCESS: Memory mapped to CPU virtual pointer: %p\n\n", map_ptr);

    /* Phase 5: Test write access directly to the pointer */
    printf("[USERSPACE] Phase 5: Writing sample message to the memory pointer...\n");
    strcpy((char *)map_ptr, "Hello GPU! The Stage 5 memory mapping pipeline works perfectly!");
    printf("[USERSPACE] Read-back check: \"%s\"\n\n", (char *)map_ptr);

    /* Phase 6: Clean up */
    printf("[USERSPACE] Phase 6: Unmapping memory and closing file descriptor...\n");
    munmap(map_ptr, create_args.size);
    close(fd);

    printf("========================================================\n");
    printf("[USERSPACE] Test application finished cleanly. Exiting.\n");
    printf("========================================================\n");

    return 0;
}