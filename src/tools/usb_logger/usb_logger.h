#ifndef _USB_LOGGER_H_
#define _USB_LOGGER_H_

#include "nrf_log.h"

// Initializes the logger and all enabled backends.
void usb_logger_init(void);

// Processes USB events and pending deferred log messages.
// Must be called regularly from the main loop.
void usb_logger_process(void);

// Application logging interface.
#define log_info(...)  NRF_LOG_INFO(__VA_ARGS__)
#define log_warn(...)  NRF_LOG_WARNING(__VA_ARGS__)
#define log_error(...) NRF_LOG_ERROR(__VA_ARGS__)

// Copy a temporary string into the deferred log buffer.
char const *log_string(char const *text);

#endif
