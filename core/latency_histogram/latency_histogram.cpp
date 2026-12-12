#include "latency_histogram.h"

// Check max_time and convert it to nanoseconds. This runs first, before anything
// else uses max_time, so a bad value throws before it can overflow.
std::size_t latency_histogram::max_time_to_ns(std::size_t max_time){
    if (max_time == 0) throw std::invalid_argument("max_time must be at least 1");
    // bit_ceil(max_time) * 2^30 must fit in 64 bits: bit_ceil(max_time) <= 2^33.
    if (max_time > max_time_limit) throw std::invalid_argument("max_time too large");
    return std::bit_ceil(max_time) * default_max_ns;
}

// last bucket: [max_time, ...)
latency_histogram::latency_histogram(std::size_t max_time)
    : m_max_time{max_time_to_ns(max_time)}, m_num_samples{0}, m_num_buckets{[&](){
        // m_max_time is declared (so initialized) before m_num_buckets: safe to use here.
        std::size_t max_time_bits = std::bit_width(m_max_time);
        std::size_t min_time_bits = std::bit_width(min_divisible_time);
        std::size_t num_small_buckets = min_time_bits - 1;
        std::size_t num_big_buckets = ((max_time_bits - 1) - (min_time_bits - 1));
        return num_big_buckets * num_sub_buckets + num_small_buckets + 1;
    }()}, m_min_sample{std::numeric_limits<std::size_t>::max()}, m_max_sample{0}{
        m_buckets_list.resize(m_num_buckets);
    }

// last bucket: [max_time, ...)
latency_histogram::latency_histogram() : latency_histogram(1){}

std::size_t latency_histogram::bucket_index(std::size_t run_time) const{
    if (run_time == 0) return 0;
    if (run_time >= m_max_time) return m_buckets_list.size() - 1;
    std::size_t cur_exp = std::bit_width(run_time) - 1;
    if (run_time >= min_divisible_time){
        std::size_t doubling_start = static_cast<std::size_t>(1) << cur_exp;
        std::size_t doubling_end = static_cast<std::size_t>(1) << (cur_exp + 1);
        std::size_t doubling_sub_bucket_width = (doubling_end - doubling_start) / num_sub_buckets;
        std::size_t matched_sub_bucket = (run_time - doubling_start) / doubling_sub_bucket_width;
        // add the prefix
        std::size_t prefix = std::bit_width(min_divisible_time) - 1 + num_sub_buckets * ((cur_exp) - (std::bit_width(min_divisible_time) - 1));
        return matched_sub_bucket + prefix;
    }
    return cur_exp;
}

void latency_histogram::record_time(std::size_t run_time){
    m_min_sample = std::min(m_min_sample, run_time);
    m_max_sample = std::max(m_max_sample, run_time);
    if (run_time >= m_max_time) m_buckets_list.back() ++;
    else if (run_time == 0) m_buckets_list.front() ++;
    else if (run_time < min_divisible_time) m_buckets_list[std::bit_width(run_time) - 1] ++;
    else{
        std::size_t bucket_id = bucket_index(run_time);
        m_buckets_list[bucket_id] ++;
    }
    m_num_samples ++;
}

std::size_t latency_histogram::count_num_samples() const{ return m_num_samples; }

std::size_t latency_histogram::bucket_lowerbound(std::size_t bucket_id) const{
    if (bucket_id == m_buckets_list.size() - 1) return m_max_time;
    std::size_t num_init_buckets = std::bit_width(min_divisible_time) - 1;
    if (bucket_id == 0) return 0;
    if (bucket_id < num_init_buckets) return 1 << bucket_id;
    std::size_t doubling_id = (bucket_id - num_init_buckets) / num_sub_buckets + num_init_buckets;
    std::size_t sub_bucket = (bucket_id - num_init_buckets) % num_sub_buckets;
    return (static_cast<std::size_t>(1) << doubling_id) + sub_bucket * ((static_cast<std::size_t>(1) << doubling_id) / num_sub_buckets);
}

std::size_t latency_histogram::percentile(double perc) const{
    if (m_num_samples == 0){
        throw std::logic_error("no data available");
    }
    if (perc <= 0 || perc > 100){
        throw std::invalid_argument("invalid percentile");
    } 
    if (perc == 100) return m_max_sample;
    std::size_t max_sample_size = std::ceil((m_num_samples * perc) / 100);
    std::size_t cur_num_sample = 0;
    std::size_t bucket_id = 0;
    while (bucket_id < m_buckets_list.size()){
        cur_num_sample += m_buckets_list[bucket_id];
        if (cur_num_sample >= max_sample_size) break;
        bucket_id ++;
    }
    // find what range does this bucket present
    return bucket_lowerbound(bucket_id);
}

void latency_histogram::reset(){
    m_num_samples = 0;
    std::fill(m_buckets_list.begin(), m_buckets_list.end(), 0);
    m_max_sample = 0;
    m_min_sample = std::numeric_limits<std::size_t>::max();
}

std::size_t latency_histogram::get_min_sample() const{
    if (m_num_samples == 0){
        throw std::logic_error("no data available");
    }
    return m_min_sample;
}

std::size_t latency_histogram::get_max_sample() const{
    if (m_num_samples == 0){
        throw std::logic_error("no data available");
    }
    return m_max_sample;    
}