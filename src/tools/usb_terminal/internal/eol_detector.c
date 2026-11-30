#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eol_detector.h"

// Keep the longest suffix that could still be the beginning of an EOL.
static size_t find_suffix_size(eol_detector_t const * detector) {
    size_t max_size = detector->pending_size < detector->eol_size - 1
        ? detector->pending_size
        : detector->eol_size - 1;

    for (size_t size = max_size; size > 0; size--)
        if (memcmp(
            &detector->pending[detector->pending_size - size],
            detector->eol,
            size
        ) == 0)
            return size;

    return 0;
}

// Report bytes that cannot belong to an EOL and keep the remaining candidate.
static void emit_data(eol_detector_t * detector, size_t size) {
    if (size == 0) return;

    detector->handler(EOL_DETECTOR_DATA, detector->pending, size);

    detector->pending_size -= size;
    if (detector->pending_size > 0)
        memmove(detector->pending, &detector->pending[size], detector->pending_size);
}

// Add one byte to the candidate and resolve it when it no longer matches the EOL.
static void process_byte(eol_detector_t * detector, uint8_t byte) {
    detector->pending[detector->pending_size++] = byte;

    // A matching prefix may become a complete EOL after the next byte.
    if (memcmp(detector->pending, detector->eol, detector->pending_size) == 0) {
        if (detector->pending_size == detector->eol_size) {
            detector->handler(EOL_DETECTOR_EOL, NULL, 0);
            detector->pending_size = 0;
        }
        return;
    }

    // Preserve an overlapping prefix instead of discarding the whole candidate.
    size_t suffix_size = find_suffix_size(detector);
    emit_data(detector, detector->pending_size - suffix_size);
}

// Initializes the detector and copies the configured EOL into its state.
bool eol_detector_init(
    eol_detector_t * detector,
    char const * eol,
    eol_detector_handler_t handler
) {
    if (detector == NULL || eol == NULL || handler == NULL) return false;

    size_t eol_size = strlen(eol);
    if (eol_size == 0 || eol_size > EOL_DETECTOR_MAX_EOL_SIZE) return false;

    memcpy(detector->eol, eol, eol_size);
    detector->eol_size = eol_size;
    detector->pending_size = 0;
    detector->handler = handler;

    return true;
}

// Reports ordinary data and complete EOLs in the received byte stream.
void eol_detector_process(
    eol_detector_t * detector,
    uint8_t const * data,
    size_t size
) {
    if (detector == NULL || data == NULL || size == 0) return;

    for (size_t i = 0; i < size; i++)
        process_byte(detector, data[i]);
}
