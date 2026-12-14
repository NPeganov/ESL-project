#ifndef _HSV_PICKER_STATE_H_
#define _HSV_PICKER_STATE_H_

#include <stdbool.h>

#include "tools/common_utils/color.h"

typedef enum {
    PICKER_STATE_SUCCESS,
    PICKER_STATE_NOT_FOUND,
    PICKER_STATE_INVALID_ARGUMENT,
    PICKER_STATE_STORAGE_ERROR
} picker_state_result_t;

// Restore the last saved current color from flash.
picker_state_result_t picker_state_load(color_hsv_t *hsv);

// Queue a valid current color for deferred flash storage.
bool picker_state_schedule_save(color_hsv_t const *hsv);

// Persist the queued color; return true if idle or the write succeeds.
bool picker_state_process(void);

#endif
