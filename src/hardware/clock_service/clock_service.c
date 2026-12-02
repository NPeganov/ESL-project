#include <stdbool.h>

#include "nrf_drv_clock.h"

#include "clock_service.h"

// This service keeps one LFCLK request for the lifetime of the application.
static bool m_initialized;

// Initialize the clock driver and keep LFCLK running for hardware modules.
bool clock_service_init(void) {
    if (m_initialized) return true;

    // Reuse the shared clock driver when another SDK module initialized it first.
    if (!nrf_drv_clock_init_check() &&
        nrf_drv_clock_init() != NRF_SUCCESS)
        return false;

    // Keep an explicit LFCLK request owned by this service.
    nrf_drv_clock_lfclk_request(NULL);

    // Peripheral initialization may continue only after LFCLK is available.
    while (!nrf_drv_clock_lfclk_is_running()) {}

    m_initialized = true;

    return true;
}
