#ifndef _USB_PORT_H_
#define _USB_PORT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Received data is delivered through this callback rather than a read function.
// The data is valid only for the duration of the callback.
typedef void (*usb_port_rx_handler_t)(uint8_t const * data, size_t size);

// Initializes the USB CDC ACM port and the USB stack when needed.
// app_usbd event processing must not have started.
bool usb_port_init(usb_port_rx_handler_t rx_handler);

// Processes pending USB events when the USB logger is not responsible for them.
void usb_port_process(void);

// Queues the entire data block for transmission to the USB host.
// Returns true if queued successfully, false otherwise.
bool usb_port_write(uint8_t const * data, size_t size);

#endif
