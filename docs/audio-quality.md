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
build/bench/benchmarks/render_benchmark --benchmark_repetitions=7 --benchmark_out=build/bench/baseline.json --benchmark_out_format=json
# Rebuild the same benchmark with the candidate engine before the next command.
build/bench/benchmarks/render_benchmark --benchmark_repetitions=7 --benchmark_out=build/bench/results.json --benchmark_out_format=json
python3 tools/ci/compare.py build/bench/baseline.json build/bench/results.json --max-percent 10
~~~

Choose a budget after measuring variance. The example uses 10 percent. The comparison takes the median of each run’s render p99 or compile and preparation CPU time. Use --percentile p50, p95 or p999 to select another render percentile. Keep raw repetitions. Missing or duplicate repetitions, different case sets, build types, compilers, platforms, hosts and any missed deadline fail the comparison. Use the same fixture files and compiler flags on both revisions.

The eight workloads include a gain chain, stepped events, automation, macros, vibrato, seeded modulation and 32 simultaneous sine controls. Compilation and instance creation with teardown each run 100 times. Preparation uses a 128-frame capacity. Rendering warms up for 50 blocks, resets, then measures 1,000 process calls at each of 32, 64, 128, 257 and 512 frames. Each run restarts before crossing one second. Reports include p50, p95, p99, p99.9, worst time, scratch bytes and p99 as a percentage of the block deadline. That deadline includes work a real host must do outside this library. These offline measurements do not qualify playback.
