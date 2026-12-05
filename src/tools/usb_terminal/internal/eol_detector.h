#ifndef _EOL_DETECTOR_H_
#define _EOL_DETECTOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_EOL_SIZE 4

// DATA bytes are valid only during the callback.
typedef void (*eol_detector_data_handler_t)(
    uint8_t const * data,
    size_t size);

// Called when a complete line ending is detected.
typedef void (*eol_detector_eol_handler_t)(void);

typedef struct {
    uint8_t line_ending[MAX_EOL_SIZE]; // Configured line-ending byte sequence.
    size_t line_ending_size; // Length of the configured line ending.
    uint8_t eol_candidate[MAX_EOL_SIZE]; // Bytes that may form a line ending.
    size_t eol_candidate_size; // Number of pending candidate bytes.
    eol_detector_data_handler_t data_handler; // Receives confirmed data bytes.
    eol_detector_eol_handler_t eol_handler; // Receives detected line endings.
} eol_detector_t;

// Initializes the detector with a non-empty line ending of up to MAX_EOL_SIZE bytes.
bool eol_detector_init(
    eol_detector_t * detector,
    char const * line_ending,
    eol_detector_data_handler_t data_handler,
    eol_detector_eol_handler_t eol_handler);

// Processes received bytes and reports ordinary data and complete line endings.
void eol_detector_process(
    eol_detector_t * detector,
    uint8_t const * received_data,
    size_t received_size);

#endif
