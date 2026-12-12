#include "latency_histogram.h"
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <type_traits>
#include <vector>

namespace {

// Exact nearest-rank percentile of a sorted vector: the same rule percentile() uses.
std::size_t exact_percentile(const std::vector<std::size_t>& sorted, double p) {
    auto rank = static_cast<std::size_t>(std::ceil(sorted.size() * p / 100.0));
    return sorted[rank - 1];
}

// Index of the last normal bucket (the one just below the overflow bucket).
std::size_t last_normal_bucket(const latency_histogram& h) {
    return h.bucket_index(default_max_ns - 1);
}

} // namespace

// ---------- Construction and ownership ----------

TEST(LatencyHistogram, StartsEmpty) {
    latency_histogram h{};
    EXPECT_EQ(h.count_num_samples(), 0u);
    EXPECT_THROW((void)h.percentile(50), std::logic_error);
    EXPECT_THROW((void)h.get_min_sample(), std::logic_error);
    EXPECT_THROW((void)h.get_max_sample(), std::logic_error);
}

TEST(LatencyHistogram, ZeroMaxTimeIsRejected) {
    EXPECT_THROW(latency_histogram{0}, std::invalid_argument);
}

TEST(LatencyHistogram, MaxTimeLimit) {
    constexpr std::size_t limit = std::size_t{1} << 33;  // 2^33 * 2^30 ns = 2^63 ns
    EXPECT_NO_THROW(latency_histogram{limit});
    EXPECT_THROW(latency_histogram{limit + 1}, std::invalid_argument);
    EXPECT_THROW(latency_histogram{SIZE_MAX}, std::invalid_argument);
}

TEST(LatencyHistogram, NonPowerOfTwoMaxTimeDoesNotOverflowBuckets) {
    // 3 is rounded up to 4, so a value of 3 * 2^30 ns must still land in a normal bucket.
    latency_histogram h{3};
    std::size_t big = 3 * default_max_ns;
    h.record_time(big);
    EXPECT_EQ(h.count_num_samples(), 1u);
    EXPECT_LE(h.percentile(100), big);
}

TEST(LatencyHistogram, IsMoveOnly) {
    static_assert(!std::is_copy_constructible_v<latency_histogram>);
    static_assert(!std::is_copy_assignable_v<latency_histogram>);
    static_assert(std::is_move_constructible_v<latency_histogram>);
    static_assert(std::is_move_assignable_v<latency_histogram>);

    latency_histogram a{};
    a.record_time(1000);
    latency_histogram b{std::move(a)};
    EXPECT_EQ(b.count_num_samples(), 1u);
    EXPECT_EQ(b.percentile(50), 992u);
}

// ---------- Bucket layout: value -> index ----------

TEST(LatencyHistogram, BucketIndexSmallValues) {
    latency_histogram h{};
    // Values below 32 use one bucket per power of two: [1,2) [2,4) [4,8) [8,16) [16,32).
    EXPECT_EQ(h.bucket_index(0), 0u);  // 0 shares the first bucket, like record_time does
    EXPECT_EQ(h.bucket_index(1), 0u);
    EXPECT_EQ(h.bucket_index(2), 1u);
    EXPECT_EQ(h.bucket_index(7), 2u);
    EXPECT_EQ(h.bucket_index(10), 3u);
    EXPECT_EQ(h.bucket_index(31), 4u);
}

TEST(LatencyHistogram, BucketIndexSubBuckets) {
    latency_histogram h{};
    EXPECT_EQ(h.bucket_index(32), 5u);   // first sub-bucket of [32, 64), width 1
    EXPECT_EQ(h.bucket_index(33), 6u);
    EXPECT_EQ(h.bucket_index(63), 36u);  // last sub-bucket of [32, 64)
    EXPECT_EQ(h.bucket_index(64), 37u);  // first sub-bucket of [64, 128), width 2
    EXPECT_EQ(h.bucket_index(65), 37u);  // same bucket as 64
    EXPECT_EQ(h.bucket_index(1000), 163u);
}

TEST(LatencyHistogram, BucketIndexOverflow) {
    latency_histogram h{};
    std::size_t overflow = last_normal_bucket(h) + 1;
    EXPECT_EQ(h.bucket_index(default_max_ns), overflow);
    EXPECT_EQ(h.bucket_index(5 * default_max_ns), overflow);
}

// ---------- Bucket layout: index -> value ----------

TEST(LatencyHistogram, BucketLowerBoundKnownValues) {
    latency_histogram h{};
    EXPECT_EQ(h.bucket_lowerbound(0), 0u);  // bucket 0 is [0, 2)
    EXPECT_EQ(h.bucket_lowerbound(3), 8u);
    EXPECT_EQ(h.bucket_lowerbound(4), 16u);
    EXPECT_EQ(h.bucket_lowerbound(5), 32u);
    EXPECT_EQ(h.bucket_lowerbound(37), 64u);
    EXPECT_EQ(h.bucket_lowerbound(163), 992u);
}

TEST(LatencyHistogram, IndexAndLowerBoundRoundTrip) {
    latency_histogram h{};
    for (std::size_t i = 0; i <= last_normal_bucket(h); ++i) {
        ASSERT_EQ(h.bucket_index(h.bucket_lowerbound(i)), i) << "bucket " << i;
    }
}

TEST(LatencyHistogram, LowerBoundsStrictlyIncrease) {
    latency_histogram h{};
    for (std::size_t i = 1; i <= last_normal_bucket(h) + 1; ++i) {
        ASSERT_LT(h.bucket_lowerbound(i - 1), h.bucket_lowerbound(i)) << "bucket " << i;
    }
}

TEST(LatencyHistogram, EveryValueFallsInsideItsBucket) {
    latency_histogram h{};
    std::mt19937_64 rng{1};
    std::uniform_int_distribution<std::size_t> dist{1, default_max_ns - 1};
    for (int n = 0; n < 100'000; ++n) {
        std::size_t v = dist(rng);
        std::size_t i = h.bucket_index(v);
        ASSERT_LE(h.bucket_lowerbound(i), v) << "value " << v;
        ASSERT_GT(h.bucket_lowerbound(i + 1), v) << "value " << v;
    }
}

// ---------- Recording and percentiles ----------

TEST(LatencyHistogram, CountsEverySample) {
    latency_histogram h{};
    h.record_time(0);
    h.record_time(7);
    h.record_time(35);
    h.record_time(5 * default_max_ns);
    EXPECT_EQ(h.count_num_samples(), 4u);
}

TEST(LatencyHistogram, RejectsInvalidPercentiles) {
    latency_histogram h{};
    h.record_time(1000);
    EXPECT_THROW((void)h.percentile(0), std::invalid_argument);
    EXPECT_THROW((void)h.percentile(-1), std::invalid_argument);
    EXPECT_THROW((void)h.percentile(100.5), std::invalid_argument);
}

TEST(LatencyHistogram, SingleSampleGivesItsBucketBelowP100) {
    latency_histogram h{};
    h.record_time(1000);  // bucket [992, 1008)
    EXPECT_EQ(h.percentile(0.1), 992u);
    EXPECT_EQ(h.percentile(50), 992u);
    EXPECT_EQ(h.percentile(99.9), 992u);
    EXPECT_EQ(h.percentile(100), 1000u);  // p100 is the exact maximum
}

TEST(LatencyHistogram, NearestRankRoundsUp) {
    // 32..41 are each in their own 1 ns-wide bucket, so answers are exact.
    latency_histogram h{};
    for (std::size_t v = 32; v <= 41; ++v) h.record_time(v);
    EXPECT_EQ(h.percentile(5), 32u);    // rank ceil(0.5) = 1
    EXPECT_EQ(h.percentile(10), 32u);   // rank 1
    EXPECT_EQ(h.percentile(50), 36u);   // rank 5
    EXPECT_EQ(h.percentile(90), 40u);   // rank 9
    EXPECT_EQ(h.percentile(95), 41u);   // rank ceil(9.5) = 10, not 9
    EXPECT_EQ(h.percentile(100), 41u);
}

TEST(LatencyHistogram, OverflowSamplesReportTheMaximum) {
    latency_histogram h{};
    h.record_time(1000);
    h.record_time(5 * default_max_ns);
    EXPECT_EQ(h.percentile(50), 992u);
    EXPECT_EQ(h.percentile(100), 5 * default_max_ns);  // the real slowest sample
}

TEST(LatencyHistogram, TracksMinAndMax) {
    latency_histogram h{};
    h.record_time(1000);
    h.record_time(35);
    h.record_time(5 * default_max_ns);
    h.record_time(7);
    EXPECT_EQ(h.get_min_sample(), 7u);
    EXPECT_EQ(h.get_max_sample(), 5 * default_max_ns);
}

// ---------- Reset ----------

TEST(LatencyHistogram, ResetForgetsOldSamples) {
    latency_histogram h{};
    h.record_time(7);
    h.record_time(50'000);
    EXPECT_EQ(h.count_num_samples(), 2u);

    h.reset();
    EXPECT_EQ(h.count_num_samples(), 0u);
    EXPECT_THROW((void)h.percentile(50), std::logic_error);

    // After a reset, only new samples count: including min, max and p100.
    h.record_time(1000);
    EXPECT_EQ(h.count_num_samples(), 1u);
    EXPECT_EQ(h.get_min_sample(), 1000u);
    EXPECT_EQ(h.get_max_sample(), 1000u);
    EXPECT_EQ(h.percentile(100), 1000u);
}

// ---------- The Step 1.2 check: match exact percentiles within one bucket ----------

namespace {

void expect_matches_sorted_samples(std::vector<std::size_t> samples) {
    latency_histogram h{};
    for (std::size_t v : samples) h.record_time(v);
    std::sort(samples.begin(), samples.end());

    for (double p : {50.0, 90.0, 99.0, 99.9}) {
        std::size_t exact = exact_percentile(samples, p);
        std::size_t reported = h.percentile(p);
        // The histogram reports the lower bound of the bucket holding the exact answer.
        EXPECT_EQ(reported, h.bucket_lowerbound(h.bucket_index(exact)))
            << "p" << p << ": exact " << exact << ", reported " << reported;
        // With 32 sub-buckets, a lower bound is at most 1/32 (~3%) below the true value.
        EXPECT_LE(exact - reported, exact / 32) << "p" << p;
    }
}

} // namespace

TEST(LatencyHistogram, MatchesExactPercentilesUniform) {
    std::mt19937_64 rng{42};
    std::uniform_int_distribution<std::size_t> dist{32, 1'000'000};
    std::vector<std::size_t> samples(1'000'000);
    for (auto& v : samples) v = dist(rng);
    expect_matches_sorted_samples(std::move(samples));
}

TEST(LatencyHistogram, MatchesExactPercentilesHeavyTail) {
    // Mostly around 1 us, with a long slow tail: shaped like real latencies.
    std::mt19937_64 rng{42};
    std::lognormal_distribution<double> dist{7.0, 1.5};
    std::vector<std::size_t> samples(1'000'000);
    for (auto& v : samples) v = std::max<std::size_t>(32, static_cast<std::size_t>(dist(rng)));
    expect_matches_sorted_samples(std::move(samples));
}
