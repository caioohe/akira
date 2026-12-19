#include "play/present_loop.hpp"

#include "log/log.hpp"
#include <utility>

namespace akira::play {

PresentLoop::PresentLoop(Target& target, Pacing pacing)
    : target(target)
    , pacing(pacing)
    , repainter([this](std::stop_token stop) { repaint(stop); })
{
}

PresentLoop::~PresentLoop()
{
    stop();
}

void PresentLoop::stop()
{
    repainter.request_stop();
    wake.notify_all();
    if (repainter.joinable())
        repainter.join();
}

void PresentLoop::frameReady()
{
    std::unique_lock lock(mutex);
    present(PresentTiming::Kind::frame, lock);
}

void PresentLoop::paused(bool paused)
{
    if (held.exchange(paused, std::memory_order_acq_rel) != paused)
        pauseEpoch.fetch_add(1, std::memory_order_acq_rel);
    nudges.fetch_add(1, std::memory_order_acq_rel);
    wake.notify_all();
}

void PresentLoop::serialized(std::function<void()> work)
{
    if (presenting.load(std::memory_order_acquire) == std::this_thread::get_id())
    {
        work();
        return;
    }
    const std::scoped_lock lock(mutex);
    work();
}

auto PresentLoop::totals() const -> PresentTiming::Totals
{
    const std::scoped_lock lock(mutex);
    return timing.totals();
}

void PresentLoop::present(PresentTiming::Kind kind, std::unique_lock<std::mutex>&)
{
    const Clock::time_point ready = Clock::now();
    const auto epoch = pauseEpoch.load(std::memory_order_acquire);
    // A newer decoded frame supersedes the previous interpolation followup,
    // even if the presentation slot is busy.
    if (kind == PresentTiming::Kind::frame)
    {
        followup.reset();
        retryOriginal = false;
    }
    const std::uint32_t wanted = held.load(std::memory_order_acquire) ? pacing.pausedInterval : pacing.liveInterval;
    if (appliedInterval != wanted)
    {
        target.swapInterval(wanted);
        timing.swapInterval(wanted);
        appliedInterval = wanted;
    }
    presenting.store(std::this_thread::get_id(), std::memory_order_release);
    const std::expected<Presented, PresentTiming::Miss> shown = target.present(kind, timing);
    presenting.store(std::thread::id{}, std::memory_order_release);
    if (!shown)
    {
        timing.missed(shown.error());
        // One short retry for a busy slot. Release the lock while waiting,
        // so a new decode or pause can supersede the outstanding original.
        if (kind == PresentTiming::Kind::repaint && std::exchange(retryOriginal, false)
            && shown.error() == PresentTiming::Miss::busy && !held.load()
            && followupEpoch == pauseEpoch.load() && target.needsFollowup())
            followup = Clock::now() + std::chrono::milliseconds(1);
        return;
    }
    timing.presented(kind, PresentTiming::Stamps{ .ready = ready, .submitted = shown->submitted, .presented = shown->presented });
    retryOriginal = false;
    lastPresent = shown->presented;
    followup.reset();
    if (kind == PresentTiming::Kind::frame && target.needsFollowup()
        && !held.load(std::memory_order_acquire)
        && epoch == pauseEpoch.load(std::memory_order_acquire))
    {
        retryOriginal = true;
        followupEpoch = epoch;
        followup = ready + std::chrono::microseconds(16667);
        nudges.fetch_add(1, std::memory_order_release);
        wake.notify_all();
    }
    if (const std::optional<std::string> line = timing.report(shown->presented))
        log::info("{}", *line);
}

void PresentLoop::repaint(std::stop_token stop)
{
    std::unique_lock lock(mutex);
    while (!stop.stop_requested())
    {
        // A quick pause/resume must not show an original queued before the
        // menu opened, even if the repaint thread never observed the pause.
        if (followup && (held.load(std::memory_order_acquire)
                        || followupEpoch != pauseEpoch.load(std::memory_order_acquire)))
            followup.reset();
        if (held.load(std::memory_order_acquire) && lastPresent && followScenes(stop, lock))
            continue;
        const std::uint64_t seen = nudges.load(std::memory_order_acquire);
        if (followup && !held.load(std::memory_order_acquire))
        {
            const auto due = *followup;
            if (Clock::now() >= due)
            {
                followup.reset();
                present(PresentTiming::Kind::repaint, lock);
            }
            else
                wake.wait_until(lock, stop, due, [this, seen] { return nudges.load() != seen; });
            continue;
        }
        static_cast<void>(wake.wait_for(lock, stop, pacing.stallRepaint,
            [this, seen] { return nudges.load(std::memory_order_acquire) != seen; }));
        if (stop.stop_requested())
            return;
        if (!lastPresent || Clock::now() - *lastPresent < pacing.stallRepaint)
            continue;
        present(PresentTiming::Kind::repaint, lock);
    }
}

auto PresentLoop::followScenes(std::stop_token stop, std::unique_lock<std::mutex>& lock) -> bool
{
    lock.unlock();
    const Scene scene = target.awaitScene(pacing.sceneWait);
    lock.lock();
    if (scene == Scene::Absent)
        return false;
    if (scene == Scene::Fresh && !stop.stop_requested() && held.load(std::memory_order_acquire))
        present(PresentTiming::Kind::repaint, lock);
    return true;
}

}
