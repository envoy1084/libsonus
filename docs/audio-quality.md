# Checking audio processing

Run these commands at the repository root. The normal build needs no benchmark or fuzz dependencies. Each optional preset has a separate build tree. Choose the compiler with CXX on the first configure. Use an upstream Clang with compiler-rt for libFuzzer and RealtimeSanitizer. Check for the runtime libraries even if the frontend accepts a sanitizer flag.

## Regression tests

The realtime_processing test prepares two independent instances, drops the caller's plan reference and renders 48,001 frames on separate threads. It checks sample agreement across 17 and 257 frame blocks. In ordinary builds it aborts on intercepted C++ heap activity inside reset and processing. Instrumented builds leave the allocation operators to the runtime. This guard cannot see every C allocation, system call, lock or scheduling stall.

The render_cli test calculates the pitch modulation phase from a closed-form sine sum and compares all 48,000 quantized samples against the WAV. The error budget is one PCM16 step. It also checks the existing sweep, seed, block partition and transport examples.

~~~sh
cmake --preset thread
cmake --build --preset thread --target realtime_processing
ctest --preset thread -R realtime_processing --output-on-failure
cmake --preset realtime
cmake --build --preset realtime --target realtime_processing
ctest --preset realtime -R realtime_processing --output-on-failure
~~~

ThreadSanitizer checks the shared plan and separate processing state. RealtimeSanitizer checks the annotated test callback. Never use an instrumented run to estimate a performance budget.

## Fuzzing

The fuzz preset instruments the core and a bounded in-memory reader, writer, compiler and render path using libFuzzer with ASan and UBSan. It disables installation, ordinary tests and the CLI. Keep writable corpus files under build. The examples are read-only seed inputs.

~~~sh
cmake --preset fuzz
cmake --build --preset fuzz
mkdir -p build/corpus
build/fuzz/tests/fuzz/fuzz_patch -max_len=65536 -runs=5000 -timeout=10 -artifact_prefix=build/ build/corpus examples
~~~

Scheduled CI runs 100,000 inputs and retains the generated corpus for 14 days. Other jobs use 5,000 inputs. To combine a previous corpus with new examples, extract it under build/previous, then run the following commands with a fresh output directory.

~~~sh
mkdir build/reduced
build/fuzz/tests/fuzz/fuzz_patch -merge=1 -max_len=65536 build/reduced examples build/previous
~~~

Pass build/reduced as the writable corpus on the next run. Keep reviewed regression cases in the relevant suite.

To replay a failure, pass the saved file as the only input. Minimize it and add the smallest public regression case. Record the compiler version and arguments.

## Performance

Install Google Benchmark with its CMake package. Pass benchmark_DIR at configure time if needed. The benchmark target is private. Record the CPU, OS, compiler, flags and commit with each baseline. Use a quiet machine and repeat the measurements.

~~~sh
cmake --preset bench
cmake --build --preset bench
build/bench/benchmarks/render_benchmark --benchmark_out=build/bench/results.json --benchmark_out_format=json
python3 tools/ci/compare.py baseline.json build/bench/results.json --max-percent 10
~~~

Choose the threshold after measuring variance. The example uses 10 percent. The comparison checks matching case names, host and library build type. It rejects overruns, missing cases and slowdowns beyond the selected budget. Compare identical compiler settings and one run per case. Keep the baseline file separate from the output.

Each fixture measures compilation separately. The render cases use 50 warm-up blocks followed by 1,000 timed calls at each block size. They restart the patch before passing one second. Only process calls contribute to the percentile counters. The dense case uses 32 sine controls. The deadline is the entire host block interval. A device host has other work to do in that interval. These measurements do not qualify real-time playback.
