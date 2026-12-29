#pragma once
// ============================================================================
// clock.hpp - the remake clock.
//
// Model (docs/remake-plan.md, 5.3):
//   * PIT tick = 144.226 Hz (divisor 0x2051, see data/tables.hpp);
//   * the game thread does NOT spin a tick loop: it accumulates ticks from
//     monotonic time (analog of ds:0x02FB) and waits until speed + 9 ticks
//     are collected (analog of loc_1f6b1), then resets the counter and
//     executes a frame;
//   * the PC-speaker thread (M3) runs at 144.226 Hz independently.
// ============================================================================

#include <chrono>
#include <cstdint>

namespace duke::platform {

class Clock {
public:
    Clock();

    // Reset the count (not used in the regular loop, for tests/pause).
    void reset();

    // How many whole 144.226 Hz ticks have elapsed since the last call.
    // The fractional part carries over to the next call.
    uint64_t consume_ticks();

    // Milliseconds (rounded up) until need ticks are accumulated,
    // given have ticks already collected; 0 if the frame is already ready.
    static int ms_until_ticks(uint64_t have, uint64_t need);

    // Tick in seconds (1 / 144.226).
    static double tick_seconds();

private:
    std::chrono::steady_clock::time_point last_;
    double frac_ticks_ = 0.0;
};

} // namespace duke::platform
