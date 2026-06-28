#include <linux/init.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <drm/drm_drv.h>
#include <drm/drm_file.h>
#include <drm/drm_ioctl.h>

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Stage 3 Stub DRM Driver");
MODULE_VERSION("1.0");

static struct platform_device *stub_pdev;

/* 1. File Operations configuration for the DRM Node */
static const struct file_operations stub_drm_fops = {
    .owner          = THIS_MODULE,
    .open           = drm_open,
    .release        = drm_release,
    .unlocked_ioctl = drm_ioctl,
#ifdef CONFIG_COMPAT
    .compat_ioctl   = drm_compat_ioctl,
#endif
};

/* 2. Main DRM Driver Identity Configuration */
static struct drm_driver stub_driver = {
    .driver_features = DRIVER_GEM, /* Prepare flags for future stages */
    .fops            = &stub_drm_fops,
    .name            = "my_stub_gpu",
    .desc            = "Custom Minimal Stub DRM Driver",
    .major           = 1,
    .minor           = 0,
};

/* 3. Platform Probe: Triggered when our virtual platform device matches */
static int stub_probe(struct platform_device *pdev)
{
    struct drm_device *ddev;
    int ret;

    // Allocate and initialize a basic DRM device structure bound to our platform
    ddev = drm_dev_alloc(&stub_driver, &pdev->dev);
    if (IS_ERR(ddev)) {
        pr_err("my_stub_drm: Failed to allocate DRM device\n");
        return PTR_ERR(ddev);
    }

    // Save the DRM device pointer inside the platform device for tracking
    platform_set_drvdata(pdev, ddev);

    // Register the DRM device with the operating system core
    ret = drm_dev_register(ddev, 0);
    if (ret) {
        pr_err("my_stub_drm: Failed to register DRM device\n");
        drm_dev_put(ddev);
        return ret;
    }

    pr_info("my_stub_drm: Stub DRM Driver registered successfully as card node!\n");
    return 0;
}

/* 4. Platform Remove: Clean up when the module is unloaded */
static void stub_remove(struct platform_device *pdev)
{
    struct drm_device *ddev = platform_get_drvdata(pdev);

    if (ddev) {
        drm_dev_unregister(ddev);
        drm_dev_put(ddev);
    }

    pr_info("my_stub_drm: Stub DRM Driver unloaded cleanly.\n");
}

/* 5. Virtual Platform Bus Matching Configuration */
static struct platform_driver stub_platform_driver = {
    .probe  = stub_probe,
    .remove = stub_remove,
    .driver = {
        .name = "my_stub_platform_gpu",
    },
};

/* Module Initialization Entry Point */
static int __init my_stub_drm_init(void)
{
    int ret;

    // Step A: Register the platform driver backend
    ret = platform_driver_register(&stub_platform_driver);
    if (ret)
        return ret;

    // Step B: Manually instantiate a virtual hardware platform device 
    // This forces the platform bus to match names and call our .probe() function
    stub_pdev = platform_device_register_simple("my_stub_platform_gpu", -1, NULL, 0);
    if (IS_ERR(stub_pdev)) {
        platform_driver_unregister(&stub_platform_driver);
        return PTR_ERR(stub_pdev);
    }

    return 0;
}

/* Module Unload/Exit Entry Point */
static void __exit my_stub_drm_exit(void)
{
    platform_device_unregister(stub_pdev);
    platform_driver_unregister(&stub_platform_driver);
}

module_init(my_stub_drm_init);
module_exit(my_stub_drm_exit);