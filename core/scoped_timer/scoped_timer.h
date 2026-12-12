#ifndef SCOPED_TIMER_H
#define SCOPED_TIMER_H

#include "latency_histogram.h"
#include <chrono>

class scoped_timer{
    private:
        std::chrono::time_point<std::chrono::steady_clock> m_start{};
        std::chrono::time_point<std::chrono::steady_clock> m_end{};
        latency_histogram* m_cur_histogram_ptr{};
    public:
        scoped_timer() = delete;
        [[nodiscard]] explicit scoped_timer(latency_histogram& histogram);
        scoped_timer(const scoped_timer& other_timer) = delete;
        scoped_timer(scoped_timer&& other_timer) = delete;
        scoped_timer& operator=(const scoped_timer& other_timer) = delete;
        scoped_timer& operator=(scoped_timer&& other_timer) = delete;
        ~scoped_timer() noexcept;
};

#endif