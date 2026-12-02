#include <stdbool.h>

#include "app_timer.h"

#include "hardware/clock_service/clock_service.h"
#include "timer_service.h"

static bool m_initialized;

bool timer_service_init(void) {
    if (m_initialized) return true;
    if (!clock_service_init()) return false;

    if (app_timer_init() != NRF_SUCCESS)
        return false;

    m_initialized = true;

    return true;
}
