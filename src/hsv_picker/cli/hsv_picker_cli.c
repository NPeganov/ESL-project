#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>


#include "hsv_picker/hsv_picker.h"
#include "tools/common_utils/color.h"
#include "hsv_picker/colors_collection/colors_collection.h"
#include "tools/usb_terminal/usb_terminal.h"
#include "tools/usb_logger/usb_logger.h"

#include "internal/command_parser.h"

#include "hsv_picker_cli.h"

static void receive_terminal_line(
    usb_terminal_line_result_t result, char const *line);
static bool process_command_line(char const *line);
static void write_help(void);
static void process_color_command(command_parser_data_t const *command);
static void process_show_color(void);
static void process_add_color_command(command_parser_data_t const *command);
static void process_named_color_command(command_parser_data_t const *command);
static void process_list_colors(void);
static uint16_t get_invalid_color_value(
    color_parameter_t parameter, uint16_t const values[3]);
static void write_parameter_error(
    char const *command, color_parameter_t parameter, uint16_t value);
static void write_named_color_result(
    cc_result_t result, char const *operation, char const *name);
static void write_unknown_command(void);
static void write_terminal_line(char const *text);


// Initialize the CLI input handler and the USB terminal.
bool hsv_picker_cli_init(void) {
    return usb_terminal_init(receive_terminal_line, USB_TERMINAL_EOL_CR);
}

// Process pending USB terminal events and input lines.
void hsv_picker_cli_process(void) {
    usb_terminal_process();
}


// Reject terminal-level errors before attempting to parse the line.
static void receive_terminal_line(
    usb_terminal_line_result_t result, char const *line) {
    if (result == USB_TERMINAL_LINE_OK && line != NULL)
        log_info("CLI command: %s", log_string(line));

    if (result != USB_TERMINAL_LINE_OK || line == NULL ||
        !process_command_line(line))
        write_unknown_command();
}

// Parse the line and route the command to its handler.
static bool process_command_line(char const *line) {
    command_parser_data_t command;

    if (!command_parser_parse(line, &command)) return false;

    switch (command.command) {
        case CLI_COMMAND_HELP:
            write_help();
            break;

        case CLI_COMMAND_RGB:
        case CLI_COMMAND_HSV:
            process_color_command(&command);
            break;

        case CLI_COMMAND_ADD_RGB_COLOR:
        case CLI_COMMAND_ADD_HSV_COLOR:
        case CLI_COMMAND_ADD_CURRENT_COLOR:
            process_add_color_command(&command);
            break;

        case CLI_COMMAND_DEL_COLOR:
        case CLI_COMMAND_APPLY_COLOR:
            process_named_color_command(&command);
            break;

        case CLI_COMMAND_LIST_COLORS:
            process_list_colors();
            break;

        case CLI_COMMAND_SHOW_COLOR:
            process_show_color();
            break;
    }

    return true;
}

// Send the supported commands and show limits from shared color definitions.
static void write_help(void) {
    color_range_t red = color_get_range(COLOR_PARAMETER_RED);
    color_range_t green = color_get_range(COLOR_PARAMETER_GREEN);
    color_range_t blue = color_get_range(COLOR_PARAMETER_BLUE);
    color_range_t hue = color_get_range(COLOR_PARAMETER_HUE);
    color_range_t saturation = color_get_range(COLOR_PARAMETER_SATURATION);
    color_range_t value = color_get_range(COLOR_PARAMETER_VALUE);
    char response[512];

    int response_size = snprintf(
        response, sizeof(response),
        "Available commands:\r\n"
        "  RGB [red green blue]       Show or set current RGB color\r\n"
        "  HSV [hue saturation value] Show or set current HSV color\r\n"
        "  add_rgb_color <r> <g> <b> <name>\r\n"
        "  add_hsv_color <h> <s> <v> <name>\r\n"
        "  add_current_color <name>\r\n"
        "  del_color <name>\r\n"
        "  apply_color <name>\r\n"
        "  list_colors\r\n"
        "  show_color                Show current color in HSV and RGB\r\n"
        "  help\r\n"
        "\r\n"
        "RGB ranges: R=%u-%u, G=%u-%u, B=%u-%u\r\n"
        "HSV ranges: H=%u-%u, S=%u-%u, V=%u-%u\r\n",
        (unsigned int)red.min, (unsigned int)red.max,
        (unsigned int)green.min, (unsigned int)green.max,
        (unsigned int)blue.min, (unsigned int)blue.max,
        (unsigned int)hue.min, (unsigned int)hue.max,
        (unsigned int)saturation.min, (unsigned int)saturation.max,
        (unsigned int)value.min, (unsigned int)value.max);

    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);
}

// Apply parsed RGB or HSV values, or display the current representation.
static void process_color_command(command_parser_data_t const *command) {
    char const *command_name;
    color_parameter_t result;

    if (command->show_current) {
        color_hsv_t hsv;
        color_rgb_t rgb;
        char response[96];
        int response_size;

        if (!hsv_picker_get_hsv(&hsv)) {
            write_terminal_line("Unable to read current color.\r\n");
            return;
        }

        if (command->command == CLI_COMMAND_HSV) {
            response_size = snprintf(response, sizeof(response),
                                     "Current color: H=%u S=%u V=%u\r\n",
                                     (unsigned int)hsv.hue,
                                     (unsigned int)hsv.saturation,
                                     (unsigned int)hsv.value);
        } else {
            rgb = color_hsv_to_rgb(hsv);
            response_size = snprintf(response, sizeof(response),
                                     "Current color: R=%u G=%u B=%u\r\n",
                                     (unsigned int)rgb.red,
                                     (unsigned int)rgb.green,
                                     (unsigned int)rgb.blue);
        }

        if (response_size > 0 && (size_t)response_size < sizeof(response))
            usb_terminal_write(
                (uint8_t const *)response, (size_t)response_size);
        return;
    }

    if (command->command == CLI_COMMAND_RGB) {
        command_name = "RGB";
        result = hsv_picker_set_rgb(
            command->parameters[0], command->parameters[1],
            command->parameters[2]);
    } else {
        command_name = "HSV";
        result = hsv_picker_set_hsv(
            command->parameters[0], command->parameters[1],
            command->parameters[2]);
    }

    if (result != COLOR_PARAMETERS_OK) {
        write_parameter_error(
            command_name, result,
            get_invalid_color_value(result, command->parameters));
        return;
    }

    write_terminal_line("Current color updated.\r\n");
}

// Add a named color without changing the current LED color.
static void process_add_color_command(command_parser_data_t const *command) {
    color_hsv_t hsv;
    uint16_t values[3];
    color_parameter_t invalid_parameter = COLOR_PARAMETERS_OK;
    cc_result_t result;
    char const *command_name;
    char response[112];
    int response_size;

    if (command->command == CLI_COMMAND_ADD_CURRENT_COLOR) {
        if (!hsv_picker_get_hsv(&hsv)) {
            write_terminal_line("Unable to read current color.\r\n");
            return;
        }

        command_name = "add_current_color";
        values[0] = hsv.hue;
        values[1] = hsv.saturation;
        values[2] = hsv.value;
        result = cc_add_hsv_color(
            command->name, values[0], values[1], values[2], &invalid_parameter);
    } else {
        values[0] = command->parameters[0];
        values[1] = command->parameters[1];
        values[2] = command->parameters[2];

        if (command->command == CLI_COMMAND_ADD_RGB_COLOR) {
            command_name = "add_rgb_color";
            result = cc_add_rgb_color(
                command->name, values[0], values[1], values[2],
                &invalid_parameter);
        } else {
            command_name = "add_hsv_color";
            result = cc_add_hsv_color(
                command->name, values[0], values[1], values[2],
                &invalid_parameter);
        }
    }

    if (result == CC_INVALID_COLOR &&
        invalid_parameter != COLOR_PARAMETERS_OK) {
        write_parameter_error(
            command_name, invalid_parameter,
            get_invalid_color_value(invalid_parameter, values));
        return;
    }

    if (result != CC_SUCCESS) {
        write_named_color_result(result, "saved", command->name);
        return;
    }

    if (cc_find_color(command->name, &hsv) != CC_SUCCESS) {
        write_terminal_line("Color added, but unable to read it back.\r\n");
        return;
    }

    response_size = snprintf(
        response, sizeof(response),
        "Color '%s' added to collection:\r\n"
        "  HSV: H=%u S=%u V=%u\r\n",
        command->name, (unsigned int)hsv.hue,
        (unsigned int)hsv.saturation, (unsigned int)hsv.value);

    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);

    process_list_colors();
}

// Delete a named color or apply it as the current color.
static void process_named_color_command(command_parser_data_t const *command) {
    color_hsv_t hsv;
    cc_result_t result;
    char response[96];
    int response_size;

    if (command->command == CLI_COMMAND_DEL_COLOR) {
        result = cc_delete_color(command->name);
        if (result != CC_SUCCESS) {
            write_named_color_result(result, "deleted", command->name);
            return;
        }

        response_size = snprintf(
            response, sizeof(response),
            "Color '%s' deleted from collection.\r\n", command->name);
        if (response_size > 0 && (size_t)response_size < sizeof(response))
            usb_terminal_write(
                (uint8_t const *)response, (size_t)response_size);

        process_list_colors();
        return;
    }

    result = cc_find_color(command->name, &hsv);
    if (result != CC_SUCCESS) {
        write_named_color_result(result, "applied", command->name);
        return;
    }

    if (hsv_picker_set_hsv(
            hsv.hue, hsv.saturation, hsv.value) != COLOR_PARAMETERS_OK) {
        write_terminal_line("Unable to apply saved color.\r\n");
        return;
    }

    write_named_color_result(CC_SUCCESS, "applied", command->name);
}


// Print the current color in both HSV and RGB representations.
static void process_show_color(void) {
    color_hsv_t hsv;
    color_rgb_t rgb;
    char response[112];
    int response_size;

    if (!hsv_picker_get_hsv(&hsv)) {
        write_terminal_line("Unable to read current color.\r\n");
        return;
    }

    rgb = color_hsv_to_rgb(hsv);
    response_size = snprintf(
        response, sizeof(response),
        "Current color:\r\n"
        "  HSV: H=%u S=%u V=%u\r\n"
        "  RGB: R=%u G=%u B=%u\r\n",
        (unsigned int)hsv.hue, (unsigned int)hsv.saturation,
        (unsigned int)hsv.value, (unsigned int)rgb.red,
        (unsigned int)rgb.green, (unsigned int)rgb.blue);

    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);
}

// Print all named colors in insertion order.
static void process_list_colors(void) {
    uint8_t count;
    char name[CC_MAX_NAME_LENGTH + 1];
    char response[96];
    color_hsv_t hsv;
    int response_size;

    if (cc_get_color_count(&count) != CC_SUCCESS) {
        write_terminal_line("Unable to read saved colors.\r\n");
        return;
    }

    if (count == 0) {
        write_terminal_line("No saved colors.\r\n");
        return;
    }

    response_size = snprintf(
        response, sizeof(response), "Saved colors (%u/%u):\r\n",
        (unsigned int)count, (unsigned int)CC_MAX_COLORS);
    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);

    for (uint8_t i = 0; i < count; i++) {
        if (cc_get_color_at(i, name, sizeof(name), &hsv) != CC_SUCCESS) {
            write_terminal_line("Unable to read saved color entry.\r\n");
            return;
        }

        response_size = snprintf(
            response, sizeof(response), "  %u. %s\r\n"
            "     HSV: H=%u S=%u V=%u\r\n",
            (unsigned int)(i + 1), name,
            (unsigned int)hsv.hue, (unsigned int)hsv.saturation,
            (unsigned int)hsv.value);

        if (response_size > 0 && (size_t)response_size < sizeof(response))
            usb_terminal_write(
                (uint8_t const *)response, (size_t)response_size);
    }
}

// Return the value corresponding to the first invalid color parameter.
static uint16_t get_invalid_color_value(
    color_parameter_t parameter, uint16_t const values[3]) {
    switch (parameter) {
        case COLOR_PARAMETER_RED:
        case COLOR_PARAMETER_HUE: return values[0];
        case COLOR_PARAMETER_GREEN:
        case COLOR_PARAMETER_SATURATION: return values[1];
        case COLOR_PARAMETER_BLUE:
        case COLOR_PARAMETER_VALUE: return values[2];
        case COLOR_PARAMETERS_OK:
        default: return 0;
    }
}

// Report the first invalid color parameter and its allowed range.
static void write_parameter_error(
    char const *command, color_parameter_t parameter, uint16_t value) {
    char const *parameter_name = NULL;
    color_range_t range = color_get_range(parameter);
    char response[112];
    int response_size;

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

    response_size = snprintf(
        response, sizeof(response),
        "Invalid %s parameter:\r\n"
        "  %s = %u\r\n"
        "  Allowed range: %u-%u\r\n",
        command, parameter_name, (unsigned int)value,
        (unsigned int)range.min, (unsigned int)range.max);

    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);
}

// Report the result of a named-color operation.
static void write_named_color_result(
    cc_result_t result, char const *operation, char const *name) {
    char response[112];
    int response_size;

    if (result == CC_SUCCESS) {
        response_size = snprintf(
            response, sizeof(response), "Color '%s' %s.\r\n",
            name, operation);
    } else {
        switch (result) {
            case CC_NAME_ALREADY_EXISTS:
                response_size = snprintf(
                    response, sizeof(response),
                    "Color name already exists: %s\r\n", name);
                break;
            case CC_NOT_FOUND:
                response_size = snprintf(
                    response, sizeof(response),
                    "Color not found: %s\r\n", name);
                break;
            case CC_FULL:
                response_size = snprintf(
                    response, sizeof(response),
                    "Color collection is full (maximum %u).\r\n",
                    (unsigned int)CC_MAX_COLORS);
                break;
            case CC_INVALID_NAME:
                write_terminal_line(
                    "Invalid color name (UTF-8, 1-32 bytes).\r\n");
                return;
            case CC_INVALID_COLOR:
                write_terminal_line("Invalid color values.\r\n");
                return;
            case CC_STORAGE_ERROR:
                write_terminal_line("Flash storage error.\r\n");
                return;
            default:
                response_size = snprintf(
                    response, sizeof(response),
                    "Color operation failed (error %u).\r\n",
                    (unsigned int)result);
                break;
        }
    }

    if (response_size > 0 && (size_t)response_size < sizeof(response))
        usb_terminal_write((uint8_t const *)response, (size_t)response_size);
}

// Report an unknown command or a line that does not match the command grammar.
static void write_unknown_command(void) {
    write_terminal_line("Unknown command or invalid arguments.\r\n");
}

// Send a null-terminated response through the USB terminal.
static void write_terminal_line(char const *text) {
    usb_terminal_write((uint8_t const *)text, strlen(text));
}
