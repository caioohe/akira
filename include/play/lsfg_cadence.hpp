#pragma once
#include <chrono>

namespace akira::play {

// Decoder and repaint callbacks race for the renderer's frame ring. Only
// the decoder callback can schedule a followup for a newly generated frame.
constexpr bool consumeDecode(bool lsfg, bool repaint)
{
    return !lsfg || !repaint;
}

// The stream is requested at 30 Hz. Do not interpolate over a likely
// missing sample, a burst shorter than one display tick, or a lost original.
constexpr bool useMidpoint(bool originalOutstanding, bool reset, std::chrono::steady_clock::duration gap)
{
    using namespace std::chrono_literals;
    return !originalOutstanding && !reset && gap >= 16667us && gap < 50ms;
}

}
