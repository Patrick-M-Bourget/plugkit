# Two-stage limiter peak regression

The host-rate catch follows the mix and Output Gain. True Peak uses the High Quality path of `Limiter`, which aims 0.3 dB below the requested Ceiling. It interpolates 8× with a 48-tap Kaiser kernel (beta 6). The margin allows for peaks between interpolation phases, differences between filters and the effect of applying a moving gain. Audio inside that margin can receive additional reduction. The detector does not apply a fixed attenuation to quiet signals.

The earlier oversampled stages have a separate 0.3 dB margin to cover downsampling. The two margins refer to the same Ceiling at different points. They do not prescribe a 0.6 dB output trim. With True Peak off, the catch limits samples directly. The reserve, Lookahead and latency are unchanged.

## Run the test

From the repository root with the normal CMake, JUCE and Catch2 prerequisites installed, run the following commands. No DAW, commercial plugin or test WAV is required.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPLUGKIT_BUILD_GALLERY=OFF
cmake --build build --target plugkit_dsp_tests
build/tests/plugkit_dsp_tests '[true-peak]' -s
build/tests/plugkit_dsp_tests
```

The first test command prints every peak and combination. The second runs the DSP suite, including bypass, delay alignment, quiet-signal identity and allocation checks. On Windows use the corresponding .exe. Use a separate build directory for a different generator.

## How to interpret a failure

`tests/TwoStageLimiterTest.cpp` generates 200 stereo bursts. Each 1024-sample frame has 128 leading zeros, 480 independent signed samples per channel at magnitude 0.98 and enough trailing silence for the delayed output. A 32-bit recurrence seeded at 144 advances left then right. Default Transparent settings use +12 dB Gain, −1 dB Ceiling and 1 ms Lookahead. Blocks contain 512 samples. Test both 1× and 4× at 44.1, 48 and 96 kHz.

`test::truePeak` in `test-support/include/plugkit/test/Measure.h` independently reconstructs the output at 16× using a 64-tap Kaiser sinc (beta 10), normalizing each fractional phase at DC. The test requires a peak above −1.50 dB and at most −0.95 dB. The lower bound rejects silence or excessive attenuation. The upper bound allows 0.05 dB of estimator variation. Preserve the kernel and fixture when comparing revisions. A different reconstruction bandwidth can produce very different results on full-band polarity changes.

If the test fails, record rate, oversampling, actual peak and revision. Compare the detector aim, delayed gain alignment and output after the catch. Check True Peak off separately. Do not raise the tolerance to accommodate a changed algorithm without reviewing the measured output.

The [limiter1 host comparison](https://github.com/Patrick-M-Bourget/limiter1/issues/106) uses a separate fixture and VST3s. Neither test certifies a delivery standard.
