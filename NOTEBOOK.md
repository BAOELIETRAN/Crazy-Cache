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
- Todo:
    - Latency histogram = to put time of each request into a bucket.
        1. What unit and type do I use for a time? 
            - store time as an integer with nanoseconds unit.
        2. What is the biggest time the histogram needs to handle?
            - since we are designing low latency system --> 1 second is the max.
            - any time >= 1 sec --> go to the last bucket. 
        3. How much error is acceptable in a reported percentile?
            - within 3% of the actual percentile.
            - report p50 = actual p50 * (100 ± 3)%
        4. How much buckets does that need? And how much memory?
            - let the range be 1ns --> 2^30ns (~1 sec)
            - --> the # of buckets = log2(2^30 / 2^0) + 1 = 31.
            - each bucket will store # of elements, which is std::uint64_t --> 8 byte * 31 = 248 bytes.
            - but as we expect 3% of error --> we need to have sub-buckets inside each bucket --> we need 32 sub-buckets per bucket.
            - --> total number of buckets = 31 * 32 = 992 buckets.
            - --> total size = 992 * 8 = 7.9 KB.
        5. What do I do with very small times (like 0–30 ns)?
            - buckets with small size will not have enough 32 sub-buckets inside it.
            - --> keep each of those buckets as 1 bucket without any sub-bucket.
            - then we will have sub-buckets for bigger buckets (e.g. start from 32ns).
            - --> # of first few special buckets = 5.
            - --> number of buckets after that = (log2(2^30 / 2^5) + 1) * 32 = 832.
            - total size = (832 + 5) * 8 = 6.7KB.
        6. Given a time, how do I find its bucket?
            - use std::bandwidth(time) to know the order of the bucket.
        7. When I ask for p99, which number do I give back?
            - add up the bucket counts from the smallest bucket upward.
            - stop at the first bucket where the running total reaches 99 % of all samples.
            - --> that bucket is the p99.
    - ScopedTimer RAII = timing but with RAII.
- in lambda, we can use () at the end of the lambda to immediately call the lambda function.
    - --> use that to initialize a variable with a lambda function.
- initialization does not happen in order in initializer list of a constructor in C++ --> can not guarantee what is initialized first.
- std::bit_ceil(cur_num) (C++20) = return the smallest int that is a power of 2 that is >= cur_num.
- bit shift operators (a << b or a >> b) are weak in precedence --> put parentheses around them: (a >> b) or (a << b)
- initializer list of the constructor should match the declaration order of member variables in the class.
    - compiler does not care about the order in initializer list.
    - instead, it initializes member variables strictly in the order they are declared inside the class definition.
- move assignment and move constructor must steal the source's object --> can not use const&& as the parameter type.
- rule of 5: if a class defines or delete any one of (destructor, copy assignment, or copy constructor) or any of (move assignment or move constructor), then it will need to declare all 5. 
- ScopedTimer:
    - an object that is used to time the block of code that it lives in.
    - it will start the timer once it is created, and it will stop the timer once it is out of scope (destroyed).
    - then it will record the elapsed time to the histogram we have.
- 1 tick of std::chrono::steady_clock = 1ns --> if we use nanosecond unit for std::chrono::steady_clock --> always return a whole number.
- if an object is moved, then its destructor will be called (when it goes out of scope or its lifetime ends).
- we can use [[nodiscard]] with a constructor.
- putting code implementation into header file will cause:
    - slow compile time:
        - as all code files that include the current header will have more code to paste.
        - and for those code files, if the definition of the header file is changed, then every code files that include it will need to re-compile.
    - ODR violation:
        - can avoid if every definition in header is inline. (e.g. member functions of class are inline by default)
- should declare constructors as explicit.
- in C++, declaring constructor will stop the compiler from implicitly generating a default constructor (e.g. class_name())
- the math of latency histogram can be computed in compile time as it does not rely on the runtime data.
- std::array:
    - fixed size
    - object location = stack
    - element data location = stack
    - the elements are contiguous, and they are stored inside the std::array object.
- std::vector:
    - dynamic size
    - object location = stack
    - element data location = heap
- --> std::array has size to be declared at compile time as well as not allocating any memory in heap --> can be used as constexpr.
- from C++20, every methods of std::array can be constexpr.
- compiler turn a program into machine code to be run.
- OS will give a program its virtual address space during runtime.
- if we can do more work by compiler, then the compiler will need to generate less instructions to be run --> better runtime performance.
    - data that is computed at compile time is copied into the address space in runtime instead of being computed again.
- non-type template parameter:
    - is a template parameter where the type is predefined.
        - e.g. template <typename T, std::size_t size> --> size is a non-type template parameter.
    - for each value of the non-type template parameter with the object, compiler still generate one distinct object instance.
        - e.g. size = 10 will have an instance class<10> and size = 5 will have an instance class<5>. 
- constexpr:
    - constexpr function can be evaluated at runtime or compile time.
    - constexpr variable must be evaluated at compile time.
- class does not allow to have any non-static constexpr member variables.
- static_assert = check at compile time.