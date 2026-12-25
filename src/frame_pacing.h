// 60 Hz fallback limiter: a late frame never adds a full-period sleep, and
// no backlog causes a succession of extra game ticks. Units are seconds.
#pragma once

static inline double port_next_frame_deadline(double previous, double now)
{
    const double period = 1.0 / 60.0;
    if (previous == 0.0)
    {
        previous = now;
    }
    else if (now - previous > period)
    {
        previous = now - period;
    }
    return previous + period;
}
