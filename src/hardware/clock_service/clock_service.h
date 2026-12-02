#ifndef _CLOCK_SERVICE_H_
#define _CLOCK_SERVICE_H_

#include <stdbool.h>

// Initialize the shared clock driver and ensure LFCLK is running.
bool clock_service_init(void);

#endif
