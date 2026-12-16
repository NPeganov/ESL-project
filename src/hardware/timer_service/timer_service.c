#include <stdbool.h>

#include "app_timer.h"

#include "hardware/clock_service/clock_service.h"
#include "timer_service.h"

static bool m_initialized;

// Initialize app_timer after ensuring its LFCLK dependency is ready.
bool timer_service_init(void) {
    if (m_initialized) return true;

    // app_timer uses LFCLK; do not rely on another module initializing it first.
    if (!clock_service_init()) return false;

    if (app_timer_init() != NRF_SUCCESS)
        return false;

    m_initialized = true;

    return true;
}
