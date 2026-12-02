#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "app_error.h"
#include "nrf_drv_usbd.h"

#include "app_usbd.h"
#include "app_usbd_cdc_acm.h"
#include "app_usbd_serial_num.h"

#include "hardware/clock_service/clock_service.h"
#include "usb_port.h"

// Keep the terminal after the logger when both CDC ACM instances are enabled.
#ifdef ESTC_USB_LOGGER_ENABLED
#define USB_PORT_COMM_INTERFACE  2
#define USB_PORT_COMM_EPIN       NRF_DRV_USBD_EPIN3

#define USB_PORT_DATA_INTERFACE  3
#define USB_PORT_DATA_EPIN       NRF_DRV_USBD_EPIN4
#define USB_PORT_DATA_EPOUT      NRF_DRV_USBD_EPOUT4
#else
// The standalone terminal is the first and only CDC ACM instance.
#define USB_PORT_COMM_INTERFACE  0
#define USB_PORT_COMM_EPIN       NRF_DRV_USBD_EPIN1

#define USB_PORT_DATA_INTERFACE  1
#define USB_PORT_DATA_EPIN       NRF_DRV_USBD_EPIN2
#define USB_PORT_DATA_EPOUT      NRF_DRV_USBD_EPOUT2
#endif

#define USB_PORT_RX_BUFFER_SIZE  64
#define USB_PORT_TX_BUFFER_SIZE  64
#define USB_PORT_TX_QUEUE_SIZE   64

static uint8_t m_rx_buffer[USB_PORT_RX_BUFFER_SIZE];
static uint8_t m_tx_buffer[USB_PORT_TX_BUFFER_SIZE];
static uint8_t m_tx_queue[USB_PORT_TX_QUEUE_SIZE];
static size_t m_tx_queue_head_idx;
static size_t m_tx_queue_tail_idx;
static size_t m_tx_queue_current_size;
static bool m_initialized;
static bool m_port_open;
static bool m_tx_busy;
static usb_port_rx_handler_t m_rx_handler;

// Internal function declarations.
static void usb_event_handler(app_usbd_class_inst_t const * p_inst,
                              app_usbd_cdc_acm_user_event_t event); // Handle USB CDC ACM events.
#ifndef ESTC_USB_LOGGER_ENABLED
static void usb_state_handler(app_usbd_event_type_t event);          // Handle USB power events in standalone mode.
#endif
static void tx_queue_process(void);                                  // Process the TX queue.
static void rx_process(void);                                        // Deliver received data to the RX handler.
static void rx_read_and_process_next(void);                          // Read and process available RX data.
static void tx_state_reset(void);                                    // Reset the TX queue and state.

APP_USBD_CDC_ACM_GLOBAL_DEF(usb_cdc_acm,                       // Define the global CDC ACM instance used by this module.
                            usb_event_handler,                // Handle events reported by the CDC ACM class.
                            USB_PORT_COMM_INTERFACE,           // Assign the control interface number.
                            USB_PORT_DATA_INTERFACE,           // Assign the data interface number.
                            USB_PORT_COMM_EPIN,                // Assign the IN endpoint for control-interface notifications.
                            USB_PORT_DATA_EPIN,                // Assign the IN endpoint used to send data to the host.
                            USB_PORT_DATA_EPOUT,               // Assign the OUT endpoint used to receive data from the host.
                            APP_USBD_CDC_COMM_PROTOCOL_NONE);  // No class-specific communication protocol is used.

#ifndef ESTC_USB_LOGGER_ENABLED
// Handle USB power events when this module owns the USB stack.
static void usb_state_handler(app_usbd_event_type_t event) {
    switch (event) {
        case APP_USBD_EVT_STOPPED:
            // Disable the USB peripheral after the stack has stopped.
            app_usbd_disable();
            break;

        case APP_USBD_EVT_POWER_DETECTED:
            // Enable the USB peripheral when VBUS power is detected.
            if (!nrf_drv_usbd_is_enabled())
                app_usbd_enable();
            break;

        case APP_USBD_EVT_POWER_REMOVED:
            // Stop the USB stack when VBUS power is removed.
            app_usbd_stop();
            break;

        case APP_USBD_EVT_POWER_READY:
            // Start the USB stack after power is ready.
            app_usbd_start();
            break;

        default:
            break;
    }
}
#endif

// Submit the next contiguous queue chunk when the host port is ready.
static void tx_queue_process(void) {
    if (!m_port_open || m_tx_busy || m_tx_queue_current_size == 0) return;

    // Determine and limit the size of the next contiguous chunk in the queue.
    size_t chunk_size = USB_PORT_TX_QUEUE_SIZE - m_tx_queue_tail_idx;
    if (chunk_size > m_tx_queue_current_size) chunk_size = m_tx_queue_current_size;
    if (chunk_size > USB_PORT_TX_BUFFER_SIZE) chunk_size = USB_PORT_TX_BUFFER_SIZE;

    // Copy the chunk to the active TX buffer.
    memcpy(m_tx_buffer, &m_tx_queue[m_tx_queue_tail_idx], chunk_size);

    ret_code_t ret = app_usbd_cdc_acm_write(&usb_cdc_acm, m_tx_buffer, chunk_size);
    // A reset may invalidate the transfer before the next PORT_OPEN event is processed.
    if (ret == NRF_ERROR_INVALID_STATE) return;
    APP_ERROR_CHECK(ret);

    // Advance the queue tail and wrap it to the beginning when reaching the queue end.
    m_tx_queue_tail_idx += chunk_size;  // At most reaches the queue end.
    if (m_tx_queue_tail_idx == USB_PORT_TX_QUEUE_SIZE) m_tx_queue_tail_idx = 0;
    m_tx_queue_current_size -= chunk_size;
    m_tx_busy = true;
}

// Deliver the data currently held in the CDC ACM receive buffer.
static void rx_process(void) {
    size_t size = app_usbd_cdc_acm_rx_size(&usb_cdc_acm);
    if (size > 0) m_rx_handler(m_rx_buffer, size);
}

// Keep one asynchronous receive pending, processing data available immediately.
static void rx_read_and_process_next(void) {
    ret_code_t ret;

    while (true) {
        ret = app_usbd_cdc_acm_read_any(
            &usb_cdc_acm,
            m_rx_buffer,
            sizeof(m_rx_buffer));

        if (ret == NRF_SUCCESS) rx_process();  // Deliver the received data to the registered handler.
        if (ret == NRF_ERROR_IO_PENDING) return;  // The asynchronous receive has started; wait for RX_DONE.
        APP_ERROR_CHECK(ret);  // Any other result indicates an unexpected error.
    }
}

// Discard queued data and clear the state of any pending transmission.
static void tx_state_reset(void) {
    m_tx_queue_head_idx = 0;
    m_tx_queue_tail_idx = 0;
    m_tx_queue_current_size = 0;
    m_tx_busy = false;
}

static void usb_event_handler(app_usbd_class_inst_t const * p_inst, app_usbd_cdc_acm_user_event_t event) {
    ASSERT(p_inst != NULL);

    switch (event) {
        // The host opens the port; start RX and resume queued TX.
        case APP_USBD_CDC_ACM_USER_EVT_PORT_OPEN:
            // A USB bus reset may reopen the port without a preceding PORT_CLOSE event.
            // Reset the previous TX state if the port was already open.
            if (m_port_open) tx_state_reset();

            m_port_open = true;
            rx_read_and_process_next();  // Check for incoming data already available from the host and process it if any.
            tx_queue_process();   // Resume transmission of any queued data.
            break;

        // The host closes the port; discard pending TX data.
        case APP_USBD_CDC_ACM_USER_EVT_PORT_CLOSE:
            if (m_port_open) {
                m_port_open = false;
                tx_state_reset();
            }
            else tx_state_reset();
            break;

        // The SDK has completed the pending receive and made its data available.
        case APP_USBD_CDC_ACM_USER_EVT_RX_DONE:
            rx_process();                  // Process the data already received into the RX buffer.
            rx_read_and_process_next();    // Check for additional incoming data and process it if any.
            break;

        // A transmission has completed; start the next queued chunk.
        case APP_USBD_CDC_ACM_USER_EVT_TX_DONE:
            m_tx_busy = false;
            tx_queue_process();
            break;

        default:
            break;
    }
}

// Initialize the CDC ACM instance; initialize the USB stack only in standalone mode.
bool usb_port_init(usb_port_rx_handler_t rx_handler) {
    // Reject repeated initialization or a missing RX handler.
    if (m_initialized || rx_handler == NULL) return false;

    m_rx_handler = rx_handler;

    ret_code_t ret;

#ifndef ESTC_USB_LOGGER_ENABLED
    // Prepare the clock required by the USB stack before initializing it.
    if (!clock_service_init()) return false;

    // Generate the device-specific USB serial number before creating descriptors.
    app_usbd_serial_num_generate();

    // Initialize the USB stack before attaching the CDC ACM class.
    static app_usbd_config_t usbd_config;
    usbd_config.ev_state_proc = usb_state_handler;

    ret = app_usbd_init(&usbd_config);
    if (ret != NRF_SUCCESS) return false;
#endif

    // Register the CDC ACM class with the USB stack.
    app_usbd_class_inst_t const * class_cdc_acm =
        app_usbd_cdc_acm_class_inst_get(&usb_cdc_acm);

    ret = app_usbd_class_append(class_cdc_acm);
    if (ret != NRF_SUCCESS) return false;

#ifndef ESTC_USB_LOGGER_ENABLED
    // Enable USB power events so the stack can react to host connection changes.
    ret = app_usbd_power_events_enable();
    if (ret != NRF_SUCCESS) return false;

    // Process power events until the USB peripheral has actually started.
    while (!nrf_drv_usbd_is_started()) {
        while (app_usbd_event_queue_process()) {}
    }
#endif

    m_initialized = true;
    return true;
}

// Process USB events only when this module owns the USB stack.
void usb_port_process(void) {
#ifndef ESTC_USB_LOGGER_ENABLED
    while (app_usbd_event_queue_process());
#endif
}

// Queue data for asynchronous transmission.
// Returns true when all bytes are accepted into the queue, not when transmitted.
bool usb_port_write(uint8_t const * data, size_t size) {
    // Reject writes when the port is unavailable or the queue has insufficient space.
    if (!m_initialized || !m_port_open || data == NULL || size == 0 ||
        size > USB_PORT_TX_QUEUE_SIZE - m_tx_queue_current_size)
        return false;

    // Append each byte and wrap the head index at the end of the queue.
    for (size_t i = 0; i < size; i++) {
        m_tx_queue[m_tx_queue_head_idx] = data[i];
        m_tx_queue_head_idx++;

        if (m_tx_queue_head_idx == USB_PORT_TX_QUEUE_SIZE) m_tx_queue_head_idx = 0;
    }

    // Account for the new data and start transmission if the USB port is ready.
    m_tx_queue_current_size += size;
    tx_queue_process();

    return true;
}
