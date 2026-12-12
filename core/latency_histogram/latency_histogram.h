#ifndef LATENCY_HISTOGRAM_H
#define LATENCY_HISTOGRAM_H

#include <vector>
#include <bit>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <limits>

// unit is nanosecond
class latency_histogram{
    private:
        std::size_t m_max_time{};
        std::size_t m_num_samples{};
        std::size_t m_num_buckets{};
        std::vector<std::size_t> m_buckets_list{};
        // minimum time recorded
        std::size_t m_min_sample{};
        // maximum time recorded
        std::size_t m_max_sample{};

        // largest max_time accepted: 2^33 units * 2^30 ns = 2^63 ns still fits in 64 bits.
        static constexpr std::size_t max_time_limit = std::size_t{1} << 33;
        // validate max_time and convert it to nanoseconds
        static std::size_t max_time_to_ns(std::size_t max_time);
        // default max time -- default min time is 1ns.
        static constexpr std::size_t default_max_ns = 1 << 30;
        // number of sub buckets a big enough window has.
        static constexpr std::size_t num_sub_buckets = 32;
        // windows start from this time can be divided into num_sub_buckets sub buckets.
        static constexpr std::size_t min_divisible_time = 32;
        static_assert(min_divisible_time >= num_sub_buckets, "sub-bucket width can be 0");
    public:
        // default constructor: max time = 2^30 ns (~1.07 s)
        latency_histogram();
        // parameterized constructor
        // max_time is in units of 2^30 ns (~1.07 s, so roughly seconds), rounded up to a
        // power of two: 1 -> ~1.07 s, 2 -> ~2.15 s, 3 -> 4 -> ~4.29 s.
        // max_time must be between 1 and 2^33.
        latency_histogram(std::size_t max_time);
        // copy constructor
        latency_histogram(const latency_histogram& neigh_histogram) = delete;
        // move constructor
        latency_histogram(latency_histogram&& neigh_histogram) = default;
        // copy assignment
        latency_histogram& operator=(const latency_histogram& neigh_histogram) = delete;
        // move assignment
        latency_histogram& operator=(latency_histogram&& neigh_histogram) = default;

        // helper methods
        // get min and max sample
        [[nodiscard]] std::size_t get_min_sample() const;
        [[nodiscard]] std::size_t get_max_sample() const;
        // put the run time inside a bucket -- runtime in nanosecond
        void record_time(std::size_t run_time);
        // return p percentile
        [[nodiscard]] std::size_t percentile(double perc) const;
        // return the total number of elements in the histogram
        [[nodiscard]] std::size_t count_num_samples() const;
        // return the bucket index of a run time
        [[nodiscard]] std::size_t bucket_index(std::size_t run_time) const;
        // return the time range that the current bucket represents
        [[nodiscard]] std::size_t bucket_lowerbound(std::size_t bucket_id) const;
        // zero out the data for future use 
        void reset();
};

#endif