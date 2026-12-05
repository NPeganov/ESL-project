#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "eol_detector.h"

static void process_received_byte(eol_detector_t * detector, uint8_t received_byte);
static size_t find_eol_prefix_suffix_size(eol_detector_t const * detector);
static void report_data(eol_detector_t * detector, size_t data_size);

// Initializes the detector and copies the configured line ending into its state.
bool eol_detector_init(
    eol_detector_t * detector,
    char const * line_ending,
    eol_detector_data_handler_t data_handler,
    eol_detector_eol_handler_t eol_handler) {
    // Reject missing arguments before accessing the detector or line ending.
    if (detector == NULL || line_ending == NULL ||
        data_handler == NULL || eol_handler == NULL) return false;

    // Ensure the line ending fits into the detector's fixed-size buffer.
    size_t line_ending_size = strlen(line_ending);
    if (line_ending_size == 0 || line_ending_size > MAX_EOL_SIZE) return false;

    // Store the line ending and reset the detector's pending state.
    memcpy(detector->line_ending, line_ending, line_ending_size);
    detector->line_ending_size = line_ending_size;
    detector->eol_candidate_size = 0;
    detector->data_handler = data_handler;
    detector->eol_handler = eol_handler;

    return true;
}

// Reports ordinary data and complete line endings found in the received byte stream.
void eol_detector_process(
    eol_detector_t * detector,
    uint8_t const * received_data,
    size_t received_size) {
    // Ignore invalid or empty input.
    if (detector == NULL || received_data == NULL || received_size == 0) return;

    // Process bytes in order so line endings can span multiple receive calls.
    for (size_t i = 0; i < received_size; i++)
        process_received_byte(detector, received_data[i]);
}

// Add a received byte to the candidate and resolve it when it no longer matches.
static void process_received_byte(eol_detector_t * detector, uint8_t received_byte) {
    // Keep the byte pending until it is known whether it belongs to a line ending.
    detector->eol_candidate[detector->eol_candidate_size++] = received_byte;

    // A matching prefix may become a complete line ending after the next byte.
    if (memcmp(detector->eol_candidate,
               detector->line_ending,
               detector->eol_candidate_size) == 0) {
        // Report the complete line ending and clear the pending candidate.
        if (detector->eol_candidate_size == detector->line_ending_size) {
            detector->eol_handler();
            detector->eol_candidate_size = 0;
        }
        return;
    }

    // On mismatch, report confirmed data while retaining any overlapping prefix.
    size_t matching_suffix_size = find_eol_prefix_suffix_size(detector);
    size_t data_size = detector->eol_candidate_size - matching_suffix_size;
    report_data(detector, data_size);
}

// Find the longest candidate suffix that matches the beginning of the line ending.
static size_t find_eol_prefix_suffix_size(eol_detector_t const * detector) {
    // A suffix cannot be as long as the complete line ending.
    size_t max_suffix_size = detector->eol_candidate_size;
    if (max_suffix_size >= detector->line_ending_size)
        max_suffix_size = detector->line_ending_size - 1;

    // Check suffixes from longest to shortest and return the first match.
    for (size_t suffix_size = max_suffix_size; suffix_size > 0; suffix_size--)
        if (memcmp(&detector->eol_candidate[detector->eol_candidate_size - suffix_size],
                   detector->line_ending,
                   suffix_size) == 0) return suffix_size;

    return 0;
}

// Report bytes that cannot belong to a line ending and keep the remaining candidate.
static void report_data(eol_detector_t * detector, size_t data_size) {
    if (data_size == 0) return;

    // Deliver confirmed data before modifying the candidate buffer.
    detector->data_handler(detector->eol_candidate, data_size);

    // Remove reported bytes and move the possible line-ending prefix to the beginning.
    detector->eol_candidate_size -= data_size;
    if (detector->eol_candidate_size > 0)
        memmove(detector->eol_candidate,
                &detector->eol_candidate[data_size],
                detector->eol_candidate_size);
}
