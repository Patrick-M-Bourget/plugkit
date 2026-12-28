# Treble Bell response

A Bell can reach the right gain at its Frequency and still have its maximum or minimum elsewhere. At 48 kHz a 16 kHz, +6 dB, Q 1 Band peaked at 15,223 Hz in the measurement behind [eq1 #376](https://github.com/Patrick-M-Bourget/eq1/issues/376). The design below fixes the position of the extremum with one minimum-phase biquad. The analog target, parameter mapping, section count and latency stay the same.

## Design

Let r be Frequency divided by Nyquist, x = sin²(ω/2), c = sin²(πr/2), A = 10^(|Gain|/40). Use two power polynomials

    P(k) = (x − c)² + k² x [d (1 − x) + b x]

The boost power response is P(A/Q) divided by P(1/(A Q)). Invert the boost for a cut. At x = c the squared term and its derivative vanish, giving exactly the requested gain with zero slope. The power ratio is bounded by unity and A⁴ when b and d are positive. Both polynomials equal c² at DC.

Match the analog curve at Nyquist and at a point on the lower skirt. For normalized frequency v (in units of Band Frequency), the analog power polynomial is (1 − v²)² + k² v². Thus at a match point the bracketed term times x must equal ((x − c) v / (1 − v²))². Substituting v = 1/r and v = u gives

    b = ((1 − c) r / (1 − r²))²
    u = 1 − 0.5 / (1 + Q)
    h = sin²(π r u / 2)
    d = (((c − h) u / (1 − u²))² − b h²) / (h (1 − h))

The skirt point approaches half Frequency for broad Bells and moves closer to Frequency for narrow ones. It controls bandwidth without a per-sample fit. Express each polynomial in the existing Phi basis and use the minimum-phase factorisation in MatchedDesign.cpp.

The stationary design applies from 0.35 through 0.91 Nyquist. Below 0.10 and above 0.98 use the ordinary matched section to keep low-frequency behaviour and the existing above-Nyquist handling. In between, blend the numerator and denominator powers at equal DC scale with a cubic smoothstep. This preserves the three shared matches without cancellations from differing phase. The exact extremum constraint only applies in the stationary region. Individual skirt errors can increase. The comparison against the analog target is a separate check from peak position.

## Regression tests

From the repository root with the normal build dependencies, run

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPLUGKIT_BUILD_GALLERY=OFF
cmake --build build --target plugkit_dsp_tests
build/tests/plugkit_dsp_tests '[treble]'
build/tests/plugkit_dsp_tests
```

The first test in tests/BellResponseTest.cpp tagged treble checks 16 and 20 kHz Bells at 44.1, 48 and 96 kHz, Q 0.5 to 10, both signs of 6 and 12 dB. It checks the turn on both sides inside the stationary region, reciprocal boosts and cuts, and a 200 Hz grid to 20 kHz against the analog target. The second checks gain at transition boundaries and inside the blends, including Q 0.025 and 40. The wider response suite covers the rest of the range. Use eq1's tools/filter-lab for the plugin-level comparison.
