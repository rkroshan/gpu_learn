#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>

int main() {
    // 1. Open the VKMS DRM device node
    int fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        perror("Failed to open /dev/dri/card0");
        return 1;
    }
    printf("Successfully opened VKMS device node!\n");

    // 2. Prepare arguments to create a 1024x768 dumb buffer (32-bit color depth)
    struct drm_mode_create_dumb create_req;
    memset(&create_req, 0, sizeof(create_req));
    create_req.width = 1024;
    create_req.height = 768;
    create_req.bpp = 32; // 32 bits per pixel (8 bits each for R, G, B, and Alpha)

    // Allocate the buffer using DRM ioctl
    if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &create_req) < 0) {
        perror("DRM_IOCTL_MODE_CREATE_DUMB failed");
        close(fd);
        return 1;
    }
    printf("Allocated Dumb Buffer: size=%llu bytes, pitch=%u, handle=%u\n",
           create_req.size, create_req.pitch, create_req.handle);

    // 3. Prepare arguments to map that buffer's memory into userspace
    struct drm_mode_map_dumb map_req;
    memset(&map_req, 0, sizeof(map_req));
    map_req.handle = create_req.handle; // Pass the handle we just received

    if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &map_req) < 0) {
        perror("DRM_IOCTL_MODE_MAP_DUMB failed");
        close(fd);
        return 1;
    }

    // Call mmap using the offset returned by the ioctl
    uint32_t *map = mmap(0, create_req.size, PROT_READ | PROT_WRITE, 
                         MAP_SHARED, fd, map_req.offset);
    if (map == MAP_FAILED) {
        perror("mmap failed");
        close(fd);
        return 1;
    }
    printf("Memory map succeeded! Pointer address: %p\n", map);

    // 4. Time to draw pixels! Let's fill the screen with a solid color (e.g., Green)
    // Format is XRGB8888 -> Hex: 0x00RRGGBB. Green is 0x0000FF00.
    uint32_t total_pixels = create_req.size / 4; 
    for (uint32_t i = 0; i < total_pixels; i++) {
        map[i] = 0x0000FF00; // Fill every pixel with Green
    }
    printf("Successfully wrote pixels directly to virtual memory!\n");

    // Clean up
    munmap(map, create_req.size);
    
    // Destroy the dumb buffer in the kernel
    struct drm_mode_destroy_dumb destroy_req;
    memset(&destroy_req, 0, sizeof(destroy_req));
    destroy_req.handle = create_req.handle;
    ioctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &destroy_req);

    close(fd);
    return 0;
}