// The Switch build's port_sincos and port_sincosmul2 (double sin/cos with a
// check near float rounding ties) against x87 fsincos, which th16.exe uses.
// Runs a sample by default; --all checks every float angle in [-2 pi, 2 pi].
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "port_fpu.h"

static void x87(float angle, long double *s, long double *c)
{
    __asm__("fsincos" : "=t"(*c), "=u"(*s) : "0"((long double)angle));
}

static uint32_t bits(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

static float from_bits(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}

static long g_checked;
static long g_failures;

static void check_angle(float angle)
{
    long double s, c;
    x87(angle, &s, &c);
    float sine, cosine;
    port_sincos(angle, &sine, &cosine);
    g_checked++;
    if (bits(sine) != bits((float)s) || bits(cosine) != bits((float)c))
    {
        if (g_failures++ < 10)
        {
            fprintf(stderr, "sincos(%.9g): %.9g %.9g, x87 %.9g %.9g\n", angle, sine, cosine, (float)s, (float)c);
        }
    }
}

int main(int argc, char **argv)
{
    const float limit = 6.2831855f;
    bool all = argc > 1 && strcmp(argv[1], "--all") == 0;
    uint32_t step = all ? 1 : 997;
    for (uint32_t u = 0; u <= bits(limit); u += step)
    {
        check_angle(from_bits(u));
        check_angle(-from_bits(u));
    }
    // Around the multiples of pi/2, where the results are near 0 or 1.
    for (int k = 1; k <= 4; k++)
    {
        uint32_t centre = bits((float)(k * M_PI / 2));
        for (int d = -5000; d <= 5000; d++)
        {
            check_angle(from_bits(centre + d));
            check_angle(-from_bits(centre + d));
        }
    }
    // The multiplying form, with random radii.
    uint64_t state = 0x9e3779b97f4a7c15ull;
    auto next = [&state](float lo, float hi) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return lo + (hi - lo) * (float)((double)(state >> 32) / 4294967296.0);
    };
    for (long i = 0; i < (all ? 20000000 : 1000000); i++)
    {
        float angle = next(-limit, limit);
        float rx = next(-600.0f, 600.0f);
        float ry = i % 2 ? rx : next(-600.0f, 600.0f);
        long double s, c;
        x87(angle, &s, &c);
        float x, y;
        port_sincosmul2(&x, &y, angle, rx, ry);
        g_checked++;
        if (bits(x) != bits((float)(c * (long double)rx)) || bits(y) != bits((float)(s * (long double)ry)))
        {
            if (g_failures++ < 20)
            {
                fprintf(stderr, "sincosmul2(%.9g, %.9g, %.9g) differs\n", angle, rx, ry);
            }
        }
    }
    printf("%ld checked, %ld differences\n", g_checked, g_failures);
    return g_failures != 0;
}
