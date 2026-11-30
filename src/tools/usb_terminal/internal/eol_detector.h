#ifndef _EOL_DETECTOR_H_
#define _EOL_DETECTOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EOL_DETECTOR_MAX_EOL_SIZE 16

typedef enum {
    EOL_DETECTOR_DATA,
    EOL_DETECTOR_EOL
} eol_detector_result_t;

// DATA bytes are valid only during the callback; EOL is reported with NULL and size 0.
typedef void (*eol_detector_handler_t)(
    eol_detector_result_t result,
    uint8_t const * data,
    size_t size
);

typedef struct {
    uint8_t eol[EOL_DETECTOR_MAX_EOL_SIZE];
    size_t eol_size;
    uint8_t pending[EOL_DETECTOR_MAX_EOL_SIZE];
    size_t pending_size;
    eol_detector_handler_t handler;
} eol_detector_t;

// Initializes the detector and copies the configured EOL into its state.
bool eol_detector_init(
    eol_detector_t * detector,
    char const * eol,
    eol_detector_handler_t handler
);

// Reports ordinary data as soon as it can no longer be part of the EOL.
void eol_detector_process(
    eol_detector_t * detector,
    uint8_t const * data,
    size_t size
);

#endif
