#include <stdbool.h>

#include "nrf_drv_clock.h"

#include "clock_service.h"

static bool m_initialized;

bool clock_service_init(void) {
    if (m_initialized) return true;

    // Initialize the shared clock driver if needed.
    if (!nrf_drv_clock_init_check() &&
        nrf_drv_clock_init() != NRF_SUCCESS)
        return false;

    // Hold our own LFCLK request even if another module has already started it.
    nrf_drv_clock_lfclk_request(NULL);

    while (!nrf_drv_clock_lfclk_is_running()) {}

    m_initialized = true;

    return true;
}
