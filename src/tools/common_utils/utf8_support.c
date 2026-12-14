#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "utf8_support.h"

static bool is_continuation_byte(uint8_t byte);
static uint32_t decode_code_point(uint8_t const *text, size_t sequence_length);
static size_t encode_code_point(uint32_t code_point, char *output);

// Validate one UTF-8 code point and return its byte length.
bool utf8_sequence_is_valid(uint8_t const *text, size_t remaining, size_t
    *sequence_length) {
    uint8_t first;

    if (text == NULL || sequence_length == NULL || remaining == 0)
        return false;

    first = text[0];

    if (first <= 0x7F) {
        *sequence_length = 1;
        return true;
    }

    if (first >= 0xC2 && first <= 0xDF) {
        if (remaining < 2 || !is_continuation_byte(text[1]))
            return false;

        *sequence_length = 2;
        return true;
    }

    if (first >= 0xE0 && first <= 0xEF) {
        if (remaining < 3 || !is_continuation_byte(text[1]) ||
            !is_continuation_byte(text[2]))
            return false;

        // Exclude overlong encodings and UTF-16 surrogate code points.
        if ((first == 0xE0 && text[1] < 0xA0) ||
            (first == 0xED && text[1] > 0x9F))
            return false;

        *sequence_length = 3;
        return true;
    }

    if (first >= 0xF0 && first <= 0xF4) {
        if (remaining < 4 || !is_continuation_byte(text[1]) ||
            !is_continuation_byte(text[2]) || !is_continuation_byte(text[3]))
            return false;

        // Keep code points within the Unicode range U+10000..U+10FFFF.
        if ((first == 0xF0 && text[1] < 0x90) ||
            (first == 0xF4 && text[1] > 0x8F))
            return false;

        *sequence_length = 4;
        return true;
    }

    return false;
}

// Convert ASCII and Cyrillic uppercase letters to lowercase.
bool utf8_to_lowercase(char const *input, char *output, size_t output_size) {
    size_t input_size;
    size_t input_offset = 0;
    size_t output_offset = 0;

    if (input == NULL || output == NULL || output_size == 0)
        return false;

    input_size = strlen(input);
    if (input_size == 0)
        return false;

    while (input_offset < input_size) {
        size_t sequence_length;
        uint32_t code_point;

        if (!utf8_sequence_is_valid((uint8_t const *)&input[input_offset],
                                    input_size - input_offset,
                                        &sequence_length))
            return false;

        code_point = decode_code_point((uint8_t const
            *)&input[input_offset], sequence_length);

        if (code_point >= 'A' && code_point <= 'Z')
            code_point += 'a' - 'A';
        else if (code_point >= 0x0410 && code_point <= 0x042F)
            code_point += 0x20;
        else if (code_point == 0x0401)
            code_point = 0x0451;

        // Case conversion preserves the encoded byte length.
        if (sequence_length >= output_size - output_offset)
            return false;

        output_offset += encode_code_point(code_point, &output[output_offset]);
        input_offset += sequence_length;
    }

    output[output_offset] = '\0';
    return true;
}

// Return the byte length of the code point immediately before the cursor.
uint8_t utf8_get_previous_char_size(char const *text, size_t cursor_position) {
    size_t position;

    if (text == NULL || cursor_position == 0)
        return 0;

    position = cursor_position - 1;

    // Skip continuation bytes to find the first byte of the code point.
    while (position > 0 && is_continuation_byte((uint8_t)text[position]))
        position--;

    if (((uint8_t)text[position] & 0x80) == 0) return 1;
    if (((uint8_t)text[position] & 0xE0) == 0xC0) return 2;
    if (((uint8_t)text[position] & 0xF0) == 0xE0) return 3;
    return 4;
}

// Return the byte length of the code point at the start of the string.
uint8_t utf8_get_next_char_size(char const *text) {
    uint8_t first;

    if (text == NULL || text[0] == '\0')
        return 0;

    first = (uint8_t)text[0];

    if ((first & 0x80) == 0) return 1;
    if ((first & 0xE0) == 0xC0) return 2;
    if ((first & 0xF0) == 0xE0) return 3;
    return 4;
}

// Count code points in the byte range [start, end).
size_t utf8_count_characters(char const *text, size_t start, size_t end) {
    size_t count = 0;

    if (text == NULL || start > end)
        return 0;

    while (start < end) {
        uint8_t sequence_length = utf8_get_next_char_size(&text[start]);

        if (sequence_length == 0)
            return count;

        start += sequence_length;
        count++;
    }

    return count;
}

// Check whether a byte is a UTF-8 continuation byte.
static bool is_continuation_byte(uint8_t byte) {
    return (byte & 0xC0) == 0x80;
}

// Decode a previously validated UTF-8 sequence into a Unicode code point.
static uint32_t decode_code_point(uint8_t const *text, size_t sequence_length) {
    if (sequence_length == 1)
        return text[0];

    if (sequence_length == 2)
        return ((uint32_t)(text[0] & 0x1F) << 6) |
               (uint32_t)(text[1] & 0x3F);

    if (sequence_length == 3)
        return ((uint32_t)(text[0] & 0x0F) << 12) |
               ((uint32_t)(text[1] & 0x3F) << 6) |
               (uint32_t)(text[2] & 0x3F);

    return ((uint32_t)(text[0] & 0x07) << 18) |
           ((uint32_t)(text[1] & 0x3F) << 12) |
           ((uint32_t)(text[2] & 0x3F) << 6) |
           (uint32_t)(text[3] & 0x3F);
}

// Encode a Unicode code point as UTF-8.
static size_t encode_code_point(uint32_t code_point, char *output) {
    if (code_point <= 0x7F) {
        output[0] = (char)code_point;
        return 1;
    }

    if (code_point <= 0x7FF) {
        output[0] = (char)(0xC0 | (code_point >> 6));
        output[1] = (char)(0x80 | (code_point & 0x3F));
        return 2;
    }

    if (code_point <= 0xFFFF) {
        output[0] = (char)(0xE0 | (code_point >> 12));
        output[1] = (char)(0x80 | ((code_point >> 6) & 0x3F));
        output[2] = (char)(0x80 | (code_point & 0x3F));
        return 3;
    }

    output[0] = (char)(0xF0 | (code_point >> 18));
    output[1] = (char)(0x80 | ((code_point >> 12) & 0x3F));
    output[2] = (char)(0x80 | ((code_point >> 6) & 0x3F));
    output[3] = (char)(0x80 | (code_point & 0x3F));
    return 4;
}
