#ifndef _USB_PORT_H_
#define _USB_PORT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Received data is delivered through this callback rather than a read function.
// The data is valid only for the duration of the callback.
typedef void (*usb_port_rx_handler_t)(uint8_t const * data, size_t size);

// Initialize the CDC ACM instance and, in standalone mode, the USB stack.
// Call before app_usbd event processing starts.
bool usb_port_init(usb_port_rx_handler_t rx_handler);

// Process pending USB events when this module owns the USB stack.
void usb_port_process(void);

// Queue the entire data block for transmission to the USB host.
// Returns true if all bytes are queued, false if the port is unavailable or full.
bool usb_port_write(uint8_t const * data, size_t size);

#endif
