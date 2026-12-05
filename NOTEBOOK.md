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