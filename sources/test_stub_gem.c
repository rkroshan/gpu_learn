#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>

/* Include our local shared header containing our custom IOCTL packet and macro definitions */
#include "my_stub_drm.h"

int main(void)
{
    int fd;
    int ret;
    struct drm_my_stub_create_bo create_args;

    printf("========================================================\n");
    printf("[USERSPACE LOG] Starting Stage 4 GEM Allocation Test App\n");
    printf("========================================================\n\n");

    /* 1. Attempt to open our custom DRM graphics device node */
    printf("[USERSPACE LOG] Phase 1: Attempting to open '/dev/dri/card1'...\n");
    fd = open("/dev/dri/card1", O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "[!] CRITICAL ERROR: Failed to open device file: %s\n", strerror(errno));
        fprintf(stderr, "[!] Did you remember to 'insmod my_stub_drm.ko' first?\n");
        return 1;
    }
    printf("[USERSPACE LOG] SUCCESS: Device node opened. Assigned File Descriptor ID: %d\n\n", fd);

    /* 2. Configure our request: Let's ask the GPU for a 4MB buffer */
    printf("[USERSPACE LOG] Phase 2: Preparing memory allocation metadata structure...\n");
    memset(&create_args, 0, sizeof(create_args));
    
    create_args.size = 4 * 1024 * 1024; /* 4 Megabytes represented in raw bytes */
    create_args.handle = 0;             /* Explicitly initializing output tracking token to 0 */

    printf("  -> Requesting Allocation Size: %llu bytes (4MB)\n", create_args.size);
    printf("  -> Initial Handle State before calling kernel: %u\n\n", create_args.handle);

    /* 3. Execute the custom IOCTL system call */
    printf("[USERSPACE LOG] Phase 3: Firing IOCTL command packet down to the kernel...\n");
    printf("  -> Invoking macro code: DRM_IOCTL_MY_STUB_CREATE_BO\n");
    
    ret = ioctl(fd, DRM_IOCTL_MY_STUB_CREATE_BO, &create_args);
    if (ret < 0) {
        fprintf(stderr, "[!] CRITICAL ERROR: Kernel rejected the IOCTL allocation: %s\n", strerror(errno));
        close(fd);
        return 1;
    }
    printf("[USERSPACE LOG] SUCCESS: Core kernel completed the allocation routine without errors.\n\n");

    /* 4. Inspect the updated results modified by our driver */
    printf("[USERSPACE LOG] Phase 4: Validating output parameters returned from driver...\n");
    printf("  -> SUCCESS! The driver registered the buffer and returned GEM Handle ID: %u\n", create_args.handle);
    printf("  -> This integer index is your application's reference token for this 4MB memory block.\n\n");

    /* 5. Clean up the application file tracks */
    printf("[USERSPACE LOG] Phase 5: Closing our device file descriptor...\n");
    printf("  -> This tells the DRM subsystem our process is finished with its resources.\n");
    printf("  -> The kernel reference counter for Handle ID %u will now drop to 0, triggering cleanup.\n", create_args.handle);
    
    close(fd);
    
    printf("\n========================================================\n");
    printf("[USERSPACE LOG] Test application finished cleanly. Exiting.\n");
    printf("========================================================\n");

    return 0;
}