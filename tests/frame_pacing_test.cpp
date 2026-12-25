#include <cmath>
#include <cstdio>
#include "frame_pacing.h"

static bool near(double a, double b) { return std::fabs(a-b) < 1e-8; }
int main()
{
    const double dt = 1.0/60.0;
    double d = port_next_frame_deadline(0.0, 100.0);
    if (!near(d, 100.0+dt)) return 1;
    d = port_next_frame_deadline(d, 100.0+dt+0.003);
    if (!near(d, 100.0+2*dt)) return 2;
    // A frame more than a period late should be allowed immediately,
    // not delayed by another full frame.
    d = port_next_frame_deadline(d, 100.2);
    if (!near(d, 100.2)) return 3;
    d = port_next_frame_deadline(d, 100.201);
    if (!near(d, 100.2+dt)) return 4;
    // No accumulation of debt that would create catch-up bursts.
    double previous = 200.0;
    for (int i = 0; i < 1000; ++i)
    {
        double now = previous + (i % 11 == 0 ? 0.1 : 0.004);
        double next = port_next_frame_deadline(previous, now);
        if (next < now - 1e-8 || next > now + dt + 1e-8) return 5;
        previous = next;
    }
    std::puts("frame pacing checks passed");
    return 0;
}
