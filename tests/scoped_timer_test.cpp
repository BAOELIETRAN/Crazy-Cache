#include "scoped_timer.h"
#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <stdexcept>
#include <thread>
#include <type_traits>

using namespace std::chrono_literals;

namespace {

constexpr std::size_t ns(std::chrono::nanoseconds d) {
    return static_cast<std::size_t>(d.count());
}

// A histogram value is a bucket lower bound: at most 1/32 below the real time.
constexpr std::size_t lowest_reported(std::chrono::nanoseconds d) {
    return ns(d) - ns(d) / 32;
}

} // namespace

// ---------- Compile-time properties ----------

TEST(ScopedTimer, CannotBeCopiedOrMoved) {
    // Copying or moving would make two timers record the same measurement.
    static_assert(!std::is_copy_constructible_v<scoped_timer>);
    static_assert(!std::is_copy_assignable_v<scoped_timer>);
    static_assert(!std::is_move_constructible_v<scoped_timer>);
    static_assert(!std::is_move_assignable_v<scoped_timer>);
}

TEST(ScopedTimer, NeedsAHistogram) {
    static_assert(!std::is_default_constructible_v<scoped_timer>);
    static_assert(std::is_constructible_v<scoped_timer, latency_histogram&>);
    // explicit: a histogram must not silently convert into a timer.
    static_assert(!std::is_convertible_v<latency_histogram&, scoped_timer>);
    // the destructor must not throw (it runs during exception unwinding too).
    static_assert(std::is_nothrow_destructible_v<scoped_timer>);
}

// ---------- Recording ----------

TEST(ScopedTimer, RecordsOneSamplePerScope) {
    latency_histogram h{};
    {
        scoped_timer t{h};
        EXPECT_EQ(h.count_num_samples(), 0u);  // nothing recorded while still running
    }
    EXPECT_EQ(h.count_num_samples(), 1u);
}

TEST(ScopedTimer, EachTimerAddsItsOwnSample) {
    latency_histogram h{};
    for (int i = 0; i < 100; ++i) {
        scoped_timer t{h};
    }
    EXPECT_EQ(h.count_num_samples(), 100u);
}

TEST(ScopedTimer, MeasuresInNanoseconds) {
    // 10 ms is 10,000,000 ns. If the timer recorded microseconds or milliseconds,
    // the value would be 1000x or 1,000,000x too small.
    latency_histogram h{};
    {
        scoped_timer t{h};
        std::this_thread::sleep_for(10ms);
    }
    std::size_t recorded = h.percentile(100);
    EXPECT_GE(recorded, lowest_reported(10ms));
    // sleep_for can oversleep, especially under sanitizers; this only rules out nonsense.
    EXPECT_LT(recorded, ns(500ms));
}

TEST(ScopedTimer, EmptyScopeIsShort) {
    latency_histogram h{};
    {
        scoped_timer t{h};
    }
    EXPECT_LT(h.percentile(100), ns(1ms));
}

TEST(ScopedTimer, NestedTimersMeasureTheirOwnScopes) {
    latency_histogram outer_h{};
    latency_histogram inner_h{};
    {
        scoped_timer outer{outer_h};
        std::this_thread::sleep_for(5ms);
        {
            scoped_timer inner{inner_h};
            std::this_thread::sleep_for(5ms);
        }
    }
    ASSERT_EQ(outer_h.count_num_samples(), 1u);
    ASSERT_EQ(inner_h.count_num_samples(), 1u);
    EXPECT_GE(inner_h.percentile(100), lowest_reported(5ms));
    EXPECT_GE(outer_h.percentile(100), lowest_reported(10ms));
    EXPECT_GT(outer_h.percentile(100), inner_h.percentile(100));
}

// ---------- Leaving a scope early still records (the point of RAII) ----------

TEST(ScopedTimer, RecordsOnEarlyReturn) {
    latency_histogram h{};
    auto work = [&h](bool stop_early) {
        scoped_timer t{h};
        if (stop_early) return;
        std::this_thread::sleep_for(1ms);
    };
    work(true);
    work(false);
    EXPECT_EQ(h.count_num_samples(), 2u);
}

TEST(ScopedTimer, RecordsWhenAnExceptionIsThrown) {
    latency_histogram h{};
    try {
        scoped_timer t{h};
        std::this_thread::sleep_for(1ms);
        throw std::runtime_error("fail inside the timed scope");
    } catch (const std::runtime_error&) {
        // the timer was destroyed during unwinding, before we got here
    }
    ASSERT_EQ(h.count_num_samples(), 1u);
    EXPECT_GE(h.percentile(100), lowest_reported(1ms));
}

TEST(ScopedTimer, WorksAfterHistogramReset) {
    latency_histogram h{};
    { scoped_timer t{h}; }
    h.reset();
    { scoped_timer t{h}; }
    EXPECT_EQ(h.count_num_samples(), 1u);
}
