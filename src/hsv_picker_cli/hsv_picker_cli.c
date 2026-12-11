#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hsv_picker/hsv_picker.h"
#include "tools/common_utils/color.h"
#include "tools/usb_terminal/usb_terminal.h"

#include "hsv_picker_cli.h"

typedef enum {
    CLI_COMMAND_HELP,
    CLI_COMMAND_RGB,
    CLI_COMMAND_HSV
} cli_command_t;

typedef struct {
    cli_command_t command;
    uint16_t parameters[3];
} cli_command_data_t;

static void receive_terminal_line(usb_terminal_line_result_t result, char const * line);
static bool process_command_line(char const * line);
static bool parse_command_line(char const * line, cli_command_data_t * command_data);
static bool next_token(char const ** position, char const ** token, size_t * token_size);
static bool recognize_command(char const * token, size_t token_size, cli_command_t * cli_command);
static bool token_equals(char const * token, size_t token_size, char const * expected);
static bool parse_uint_value(char const * token, size_t token_size, uint16_t * value);
static void write_help(void);
static void process_color_command(cli_command_data_t const * command);
static void write_parameter_error(char const * command, color_parameter_t parameter, uint16_t value);
static void write_unknown_command(void);
static void write_terminal_line(char const * text);


// Initialize the CLI input handler and the USB terminal.
bool hsv_picker_cli_init(void) {
    return usb_terminal_init(receive_terminal_line, USB_TERMINAL_EOL_CR);
}

// Process pending USB terminal events and input lines.
void hsv_picker_cli_process(void) {
    usb_terminal_process();
}


// Reject terminal-level errors before attempting to parse the line.
static void receive_terminal_line(usb_terminal_line_result_t result, char const * line) {
    if (result != USB_TERMINAL_LINE_OK || line == NULL || !process_command_line(line))
        write_unknown_command();
}

// Parse the line, handle HELP directly, or pass color commands to the color handler.
static bool process_command_line(char const * line) {
    cli_command_data_t command;

    if (!parse_command_line(line, &command)) return false;

    if (command.command == CLI_COMMAND_HELP) {
        write_help();
        return true;
    }

    process_color_command(&command);
    return true;
}

// Extract a command and its arguments, rejecting missing or extra tokens.
static bool parse_command_line(char const * line, cli_command_data_t * command_data) {
    char const * position = line;
    char const * token;
    size_t token_size;
    cli_command_t command;
    bool valid = false;

    // The first token must identify one of the supported commands.
    if (next_token(&position, &token, &token_size) &&
        recognize_command(token, token_size, &command)) {
        command_data->command = command;

        // HELP takes no arguments; RGB and HSV each require exactly three values.
        if (command_data->command == CLI_COMMAND_HELP) {
            valid = !next_token(&position, &token, &token_size);
        } else {
            valid = true;

            // Read and parse each required numeric parameter.
            for (size_t i = 0; i < 3; i++) {
                if (!next_token(&position, &token, &token_size) ||
                    !parse_uint_value(token, token_size, &command_data->parameters[i])) {
                    valid = false;
                    break;
                }
            }

            // Reject any additional token after the required arguments.
            if (valid && next_token(&position, &token, &token_size))
                valid = false;
        }
    }

    return valid;
}

// Return the next token and advance the input cursor.
// The token points into the original line; the input is not modified.
static bool next_token(char const ** position, char const ** token, size_t * token_size) {
    // Skip separators and leave the cursor at the first non-whitespace character.
    while (**position == ' ' || **position == '\t') {
        (*position)++;
    }

    // No token remains when the cursor reaches the string terminator.
    if (**position == '\0') return false;

    // Remember the token start; token points directly into the original input line.
    *token = *position;

    // Advance the cursor until the token ends or the input line terminates.
    while (**position != '\0' && **position != ' ' && **position != '\t') {
        (*position)++;
    }

    // The cursor now points to the separator or terminator after the token.
    *token_size = (size_t)(*position - *token);

    return true;
}

// Identify a supported command by comparing its token with known command names.
static bool recognize_command(char const * token, size_t token_size, cli_command_t * cli_command) {
    if (token_equals(token, token_size, "HELP")) {
        *cli_command = CLI_COMMAND_HELP;
        return true;
    }

    if (token_equals(token, token_size, "RGB")) {
        *cli_command = CLI_COMMAND_RGB;
        return true;
    }

    if (token_equals(token, token_size, "HSV")) {
        *cli_command = CLI_COMMAND_HSV;
        return true;
    }

    return false;
}

// Compare a token with a null-terminated command name, ignoring ASCII letter case.
static bool token_equals(char const * token, size_t token_size, char const * expected) {
    size_t i = 0;

    // Compare characters until the expected command name ends.
    while (expected[i] != '\0') {
        if (i >= token_size ||
            toupper((unsigned char)token[i]) != expected[i])
            return false;

        i++;
    }

    // Equal names must also have equal lengths; prefixes are not accepted.
    return i == token_size;
}

// Parse a decimal token into uint16_t without applying RGB or HSV parameter limits.
static bool parse_uint_value(char const * token, size_t token_size, uint16_t * value) {
    uint16_t parsed = 0;

    if (token_size == 0) return false;

    // Accept decimal digits only and detect overflow before each multiply-and-add.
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

// Send the supported commands and retrieve parameter limits from the shared color definitions.
static void write_help(void) {
    color_range_t red = color_get_range(COLOR_PARAMETER_RED);
    color_range_t green = color_get_range(COLOR_PARAMETER_GREEN);
    color_range_t blue = color_get_range(COLOR_PARAMETER_BLUE);
    color_range_t hue = color_get_range(COLOR_PARAMETER_HUE);
    color_range_t saturation = color_get_range(COLOR_PARAMETER_SATURATION);
    color_range_t value = color_get_range(COLOR_PARAMETER_VALUE);
    char response[256];

    // Format the help text using the same ranges enforced by color validation.
    int response_size = snprintf(
        response, sizeof(response),
        "Supported commands:\r\n"
        "RGB <red> <green> <blue> - Set color using RGB (R: %u-%u, G: %u-%u, B: %u-%u)\r\n"
        "HSV <hue> <saturation> <value> - Set color using HSV (H: %u-%u, S: %u-%u, V: %u-%u)\r\n"
        "help - Show this help\r\n",
        (unsigned int)red.min, (unsigned int)red.max,
        (unsigned int)green.min, (unsigned int)green.max,
        (unsigned int)blue.min, (unsigned int)blue.max,
        (unsigned int)hue.min, (unsigned int)hue.max,
        (unsigned int)saturation.min, (unsigned int)saturation.max,
        (unsigned int)value.min, (unsigned int)value.max);

    // Send only a complete response that fits in the local buffer.
    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);
}

// Apply parsed color values, schedule storage, and report the command result.
static void process_color_command(cli_command_data_t const * command) {
    char const * command_name;
    char const * response_format;
    color_parameter_t validation_result;
    uint16_t invalid_value;
    char response[64];
    int response_size;

    // Select the matching HSV Picker API and response format.
    if (command->command == CLI_COMMAND_RGB) {
        command_name = "RGB";
        response_format = "Color set to R=%u G=%u B=%u\r\n";
        validation_result = hsv_picker_set_rgb(
            command->parameters[0], command->parameters[1], command->parameters[2]);
    } else {
        command_name = "HSV";
        response_format = "Color set to H=%u S=%u V=%u\r\n";
        validation_result = hsv_picker_set_hsv(
            command->parameters[0], command->parameters[1], command->parameters[2]);
    }

    // Report the first parameter rejected by the shared color validation.
    if (validation_result != COLOR_PARAMETERS_OK) {
        switch (validation_result) {
            case COLOR_PARAMETER_RED:
            case COLOR_PARAMETER_HUE: invalid_value = command->parameters[0]; break;
            case COLOR_PARAMETER_GREEN:
            case COLOR_PARAMETER_SATURATION: invalid_value = command->parameters[1]; break;
            case COLOR_PARAMETER_BLUE:
            case COLOR_PARAMETER_VALUE: invalid_value = command->parameters[2]; break;
            case COLOR_PARAMETERS_OK:
            default: return;
        }

        write_parameter_error(command_name, validation_result, invalid_value);
        return;
    }

    // Schedule the same input values for storage after the color has been applied.
    if (command->command == CLI_COMMAND_RGB) {
        hsv_picker_save_color_rgb(
            command->parameters[0], command->parameters[1], command->parameters[2]);
    } else {
        hsv_picker_save_color_hsv(
            command->parameters[0], command->parameters[1], command->parameters[2]);
    }

    // Format and send the success response using the values accepted by the API.
    response_size = snprintf(
        response, sizeof(response), response_format,
        (unsigned int)command->parameters[0],
        (unsigned int)command->parameters[1],
        (unsigned int)command->parameters[2]);

    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);
}

// Report the first invalid color parameter, its value, and the allowed range.
static void write_parameter_error(char const * command, color_parameter_t parameter, uint16_t value) {
    char const * parameter_name = NULL;
    color_range_t range = color_get_range(parameter);
    char response[96];
    int response_size;

    // Map the shared color parameter identifier to its CLI name.
    switch (parameter) {
        case COLOR_PARAMETER_RED: parameter_name = "R"; break;
        case COLOR_PARAMETER_GREEN: parameter_name = "G"; break;
        case COLOR_PARAMETER_BLUE: parameter_name = "B"; break;
        case COLOR_PARAMETER_HUE: parameter_name = "H"; break;
        case COLOR_PARAMETER_SATURATION: parameter_name = "S"; break;
        case COLOR_PARAMETER_VALUE: parameter_name = "V"; break;
        case COLOR_PARAMETERS_OK:
        default: return;
    }

    // Include the rejected value and the allowed range in one concise response.
    response_size = snprintf(
        response, sizeof(response),
        "Invalid %s parameter %s: %u is outside the allowed range (%u-%u).\r\n",
        command, parameter_name, (unsigned int)value,
        (unsigned int)range.min, (unsigned int)range.max);

    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);
}

// Report an unknown command or a line that does not match the command grammar.
static void write_unknown_command(void) {
    write_terminal_line("Unknown command\r\n");
}

// Send a null-terminated response through the USB terminal.
static void write_terminal_line(char const * text) {
    usb_terminal_write((uint8_t const *)text, strlen(text));
}
