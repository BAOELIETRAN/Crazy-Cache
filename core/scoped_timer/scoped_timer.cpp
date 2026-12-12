#include "scoped_timer.h"

scoped_timer::scoped_timer(latency_histogram& histogram)
    : m_start{std::chrono::steady_clock::now()}, m_cur_histogram_ptr{&histogram}{}

scoped_timer::~scoped_timer(){
    m_end = std::chrono::steady_clock::now();
    auto elapsed_time = std::chrono::duration_cast<std::chrono::nanoseconds>(m_end - m_start).count();
    m_cur_histogram_ptr->record_time(static_cast<std::size_t>(elapsed_time));
}