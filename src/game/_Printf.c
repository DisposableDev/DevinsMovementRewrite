#include <stdarg.h>
#include <string.h>
#include "printf.h"

static const char sFlags[] = " +-#0";
static const u32 sFlagBits[] = { FLAGS_SPACE, FLAGS_PLUS, FLAGS_MINUS, FLAGS_HASH, FLAGS_ZERO };
static const char sSpaces[] = "                                ";
static const char sZeroes[] = "00000000000000000000000000000000";

static void _Putfld(printf_struct *field, va_list *args, u8 type, char *buff);

static inline s32 read_decimal(const char **cursor) {
    s32 value = 0;
    while (**cursor >= '0' && **cursor <= '9') {
        // Preserve the original width and precision limit while consuming every digit.
        if (value < 999) {
            value = 10 * value + (**cursor - '0');
        }
        (*cursor)++;
    }
    return value;
}

// The writer advances its own cursor. NULL stops output immediately, including padding.
#define WRITE_BYTES(data, count)                                                                       \
    do {                                                                                               \
        s32 length = (count);                                                                          \
        if (length > 0) {                                                                              \
            dst = prout(dst, (data), length);                                                          \
            if (dst == NULL) {                                                                         \
                goto done;                                                                             \
            }                                                                                          \
            field.size += length;                                                                      \
        }                                                                                              \
    } while (0)

#define PAD(data, count)                                                                               \
    do {                                                                                               \
        for (s32 left = (count); left > 0; left -= 32) {                                               \
            WRITE_BYTES(data, left > 32 ? 32 : left);                                                  \
        }                                                                                              \
    } while (0)

s32 _Printf(char *(*prout)(char *, const char *, size_t), char *dst, const char *fmt, va_list input) {
    printf_struct field;
    char digits[32];
    va_list args;
    va_copy(args, input);
    field.size = 0;
    while (*fmt != 0) {
        const char *start = fmt;
        while (*fmt != 0 && *fmt != '%') {
            fmt++;
        }
        WRITE_BYTES(start, fmt - start);
        if (*fmt == 0) {
            break;
        }
        fmt++;
        field.flags = 0;
        while (*fmt != 0) {
            const char *flag = strchr(sFlags, *fmt);
            if (flag == NULL) {
                break;
            }
            field.flags |= sFlagBits[flag - sFlags];
            fmt++;
        }
        if (*fmt == '*') {
            field.width = va_arg(args, s32);
            if (field.width < -0x7FFFFFFF) {
                break; // The magnitude of INT_MIN cannot be represented as a width.
            }
            if (field.width < 0) {
                field.width = -field.width;
                field.flags |= FLAGS_MINUS;
            }
            fmt++;
        } else {
            field.width = read_decimal(&fmt);
        }

        field.precision = -1;
        if (*fmt == '.') {
            fmt++;
            if (*fmt == '*') {
                field.precision = va_arg(args, s32);
                fmt++;
            } else {
                field.precision = read_decimal(&fmt);
            }
        }

        field.length = 0;
        if (*fmt == 'h' || *fmt == 'l' || *fmt == 'L') {
            field.length = *fmt++;
            if (field.length == 'l' && *fmt == 'l') {
                field.length = 'L';
                fmt++;
            }
        }
        if (*fmt == 0) {
            break; // Incomplete conversion, including a trailing percent sign.
        }
        // A variable precision still needs room in a signed count for the
        // integer part of a double (up to 309 digits) and rounding digits.
        if (field.precision > 0x7FFFFFFF - 320 && *fmt != 's') {
            break;
        }

        _Putfld(&field, &args, *fmt++, digits);
        field.width -= field.part1_len + field.num_leading_zeros + field.part2_len + field.num_mid_zeros
                       + field.part3_len + field.num_trailing_zeros;
        if (!(field.flags & FLAGS_MINUS)) {
            PAD(sSpaces, field.width);
        }
        WRITE_BYTES(digits, field.part1_len);
        PAD(sZeroes, field.num_leading_zeros);
        WRITE_BYTES(field.buff, field.part2_len);
        PAD(sZeroes, field.num_mid_zeros);
        WRITE_BYTES(field.buff + field.part2_len, field.part3_len);
        PAD(sZeroes, field.num_trailing_zeros);
        if (field.flags & FLAGS_MINUS) {
            PAD(sSpaces, field.width);
        }
    }
done:
    va_end(args);
    return field.size;
}

static void _Putfld(printf_struct *field, va_list *args, u8 type, char *buff) {
    field->part1_len = 0;
    field->num_leading_zeros = 0;
    field->part2_len = 0;
    field->num_mid_zeros = 0;
    field->part3_len = 0;
    field->num_trailing_zeros = 0;

    switch (type) {
        case 'c':
            buff[field->part1_len++] = va_arg(*args, s32);
            break;

        case 'd':
        case 'i':
            // On the N64 int and long are both 32 bits. Only ll consumes two words.
            field->value.s64 = field->length == 'L' ? va_arg(*args, s64) : va_arg(*args, s32);
            if (field->length == 'h') {
                field->value.s64 = (s16) field->value.s64;
            }

            if (field->value.s64 < 0) {
                buff[field->part1_len++] = '-';
            } else if (field->flags & FLAGS_PLUS) {
                buff[field->part1_len++] = '+';
            } else if (field->flags & FLAGS_SPACE) {
                buff[field->part1_len++] = ' ';
            }

            field->buff = &buff[field->part1_len];

            _Litob(field, type);
            break;

        case 'x':
        case 'X':
        case 'u':
        case 'o':
            field->value.u64 = field->length == 'L' ? va_arg(*args, u64) : va_arg(*args, u32);
            if (field->length == 'h') {
                field->value.u64 = (u16) field->value.u64;
            }
            if (field->flags & FLAGS_HASH) {
                buff[field->part1_len++] = '0';
                if (type == 'x' || type == 'X') {
                    buff[field->part1_len++] = type;
                }
            }
            field->buff = &buff[field->part1_len];
            _Litob(field, type);
            break;

        case 'e':
        case 'f':
        case 'g':
        case 'E':
        case 'G':
            field->value.f64 = va_arg(*args, f64);
            if (field->value.u64 >> 63) {
                buff[field->part1_len++] = '-';
            } else if (field->flags & FLAGS_PLUS) {
                buff[field->part1_len++] = '+';
            } else if (field->flags & FLAGS_SPACE) {
                buff[field->part1_len++] = ' ';
            }
            field->buff = &buff[field->part1_len];
            _Ldtob(field, type);
            break;

        case 'n':
            if (field->length == 'h') {
                *va_arg(*args, s16 *) = field->size;
            } else if (field->length == 'L') {
                *va_arg(*args, s64 *) = field->size;
            } else {
                *va_arg(*args, s32 *) = field->size;
            }
            break;

        case 'p':
            field->value.u64 = (uintptr_t) va_arg(*args, void *);
            field->buff = &buff[field->part1_len];
            _Litob(field, 'x');
            break;

        case 's':
            field->buff = va_arg(*args, char *);
            if (field->precision < 0) {
                field->part2_len = strlen(field->buff);
            } else {
                // A precision-limited string need not have a terminator.
                while (field->part2_len < field->precision && field->buff[field->part2_len] != 0) {
                    field->part2_len++;
                }
            }
            break;

        default:
            buff[field->part1_len++] = type;
            break;
    }
}

typedef struct {
    char *text;
    size_t capacity;
    size_t length;
} PrintBuffer;

static char *write_to_buffer(char *buffer, const char *data, size_t size) {
    PrintBuffer *output = (PrintBuffer *) buffer;
    size_t available = output->capacity - 1 - output->length;
    size_t count = size < available ? size : available;
    memcpy(output->text + output->length, data, count);
    output->length += count;
    return count == size ? buffer : NULL;
}

s32 format_text_buffer(char *text, size_t capacity, const char *fmt, va_list args) {
    PrintBuffer output = { text, capacity, 0 };
    if (capacity == 0) {
        return 0;
    }
    _Printf(write_to_buffer, (char *) &output, fmt, args);
    text[output.length] = '\0';
    return output.length;
}
