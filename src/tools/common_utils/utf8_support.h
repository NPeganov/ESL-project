#ifndef _UTF8_SUPPORT_H_
#define _UTF8_SUPPORT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Validate one UTF-8 code point and return its byte length.
// sequence_length is updated only when the sequence is valid.
bool utf8_sequence_is_valid(uint8_t const *text, size_t remaining, size_t
    *sequence_length);

// Convert ASCII and Cyrillic uppercase letters to lowercase.
// The input must be a NUL-terminated UTF-8 string. Empty names are rejected.
// Other valid code points are preserved without Unicode normalization.
bool utf8_to_lowercase(char const *input, char *output, size_t output_size);

// Return the byte length of the code point adjacent to a byte position.
// The text must contain valid UTF-8. The previous-character position must
// be greater than zero and point immediately after a complete code point.
// The next-character function returns zero at the end of the string.
uint8_t utf8_get_previous_char_size(char const *text, size_t cursor_position);
uint8_t utf8_get_next_char_size(char const *text);

// Count code points in the byte range [start, end).
// Both offsets must be within the string and on UTF-8 code point boundaries.
size_t utf8_count_characters(char const *text, size_t start, size_t end);

#endif
