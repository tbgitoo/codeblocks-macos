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

    // Clean up
    libusb_close(handle);
    libusb_exit(ctx);

    return result == LIBUSB_SUCCESS ? 0 : 1;
}
