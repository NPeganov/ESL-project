#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "command_parser.h"

typedef enum {
    CLI_ARGUMENT_UINT,
    CLI_ARGUMENT_UTF8
} cli_argument_type_t;

typedef struct {
    char const *expected_name;
    command_parser_command_t command;
    cli_argument_type_t arguments[4];
    uint8_t argument_count;
    bool allow_empty_arguments;
} command_description_t;

static bool next_token(
    char const **position, char const **token, size_t *token_size);
static bool token_equals(
    char const *token, size_t token_size, char const *expected);
static bool parse_uint_value(
    char const *token, size_t token_size, uint16_t *value);
static bool parse_name_token(char const **position, char *name);

// Extract the required arguments and reject missing or extra tokens.
bool command_parser_parse(
    char const *line, command_parser_data_t *command_data) {
    static const command_description_t commands[] = {
        { "HELP", CLI_COMMAND_HELP, { 0 }, 0, false },
        { "RGB", CLI_COMMAND_RGB,
            { CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT },
            3, true },
        { "HSV", CLI_COMMAND_HSV,
            { CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT },
            3, true },
        { "ADD_RGB_COLOR", CLI_COMMAND_ADD_RGB_COLOR,
            { CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT,
              CLI_ARGUMENT_UTF8 }, 4, false },
        { "ADD_HSV_COLOR", CLI_COMMAND_ADD_HSV_COLOR,
            { CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT, CLI_ARGUMENT_UINT,
              CLI_ARGUMENT_UTF8 }, 4, false },
        { "ADD_CURRENT_COLOR", CLI_COMMAND_ADD_CURRENT_COLOR,
            { CLI_ARGUMENT_UTF8 }, 1, false },
        { "DEL_COLOR", CLI_COMMAND_DEL_COLOR,
            { CLI_ARGUMENT_UTF8 }, 1, false },
        { "APPLY_COLOR", CLI_COMMAND_APPLY_COLOR,
            { CLI_ARGUMENT_UTF8 }, 1, false },
        { "LIST_COLORS", CLI_COMMAND_LIST_COLORS, { 0 }, 0, false },
        { "SHOW_COLOR", CLI_COMMAND_SHOW_COLOR, { 0 }, 0, false }
    };
    char const *position = line;
    char const *token;
    size_t token_size;
    command_description_t const *description = NULL;
    size_t argument_position;

    if (!next_token(&position, &token, &token_size)) return false;

    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        if (token_equals(token, token_size, commands[i].expected_name)) {
            description = &commands[i];
            break;
        }
    }

    if (description == NULL) return false;

    command_data->command = description->command;
    command_data->show_current = false;
    argument_position = (size_t)(position - line);

    // RGB and HSV without arguments display the current color.
    if (description->allow_empty_arguments) {
        if (!next_token(&position, &token, &token_size)) {
            command_data->show_current = true;
            return true;
        }

        position = line + argument_position;
    }

    // Parse arguments according to the command description.
    for (uint8_t i = 0; i < description->argument_count; i++) {
        if (description->arguments[i] == CLI_ARGUMENT_UINT) {
            if (!next_token(&position, &token, &token_size) ||
                !parse_uint_value(
                    token, token_size, &command_data->parameters[i]))
                return false;
        } else if (!parse_name_token(&position, command_data->name)) {
            return false;
        }
    }

    // Reject any additional token after the required arguments.
    return !next_token(&position, &token, &token_size);
}

// Return the next token and advance the input cursor.
static bool next_token(
    char const **position, char const **token, size_t *token_size) {
    while (**position == ' ' || **position == '\t') {
        (*position)++;
    }

    if (**position == '\0') return false;

    *token = *position;

    while (**position != '\0' && **position != ' ' && **position != '\t') {
        (*position)++;
    }

    *token_size = (size_t)(*position - *token);
    return true;
}

// Compare a token with a command name, ignoring ASCII letter case.
static bool token_equals(
    char const *token, size_t token_size, char const *expected) {
    size_t i = 0;

    while (expected[i] != '\0') {
        if (i >= token_size ||
            toupper((unsigned char)token[i]) != expected[i])
            return false;

        i++;
    }

    return i == token_size;
}

// Parse a decimal token into uint16_t without applying color parameter limits.
static bool parse_uint_value(
    char const *token, size_t token_size, uint16_t *value) {
    uint16_t parsed = 0;

    if (token_size == 0) return false;

    // Accept digits only and detect overflow before each arithmetic step.
    for (size_t i = 0; i < token_size; i++) {
        uint8_t digit;

        if (token[i] < '0' || token[i] > '9') return false;
        digit = (uint8_t)(token[i] - '0');

        if (parsed > UINT16_MAX / 10 ||
            (parsed == UINT16_MAX / 10 && digit > UINT16_MAX % 10))
            return false;

        parsed = (uint16_t)(parsed * 10 + digit);
    }

    *value = parsed;
    return true;
}

// Copy one name token within the supported byte limit.
static bool parse_name_token(char const **position, char *name) {
    char const *token;
    size_t token_size;

    if (!next_token(position, &token, &token_size) ||
        token_size > CC_MAX_NAME_LENGTH)
        return false;

    memcpy(name, token, token_size);
    name[token_size] = '\0';
    return true;
}
