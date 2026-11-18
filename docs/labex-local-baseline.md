# LABExTool V2.0.16.1 peak algorithms 9 and 13

This project implements two PC-side peak algorithms by independently
reconstructing the operations visible in the uploaded vendor DLL's CalcPeak
and CalcLBArea routines. This is **not** vendor source code and has **not
been verified as bit-for-bit numerically equivalent** against the proprietary
executable on common data vectors.

| Item enum | Vendor method | Calculation |
|---|---|---|
| 3 | 9 (highest-peak area) | local-maximum selection, grown peak area, line-fitted baseline, positive net area / normalization factor |
| 4 | 13 (highest-value sum minus background) | highest-value selection, grown fixed-width area, mean of ten exterior points, signed net area |

## Original LABExTool PeakCalc catalog (from LABExTool.db)

The vendor database lists 14 peak-calculation methods (0 through 13), not
five. Current FluorCalibTool has three legacy methods and independent
same-principle reconstructions for only vendor methods 9 and 13. Do not
present the other 12 vendor names as implemented until their math is
reconstructed and verified.

| Vendor ID | Exact PeakCalc entry | Implemented as vendor-derived method? |
|---:|---|---|
| 0 | 0: 荧光平均 | No |
| 1 | 1: 荧光求和 | No |
| 2 | 2: 荧光面积 | No |
| 3 | 3: 胶体金平均 | No |
| 4 | 4: 荧光最大值平均 | No |
| 5 | 5: 荧光最大值求和 | No |
| 6 | 6: 荧光最大值面积 | No |
| 7 | 7: 荧光最高峰平均 | No |
| 8 | 8: 荧光最高峰求和 | No |
| 9 | 9: 荧光最高峰面积 | Approximation, internal enum 3 |
| 10 | 10: 荧光常规面积 | No |
| 11 | 11: 峰谷差平均 | No |
| 12 | 12: 荧光基准常规面积 | No |
| 13 | 13: 荧光最高值求和减本底 | Approximation, internal enum 4 |

**Important:** the PC project's legacy algorithms numbered 0, 1, 2 are
not proven to match LABExTool methods 0, 1, 2. Internal enum 3/4 does
not encode the vendor's numeric method 9/13. The UI displays the vendor
method numbers as part of their labels to avoid misidentification; this
is not a full 14-method implementation.

## Source-derived algorithm details

Method 9:
1. In the configured peak search interval, select the highest sample that is
   not lower than its two immediate neighbors on **each side**.
2. Starting at the selected peak, expand toward the larger adjacent sample
   until the area has max(1, trunc(0.4f * number)) points.
3. Define a separate width-sized fitting band around the peak (the vendor
   helper clamps it against the full sample signal, not solely the search
   interval), and omit points inside the grown peak area.
4. Perform linear least squares on the fitting-band remainder, with a line
   B(i) = slope*i + intercept. Integrate positive differences in the grown
   peak area, and divide the integral by max(1, trunc(0.4f * number)).
5. The line is independent for each configured C/T peak.

Method 13:
1. Find the absolute maximum in the configured peak interval. Require the
   peak to be not lower than its three immediate neighbors on **each side**.
   A nonqualifying peak gives signal zero.
2. Expand the area to exactly number samples, preferring the larger
   immediate neighboring value, staying inside that peak's search interval.
3. Collect a total of ten additional exterior samples, normally five per
   side; when a side runs into a boundary, sample the available side instead.
4. B = sum(exterior samples)/10, net = sum(area samples) - number*B.
   The net result is signed and is not zero-clamped.

## UI and result storage

The previously shared background-removal checkbox remains in the existing
Item/Debug UI classes and the persistent data structures, but is hidden.
Methods 3/4 always execute their own baseline subtraction and **do not**
apply the earlier low-percentile background removal again. Methods 0/1/2
continue to use their previous formula and saved background setting.

The per-peak line slope/intercept are retained in double precision; the
existing scalar baseline field is the rounded level at the selected peak.
Unsigned correctedSignal remains a visual/CSV representation; negative
mode-13 components are retained as doubles for the calculation and formulas.

## Boundaries and verification

- The vendor DLL is 32-bit Windows code operating on unsigned 32-bit
  samples. The PC analyzer still accepts its existing unsigned 16-bit ADC
  data, which are promoted for arithmetic.
- The original DLL contains unchecked boundary accesses and floating-point
  implementation details; this implementation uses explicit range checks
  and stable centered least-squares to avoid undefined behaviour.
- Some search interval endpoint conventions and pathological tie cases may
  differ. No side-by-side execution against LABExTool was possible in this
  session. Do not label these methods fully identical without test vectors.
- Firmware support is separate: handheld-device firmware must implement the
  same numeric methods before using saved items with peakAlgor 3 or 4.

Tests: LabexBaselineTest (standalone C++11), PeakFormulaTest (Qt/SignalAnalyzer).
