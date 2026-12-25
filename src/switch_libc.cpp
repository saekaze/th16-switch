// What the port needs and devkitPro's newlib lacks or does differently:
// iconv (Shift-JIS <-> UTF-8 only), flock, and float math functions that
// give th16.exe's results.
#include <errno.h>
#include <fcntl.h>
#include <iconv.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <algorithm>

#include "cp932_table.inc"

// ---------------------------------------------------------------------------
// iconv, for upstream's port/src/port_text.cpp.

namespace
{

const uintptr_t TO_UTF8 = 1;
const uintptr_t TO_CP932 = 2;

bool is_sjis(const char *name)
{
    return strcmp(name, "CP932") == 0 || strcmp(name, "SHIFT_JIS") == 0;
}

// Both decoders return the number of bytes used, 0 for invalid input and -1
// for a character cut off at the end.
int decode_cp932(const unsigned char *s, size_t n, uint32_t *c)
{
    unsigned lead = s[0];
    if (lead < 0x80)
    {
        *c = lead;
        return 1;
    }
    if (lead >= 0xa1 && lead <= 0xdf) // half-width katakana
    {
        *c = 0xff61 + (lead - 0xa1);
        return 1;
    }
    int row;
    if (lead >= 0x81 && lead <= 0x9f)
    {
        row = lead - 0x81;
    }
    else if (lead >= 0xe0 && lead <= 0xfc)
    {
        row = lead - 0xe0 + 31;
    }
    else
    {
        return 0;
    }
    if (n < 2)
    {
        return -1;
    }
    unsigned trail = s[1];
    if (trail < 0x40 || trail > 0xfc || cp932_double[row][trail - 0x40] == 0)
    {
        return 0;
    }
    *c = cp932_double[row][trail - 0x40];
    return 2;
}

int decode_utf8(const unsigned char *s, size_t n, uint32_t *c)
{
    if (s[0] < 0x80)
    {
        *c = s[0];
        return 1;
    }
    int length = s[0] >= 0xc2 && s[0] <= 0xdf   ? 2
                 : (s[0] & 0xf0) == 0xe0        ? 3
                 : s[0] >= 0xf0 && s[0] <= 0xf4 ? 4
                                                : 0;
    if (length == 0)
    {
        return 0;
    }
    uint32_t value = s[0] & (0x7f >> length);
    for (int i = 1; i < length; i++)
    {
        if ((size_t)i >= n)
        {
            return -1;
        }
        if ((s[i] & 0xc0) != 0x80)
        {
            return 0;
        }
        value = (value << 6) | (s[i] & 0x3f);
    }
    static const uint32_t smallest[] = {0, 0, 0x80, 0x800, 0x10000};
    if (value < smallest[length] || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
    {
        return 0;
    }
    *c = value;
    return length;
}

size_t encode_utf8(uint32_t c, unsigned char *out) // c < 0x10000
{
    if (c < 0x80)
    {
        out[0] = c;
        return 1;
    }
    if (c < 0x800)
    {
        out[0] = 0xc0 | (c >> 6);
        out[1] = 0x80 | (c & 0x3f);
        return 2;
    }
    out[0] = 0xe0 | (c >> 12);
    out[1] = 0x80 | ((c >> 6) & 0x3f);
    out[2] = 0x80 | (c & 0x3f);
    return 3;
}

// 0 if CP932 has no such character.
size_t encode_cp932(uint32_t c, unsigned char *out)
{
    if (c > 0xffff)
    {
        return 0;
    }
    auto end = cp932_encode + sizeof(cp932_encode) / sizeof(*cp932_encode);
    auto found = std::lower_bound(cp932_encode, end, c,
                                  [](const auto &entry, uint32_t value) { return entry.unicode < value; });
    if (found == end || found->unicode != c)
    {
        return 0;
    }
    if (found->code < 0x100)
    {
        out[0] = found->code;
        return 1;
    }
    out[0] = found->code >> 8;
    out[1] = found->code & 0xff;
    return 2;
}

} // namespace

extern "C" iconv_t iconv_open(const char *to, const char *from)
{
    if (is_sjis(from) && strcmp(to, "UTF-8") == 0)
    {
        return (iconv_t)TO_UTF8;
    }
    if (strcmp(from, "UTF-8") == 0 && is_sjis(to))
    {
        return (iconv_t)TO_CP932;
    }
    errno = EINVAL;
    return (iconv_t)-1;
}

extern "C" size_t iconv(iconv_t cd, char **in, size_t *in_left, char **out, size_t *out_left)
{
    if (in == NULL || *in == NULL)
    {
        return 0; // neither encoding has a shift state
    }
    while (*in_left > 0)
    {
        const unsigned char *s = (const unsigned char *)*in;
        uint32_t c = 0;
        int used = (uintptr_t)cd == TO_UTF8 ? decode_cp932(s, *in_left, &c) : decode_utf8(s, *in_left, &c);
        if (used <= 0)
        {
            errno = used == 0 ? EILSEQ : EINVAL;
            return (size_t)-1;
        }
        unsigned char bytes[4];
        size_t length = (uintptr_t)cd == TO_UTF8 ? encode_utf8(c, bytes) : encode_cp932(c, bytes);
        if (length == 0)
        {
            errno = EILSEQ;
            return (size_t)-1;
        }
        if (length > *out_left)
        {
            errno = E2BIG;
            return (size_t)-1;
        }
        memcpy(*out, bytes, length);
        *out += length;
        *out_left -= length;
        *in += used;
        *in_left -= used;
    }
    return 0;
}

extern "C" int iconv_close(iconv_t cd)
{
    return 0;
}

#ifdef __SWITCH__
// ---------------------------------------------------------------------------
// The single-instance lock (win32_thread.cpp, CreateMutexA). Only one
// program runs at a time here, so it always succeeds.

extern "C" int flock(int fd, int operation)
{
    return 0;
}
#endif

// ---------------------------------------------------------------------------
// th16.exe is 32-bit x86 code, where MSVC's float math functions call the
// double ones and round the result (corecrt_math.h). newlib's float
// functions differ in the last bit often enough to matter for replays, so
// the linker sends every call here (-Wl,--wrap).

extern "C" {
float __wrap_sinf(float x)
{
    return (float)sin((double)x);
}
float __wrap_cosf(float x)
{
    return (float)cos((double)x);
}
float __wrap_tanf(float x)
{
    return (float)tan((double)x);
}
float __wrap_acosf(float x)
{
    return (float)acos((double)x);
}
float __wrap_atanf(float x)
{
    return (float)atan((double)x);
}
float __wrap_atan2f(float y, float x)
{
    return (float)atan2((double)y, (double)x);
}
float __wrap_powf(float x, float y)
{
    return (float)pow((double)x, (double)y);
}
}
