#ifndef _TERMINAL_ESCAPE_H_
#define _TERMINAL_ESCAPE_H_

#define TERMINAL_ESCAPE_CHARACTER                0x1B
#define TERMINAL_CSI_SEQUENCE_START             '['
#define TERMINAL_CSI_CURSOR_FORWARD             'C'
#define TERMINAL_CSI_CURSOR_BACKWARD            'D'
#define TERMINAL_CSI_CURSOR_UP                  'A'
#define TERMINAL_CSI_CURSOR_DOWN                'B'
#define TERMINAL_CSI_CURSOR_HOME                'H'
#define TERMINAL_CSI_CURSOR_END                 'F'
#define TERMINAL_CSI_ERASE_LINE                 'K'
#define TERMINAL_CSI_DELETE_PARAMETER           3
#define TERMINAL_CSI_DELETE_FINAL_BYTE          '~'
#define TERMINAL_CSI_PARAMETER_DIGIT_MIN        '0'
#define TERMINAL_CSI_PARAMETER_DIGIT_MAX        '9'
#define TERMINAL_CSI_PARAMETER_MAX              999
#define TERMINAL_CSI_PARAMETER_MAX_BEFORE_DIGIT 99
#define TERMINAL_CSI_FINAL_BYTE_MIN             0x40
#define TERMINAL_CSI_FINAL_BYTE_MAX             0x7E
#define TERMINAL_CSI_PARAMETER_SEPARATOR        ';'
#define TERMINAL_BS_CHARACTER                   0x08 // backspace
#define TERMINAL_DEL_CHARACTER                  0x7F // alternative backspace

#endif
