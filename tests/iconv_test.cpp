// The Switch build's iconv (src/switch_libc.cpp) against glibc's CP932:
// every code point of the BMP encoded, every byte and byte pair decoded.
#include <errno.h>
#include <iconv.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

extern "C" iconv_t switch_iconv_open(const char *to, const char *from);
extern "C" size_t switch_iconv(iconv_t cd, char **in, size_t *in_left, char **out, size_t *out_left);

typedef size_t (*Converter)(iconv_t, char **, size_t *, char **, size_t *);

// The output for `input`, or "!" if it does not convert completely.
static std::string convert(Converter f, iconv_t cd, const std::string &input)
{
    f(cd, NULL, NULL, NULL, NULL);
    char out[16];
    char *in = (char *)input.data();
    char *dst = out;
    size_t in_left = input.size();
    size_t out_left = sizeof(out);
    if (f(cd, &in, &in_left, &dst, &out_left) == (size_t)-1 || in_left != 0)
    {
        return "!";
    }
    return std::string(out, dst - out);
}

static std::string utf8(uint32_t c)
{
    std::string s;
    if (c < 0x80)
    {
        s += (char)c;
    }
    else if (c < 0x800)
    {
        s += (char)(0xc0 | c >> 6);
        s += (char)(0x80 | (c & 0x3f));
    }
    else
    {
        s += (char)(0xe0 | c >> 12);
        s += (char)(0x80 | (c >> 6 & 0x3f));
        s += (char)(0x80 | (c & 0x3f));
    }
    return s;
}

int main()
{
    iconv_t decode = iconv_open("UTF-8", "CP932");
    iconv_t encode = iconv_open("CP932", "UTF-8");
    iconv_t mine_decode = switch_iconv_open("UTF-8", "CP932");
    iconv_t mine_encode = switch_iconv_open("CP932", "UTF-8");
    if (decode == (iconv_t)-1 || encode == (iconv_t)-1 || mine_decode == (iconv_t)-1 ||
        mine_encode == (iconv_t)-1)
    {
        fprintf(stderr, "iconv_open failed\n");
        return 1;
    }
    int failures = 0;
    int checked = 0;
    int mapped = 0;
    for (uint32_t c = 0; c < 0x10000; c++)
    {
        if (c >= 0xd800 && c <= 0xdfff)
        {
            continue;
        }
        std::string theirs = convert(iconv, encode, utf8(c));
        std::string mine = convert(switch_iconv, mine_encode, utf8(c));
        checked++;
        mapped += mine != "!";
        if (theirs != mine && failures++ < 20)
        {
            fprintf(stderr, "encode U+%04X: glibc %zu bytes, ours %zu\n", c, theirs.size(), mine.size());
        }
    }
    int decoded = 0;
    for (uint32_t pair = 0; pair < 0x10000; pair++)
    {
        std::string input;
        if (pair < 0x100)
        {
            input += (char)pair;
        }
        else
        {
            uint8_t lead = pair >> 8;
            if (!((lead >= 0x81 && lead <= 0x9f) || (lead >= 0xe0 && lead <= 0xfc)))
            {
                continue;
            }
            input += (char)lead;
            input += (char)(pair & 0xff);
        }
        std::string theirs = convert(iconv, decode, input);
        std::string mine = convert(switch_iconv, mine_decode, input);
        checked++;
        decoded += mine != "!";
        if (theirs != mine && failures++ < 40)
        {
            fprintf(stderr, "decode %04X: glibc %zu bytes, ours %zu\n", pair, theirs.size(), mine.size());
        }
    }
    // E2BIG when the output is full, EINVAL for a cut-off character.
    char out[1];
    char *dst = out;
    size_t out_left = sizeof(out);
    char text[] = "\x93\x8c\x93";
    char *in = text;
    size_t in_left = 3;
    bool e2big = switch_iconv(mine_decode, &in, &in_left, &dst, &out_left) == (size_t)-1 && errno == E2BIG;
    char big[16];
    dst = big;
    out_left = sizeof(big);
    bool einval = switch_iconv(mine_decode, &in, &in_left, &dst, &out_left) == (size_t)-1 && errno == EINVAL &&
                  in_left == 1 && dst - big == 3;
    failures += !e2big + !einval;
    printf("%d conversions checked (%d code points encode, %d sequences decode), %d differences\n", checked,
           mapped, decoded, failures);
    return failures != 0;
}
