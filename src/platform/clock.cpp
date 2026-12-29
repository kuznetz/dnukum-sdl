#include "platform/clock.hpp"

#include "data/tables.hpp"

namespace duke::platform {

Clock::Clock()
    : last_(std::chrono::steady_clock::now())
{
}

void Clock::reset()
{
    last_ = std::chrono::steady_clock::now();
    frac_ticks_ = 0.0;
}

uint64_t Clock::consume_ticks()
{
    const auto now = std::chrono::steady_clock::now();
    const double elapsed_s = std::chrono::duration<double>(now - last_).count();
    last_ = now;

    const double ticks = elapsed_s * duke::data::kTickHz + frac_ticks_;
    const uint64_t whole = ticks > 0.0 ? static_cast<uint64_t>(ticks) : 0;
    frac_ticks_ = ticks - static_cast<double>(whole);
    if (frac_ticks_ < 0.0) {
        frac_ticks_ = 0.0;
    }
    return whole;
}

int Clock::ms_until_ticks(uint64_t have, uint64_t need)
{
    if (have >= need) {
        return 0;
    }
    const double s = static_cast<double>(need - have) / duke::data::kTickHz;
    const double ms = s * 1000.0;
    int out = static_cast<int>(ms);
    if (static_cast<double>(out) < ms) {
        ++out; // ceil: do not wake up earlier than needed
    }
    if (out < 1) {
        out = 1;
    }
    return out;
}

double Clock::tick_seconds()
{
    return 1.0 / duke::data::kTickHz;
}

} // namespace duke::platform
