#ifndef _COMMAND_PARSER_H_
#define _COMMAND_PARSER_H_

#include <stdbool.h>
#include <stdint.h>

#include "hsv_picker/colors_collection/colors_collection.h"

typedef enum {
    CLI_COMMAND_HELP,
    CLI_COMMAND_RGB,
    CLI_COMMAND_HSV,
    CLI_COMMAND_ADD_RGB_COLOR,
    CLI_COMMAND_ADD_HSV_COLOR,
    CLI_COMMAND_ADD_CURRENT_COLOR,
    CLI_COMMAND_DEL_COLOR,
    CLI_COMMAND_APPLY_COLOR,
    CLI_COMMAND_LIST_COLORS,
    CLI_COMMAND_SHOW_COLOR
} command_parser_command_t;

typedef struct {
    command_parser_command_t command;
    uint16_t parameters[3];
    bool show_current;
    char name[CC_MAX_NAME_LENGTH + 1];
} command_parser_data_t;

// Parse a complete terminal line into a command and its arguments.
bool command_parser_parse(
    char const *line, command_parser_data_t *command_data);

#endif
