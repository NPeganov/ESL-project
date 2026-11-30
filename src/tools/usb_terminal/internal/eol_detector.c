#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eol_detector.h"

// Find the longest suffix of the current match that is also a prefix of the EOL.
static size_t find_prefix_suffix(eol_detector_t const * detector) {
    size_t max_size = detector->match_size < detector->eol_size - 1
        ? detector->match_size
        : detector->eol_size - 1;

    for (size_t size = max_size; size > 0; size--) {
        if (memcmp(
            &detector->match[detector->match_size - size],
            detector->eol,
            size
        ) == 0)
            return size;
    }

    return 0;
}

// Report ordinary data and remove it from the pending EOL candidate.
static void emit_data(eol_detector_t * detector, size_t size) {
    if (size == 0) return;

    detector->handler(
        EOL_DETECTOR_DATA,
        detector->match,
        size
    );

    detector->match_size -= size;
    if (detector->match_size > 0)
        memmove(detector->match, &detector->match[size], detector->match_size);
}

// Resolve a mismatch in the pending EOL candidate.
static void resolve_mismatch(eol_detector_t * detector) {
    size_t suffix_size = find_prefix_suffix(detector);
    size_t data_size = detector->match_size - suffix_size;

    emit_data(detector, data_size);
}

// Process one byte and update the EOL candidate.
static void process_byte(eol_detector_t * detector, uint8_t byte) {
    detector->match[detector->match_size++] = byte;

    if (memcmp(
        detector->match,
        detector->eol,
        detector->match_size
    ) == 0) {
        if (detector->match_size == detector->eol_size) {
            detector->handler(EOL_DETECTOR_EOL, NULL, 0);
            detector->match_size = 0;
        }
        return;
    }

    resolve_mismatch(detector);
}

// Initializes the EOL detector with the configured line ending.
bool eol_detector_init(
    eol_detector_t * detector,
    char const * eol,
    eol_detector_handler_t handler
) {
    if (detector == NULL || eol == NULL || handler == NULL) return false;

    size_t eol_size = strlen(eol);
    if (eol_size == 0 || eol_size > EOL_DETECTOR_MAX_EOL_SIZE) return false;

    detector->eol = (uint8_t const *)eol;
    detector->eol_size = eol_size;
    detector->match_size = 0;
    detector->handler = handler;

    return true;
}

// Processes received data and reports ordinary data and complete EOLs.
void eol_detector_process(
    eol_detector_t * detector,
    uint8_t const * data,
    size_t size
) {
    if (size == 0) return;

    for (size_t i = 0; i < size; i++)
        process_byte(detector, data[i]);
}
