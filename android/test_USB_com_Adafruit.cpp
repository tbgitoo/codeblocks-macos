#include <iostream>
#include <cstdlib>
#include <cerrno>
#include <climits>
#include <libusb-1.0/libusb.h>

int main()
{
    std::cout << "Termux USB Test\n";

    // Get USB file descriptor from Termux
    const char* fdString = std::getenv("TERMUX_USB_FD");

    if (!fdString)
    {
        std::cerr << "TERMUX_USB_FD not found.\n";
        std::cerr << "Launch using termux-usb -E -e\n";
        return 1;
    }

    char* end = nullptr;
    errno = 0;
    long value = std::strtol(fdString, &end, 10);

    if (errno != 0 || end == fdString || *end != '\0' ||
        value < 0 || value > INT_MAX)
    {
        std::cerr << "Invalid USB file descriptor.\n";
        return 1;
    }

    int fd = static_cast<int>(value);

    std::cout << "USB FD: " << fd << "\n";

    // Initialize libusb
    libusb_context* ctx = nullptr;

    int result = libusb_init(&ctx);

    if (result != LIBUSB_SUCCESS)
    {
        std::cerr << "libusb_init failed: "
                  << libusb_error_name(result) << "\n";
        return 1;
    }

    // Wrap the already-authorized USB connection
    libusb_device_handle* handle = nullptr;

    result = libusb_wrap_sys_device(
        ctx,
        static_cast<intptr_t>(fd),
        &handle
    );

    if (result != LIBUSB_SUCCESS)
    {
        std::cerr << "libusb_wrap_sys_device failed: "
                  << libusb_error_name(result) << "\n";

        libusb_exit(ctx);
        return 1;
    }

    // Obtain the USB device descriptor
    libusb_device* device = libusb_get_device(handle);

    libusb_device_descriptor descriptor{};
    
    libusb_config_descriptor* config = nullptr;

    int rc = libusb_get_active_config_descriptor(device, &config);

    if (rc == LIBUSB_SUCCESS)
    {
        std::cout << "Interfaces: "
                  << static_cast<int>(config->bNumInterfaces)
                  << "\n";

        for (int i = 0; i < config->bNumInterfaces; ++i)
        {
            const auto& iface = config->interface[i];

            for (int a = 0; a < iface.num_altsetting; ++a)
            {
                const auto& alt = iface.altsetting[a];

                std::cout << "Interface " << i
                          << ", class 0x" << std::hex
                          << static_cast<int>(alt.bInterfaceClass)
                          << std::dec << "\n";

                for (int e = 0; e < alt.bNumEndpoints; ++e)
                {
                    const auto& ep = alt.endpoint[e];

                    std::cout << "  Endpoint 0x"
                              << std::hex
                              << static_cast<int>(ep.bEndpointAddress)
                              << std::dec << "\n";
                }
            }
        }

        libusb_free_config_descriptor(config);
    }
    else
    {
        std::cerr << "Configuration read failed: "
                  << libusb_error_name(rc) << "\n";
    }

    result = libusb_get_device_descriptor(
        device,
        &descriptor
    );

    if (result == LIBUSB_SUCCESS)
    {
        std::cout << std::hex;

        std::cout << "Vendor ID: 0x"
                  << descriptor.idVendor << "\n";

        std::cout << "Product ID: 0x"
                  << descriptor.idProduct << "\n";

        std::cout << std::dec;

        std::cout << "USB configurations: "
                  << static_cast<int>(
                      descriptor.bNumConfigurations
                  ) << "\n";
    }
    else
    {
        std::cerr << "Descriptor read failed: "
                  << libusb_error_name(result) << "\n";
    }
    
    // USB-A3: Receive data from CDC-ACM interface

    std::cout << "\nUSB-A3: Claiming CDC data interface 1...\n";
    
    int active = libusb_kernel_driver_active(handle, 1);

    std::cout << "Kernel driver status: ";

    if (active == 1)
        std::cout << "ACTIVE\n";
    else if (active == 0)
        std::cout << "NOT ACTIVE\n";
    else
        std::cout << libusb_error_name(active) << "\n";
    
    int rcDetach = libusb_set_auto_detach_kernel_driver(handle, 1);

    std::cout << "Auto-detach setup: "
              << libusb_error_name(rcDetach) << "\n";

    int claimResult = libusb_claim_interface(handle, 1);

    if (claimResult != LIBUSB_SUCCESS)
    {
        std::cerr << "Cannot claim interface 1: "
                  << libusb_error_name(claimResult) << "\n";
    }
    else
    {
        std::cout << "Interface claimed successfully.\n";
        std::cout << "Waiting for Hello World...\n";

        unsigned char buffer[256];

        for (int attempt = 0; attempt < 10; ++attempt)
        {
            int transferred = 0;

            int rc = libusb_bulk_transfer(
                handle,
                0x83,
                buffer,
                sizeof(buffer),
                &transferred,
                3000
            );

            if (rc == LIBUSB_SUCCESS)
            {
                if (transferred > 0)
                {
                    std::cout.write(
                        reinterpret_cast<char*>(buffer),
                        transferred
                    );

                    std::cout.flush();
                }
                else
                {
                    std::cout << "Zero-length transfer\n";
                }
            }
            else if (rc == LIBUSB_ERROR_TIMEOUT)
            {
                std::cout << "Timeout, waiting...\n";
            }
            else
            {
                std::cerr << "USB transfer error: "
                          << libusb_error_name(rc) << "\n";
                break;
            }
        }

        libusb_release_interface(handle, 1);
    }

    // Clean up
    libusb_close(handle);
    libusb_exit(ctx);

    return result == LIBUSB_SUCCESS ? 0 : 1;
}
