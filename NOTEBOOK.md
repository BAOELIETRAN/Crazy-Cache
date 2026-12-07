Phase 1:
- Sanitizer:
    - a compiler-provided runtime analysis tool that we can enable through CMake build flags.
    - if we enable it, compiler will add tracking code into our C++ binary during compilation.
    - when we run the program, the sanitizer monitors the run and immediately stops with a detailed stack trace if it catches a bug (e.g. memory leak, data race, deadlock, ...)
- std::print() (C++23) has better performance than std::cout.
- std::expected<T, E> (C++23) is a vocabulary type designed for modern error handling, it can either represent at one time:
    - an expected value of type T on success.
    - an unexpected value of type E on failure.
    - std::expected<T, E> var{};
        - use has_value() to check whether var has value or not.
        - use value() to get the value of var.
        - if we want to return unexpected value, use "return std::unexpected(value of E type)"
- CMake build commands:
    # Release
    cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
    cmake --build build/release -j
    ctest --test-dir build/release --output-on-failure

    # AddressSanitizer + UBSan
    cmake -S . -B build/asan -DCMAKE_BUILD_TYPE=Debug -DSANITIZER=address
    cmake --build build/asan -j
    ctest --test-dir build/asan --output-on-failure

    # ThreadSanitizer
    cmake -S . -B build/tsan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSANITIZER=thread
    cmake --build build/tsan -j
    ctest --test-dir build/tsan --output-on-failure
- constexpr (C++ 11) = allow a function or variable to be evaluated at compile time or runtime.
- consteval (C++ 20):
    - force a function to be evaluated strictly at compile time -- that function is an "immediate" function.
    - every call to the function must produce a compile-time constant.
    - e.g.
        ```
            consteval int square(int n){
                return n * n;
            }
            constexpr int gay = square(10);
        ```
    - parameters of consteval are also need to be known at compile time -- but the function's parameters themselves can not be used as constexpr inside the function body.
    - C++ rule:
        - normal variable can be changed during execution --> C++ treats a normal variable as evaluated at runtime anywhere a constant expression is required.
        - --> that's why we can not use normal variable as a parameter for consteval function.
        - --> need to use const or constexpr variable.
- std::bid_width(x) (C++ 20):
    - calculate the number of bits needed to store value x.
    - x must be of unsigned type.
    - e.g.
        ```
            for (unsigned int x = 0; x < 10; x ++){
                std::print("bit_width({:04b}) = {}\n", x, std::bit_width(x));
            }
        ```
        ```
            bit_width(0000) = 0
            bit_width(0001) = 1
            bit_width(0010) = 2
            bit_width(0011) = 2
            bit_width(0100) = 3
            bit_width(0101) = 3
            bit_width(0110) = 3
            bit_width(0111) = 3
            bit_width(1000) = 4
            bit_width(1001) = 4
        ```
- [[nodiscard]] (C++ 17):
    - tell the compiler to create a warning if the caller ignore the return value of a function.
- std::print/std::println (C++ 23):
    - write formatted text directly to an output stream (stdout).
    - better performance than std::cout.
- HDR histogram:
    - in normal histogram, every bucket has the exact same width --> will explode the memory if we have too many buckets.
    - log buckets solve that by doubling width at every step:
        - bucket 1: 1 --> 2 ms
        - bucket 2: 2 --> 4 ms
        - bucket 3: 4 --> 8 ms
        - ...
    - one flaw of log bucket is that for a range that has big width (e.g. 1000ms --> 2000ms), then 2 wholly different numbers will fall into the same range.
    - hdr histogram keeps the number of slices per log bucket fixed (e.g. 100).
    - --> hdr histogram has more buckets than pure log histogram, but it is still small.
- google benchmark DoNotOptimize:
    - tell compiler not to skip the work we are trying to measure by using optimization.
    - e.g. 
        - we have a function to measure, but we don't use its return value.
        - the compiler will optimize the code by deleting that function, but we are trying to measure that function --> no optimize.
        - we can use std::cout << to print the return value of the function, but we just added several instructions to the program for printing the value.
        - DoNotOptimize() does not create any CPU instruction -- it only stops compiler from deleting our code.
- google benchmark ClobberMemory:
    - force the compiler to perform all pending writes to RAM after each step.
    - e.g.
        ```
            std::vector<int> data(1024);

            // WITHOUT ClobberMemory (Broken)
            for (auto _ : state) {
                data[0] = 42;
                benchmark::DoNotOptimize(data.data());  // Only keeps the pointer alive!
            }
        ```
        - in here, the compiler can see that we write to the same spot of data again and again.
        - if data is read later in the code:
            - --> it will park the write to 42 and then write it back to RAM at the end.
        - if data is not read later in the code:
            - compiler will optimize the code by deleting the write completely --> no more data[0] = 42 and no write to RAM.
- tldr: compiler will always try to optimize the program (e.g. deleting dead code, deleting write operation to memory if it is not neccessary) --> lead to unexpected behavior.
- latency percentile:
    - p50 = median = the time that half of all requests beat.
    - p95 = the time that 95% of all requests beat.
    - p99 = the time that 99% of all requests beat -- the slowest 1% above p99 is the latency tail.
    - use p95 and p99 for user-facing latency because the tail is what users actually feel.