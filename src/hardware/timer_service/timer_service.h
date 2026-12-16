#ifndef _TIMER_SERVICE_H_
#define _TIMER_SERVICE_H_

#include <stdbool.h>

// Initialize the app_timer framework after preparing its LFCLK dependency.
bool timer_service_init(void);

#endif
