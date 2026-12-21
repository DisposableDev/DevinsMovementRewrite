#include <stdlib.h>
#include <string.h>
#include "printf.h"

#define BUFF_LEN 0x20

static void _Genld(printf_struct *px, u8 code, u8 *p, s16 nsig, s16 xexp);

// Element i scales by 10 raised to the power 2^i.
static const f64 sPowersOfTen[] = {
    10e0L, 10e1L, 10e3L, 10e7L, 10e15L, 10e31L, 10e63L, 10e127L, 10e255L
};

void _Ldtob(printf_struct *args, u8 type) {
    u8 buff[BUFF_LEN];
    u8 *ptr = buff;
    f64 val = args->value.f64;
    s16 exponent = (args->value.u64 >> 52) & 0x7FF;
    s32 nsig;
    s16 exp;
    s32 i;
    s32 n;

    if (args->precision < 0) {
        args->precision = 6;
    } else if (args->precision == 0 && (type == 'g' || type == 'G')) {
        args->precision = 1;
    }

    if (exponent == 0x7FF) {
        u64 fraction = args->value.u64 & ((1ULL << 52) - 1);
        args->part2_len = 3;
        memcpy(args->buff, fraction ? "NaN" : "Inf", args->part2_len);
        return;
    }
    if (exponent == 0) {
        // Match the console formatter's treatment of zero and subnormal values.
        nsig = 0;
        exp = 0;
    } else {
        if (val < 0) {
            val = -val;
        }
        // Approximate log10(2), then scale in multiples of four decimal places.
        // Preserve the multiplication order at rounding boundaries.
        exp = (exponent - 1022) * 30103 / 100000 - 4;
        if (exp < 0) {
            n = (3 - exp) & ~3;
            exp = -n;
            for (i = 0; n > 0; n >>= 1, i++) {
                if ((n & 1) != 0) {
                    val *= sPowersOfTen[i];
                }
            }
        } else if (exp > 0) {
            f64 factor = 1;
            exp &= ~3;
            for (n = exp, i = 0; n > 0; n >>= 1, i++) {
                if ((n & 1) != 0) {
                    factor *= sPowersOfTen[i];
                }
            }
            val /= factor;
        }
        // Up to three eight-digit groups, with a spare zero for a rounding carry.
        s32 gen = (type == 'f' ? exp + 10 : 6) + args->precision;
        if (gen > 19) {
            gen = 19;
        }
        *ptr++ = '0';
        while (gen > 0 && 0 < val) {
            s32 lo = val;
            s32 j;
            if ((gen -= 8) > 0) {
                val = (val - lo) * 1.0e8;
            }
            ptr += 8;
            for (j = 8; lo > 0 && --j >= 0;) {
                ldiv_t qr = ldiv(lo, 10);
                *--ptr = qr.rem + '0';
                lo = qr.quot;
            }
            while (--j >= 0) {
                ptr--;
                *ptr = '0';
            }
            ptr += 8;
        }

        // Tiny fixed-point values may have generated no digits at all.
        gen = ptr - &buff[1];
        exp += 7;
        for (ptr = &buff[1]; gen > 0 && *ptr == '0'; ptr++) {
            --gen;
            --exp;
        }

        nsig = args->precision;
        if (type == 'f') {
            nsig += exp + 1;
        } else if (type == 'e' || type == 'E') {
            nsig++;
        }
        if (gen < nsig) {
            nsig = gen;
        }
        if (nsig > 0) {
            u8 drop = nsig < gen && ptr[nsig] > '4' ? '9' : '0';
            s32 last = nsig - 1;
            while (ptr[last] == drop) {
                nsig--;
                last--;
            }
            if (drop == '9') {
                ptr[last]++;
            }
            if (last < 0) {
                --ptr;
                ++nsig;
                ++exp;
            }
        }
    }
    _Genld(args, type, ptr, nsig, exp);
}

static void _Genld(printf_struct *px, u8 code, u8 *p, s16 nsig, s16 xexp) {
    u8 point = '.';
    if (nsig <= 0) {
        nsig = 1;
        p = (u8 *) "0";
    }

    if (code == 'f'
        || ((code == 'g' || code == 'G') && (-4 <= xexp) && (xexp < px->precision))) { /* 'f' format */
        ++xexp;            /* change to leading digit count */
        if (code != 'f') { /* fixup for 'g' */
            if (!(px->flags & FLAGS_HASH) && nsig < px->precision) {
                px->precision = nsig;
            }
            if ((px->precision -= xexp) < 0) {
                px->precision = 0;
            }
        }
        if (xexp <= 0) { /* digits only to right of point */
            px->buff[px->part2_len++] = '0';
            if (0 < px->precision || px->flags & FLAGS_HASH) {
                px->buff[px->part2_len++] = point;
            }
            if (px->precision < -xexp) {
                xexp = -px->precision;
            }
            px->num_mid_zeros = -xexp;
            px->precision += xexp;
            if (px->precision < nsig) {
                nsig = px->precision;
            }
            px->part3_len = nsig;
            memcpy(&px->buff[px->part2_len], p, nsig);
            px->num_trailing_zeros = px->precision - nsig;
        } else if (nsig < xexp) { /* zeros before point */
            memcpy(&px->buff[px->part2_len], p, nsig);
            px->part2_len += nsig;
            px->num_mid_zeros = xexp - nsig;
            if (0 < px->precision || px->flags & FLAGS_HASH) {
                px->buff[px->part2_len] = point;
                ++px->part3_len;
            }
            px->num_trailing_zeros = px->precision;
        } else { /* enough digits before point */
            memcpy(&px->buff[px->part2_len], p, xexp);
            px->part2_len += xexp;
            nsig -= xexp;
            if (0 < px->precision || px->flags & FLAGS_HASH) {
                px->buff[px->part2_len++] = point;
            }
            if (px->precision < nsig) {
                nsig = px->precision;
            }
            memcpy(&px->buff[px->part2_len], p + xexp, nsig);
            px->part2_len += nsig;
            px->num_mid_zeros = px->precision - nsig;
        }
    } else {                              /* 'e' format */
        if (code == 'g' || code == 'G') { /* fixup for 'g' */
            if (nsig < px->precision) {
                px->precision = nsig;
            }
            if (--px->precision < 0) {
                px->precision = 0;
            }
            code = code == 'g' ? 'e' : 'E';
        }
        px->buff[px->part2_len++] = *p++;
        if (0 < px->precision || px->flags & FLAGS_HASH) {
            px->buff[px->part2_len++] = point;
        }
        if (0 < px->precision) { /* put fraction digits */
            if (px->precision < --nsig) {
                nsig = px->precision;
            }
            memcpy(&px->buff[px->part2_len], p, nsig);
            px->part2_len += nsig;
            px->num_mid_zeros = px->precision - nsig;
        }
        p = (u8 *) &px->buff[px->part2_len]; /* put exponent */
        *p++ = code;
        if (0 <= xexp) {
            *p++ = '+';
        } else { /* negative exponent */
            *p++ = '-';
            xexp = -xexp;
        }
        if (100 <= xexp) { /* put oversize exponent */
            if (1000 <= xexp) {
                *p++ = xexp / 1000 + '0';
                xexp %= 1000;
            }
            *p++ = xexp / 100 + '0';
            xexp %= 100;
        }
        *p++ = xexp / 10 + '0';
        xexp %= 10;
        *p++ = xexp + '0';
        px->part3_len = p - (u8 *) &px->buff[px->part2_len];
    }
    if ((px->flags & (FLAGS_ZERO | FLAGS_MINUS)) == FLAGS_ZERO) { /* pad with leading zeros */
        int n =
            px->part1_len + px->part2_len + px->num_mid_zeros + px->part3_len + px->num_trailing_zeros;

        if (n < px->width) {
            px->num_leading_zeros = px->width - n;
        }
    }
}
