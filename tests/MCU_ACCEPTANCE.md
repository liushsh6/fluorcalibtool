# STM32H7 / Zephyr calibration acceptance protocol

Status: **not executed on real hardware**. This document defines the evidence
needed to promote the calibration refactor PR out of Draft. Passing a
Cortex-M7 compiler check, a host test, or a simulator is not equivalent to
real hardware measurements.

## 1. Hardware and build record

Capture the target environment for each measurement:

- MCU part/revision, board, Zephyr commit/version, FPU/ABI, CPU clock.
- Compiler name/version, optimization, LTO, exception/RTTI settings.
- Firmware commit SHA, complete Kconfig, linker map, fixture version.
- Which numerical components and codecs were linked. In a pure embedded
  build, link codec/NoWire.cpp **instead of** codec/ModelSerialization.cpp.
  Do not link both.
- The owning fitting thread's configured stack size and priority, and whether
  fitting runs concurrently with ADC/DMA, display and communication tasks.

Keep the existing -fno-exceptions -fno-rtti ARM cross-compile CI.
That CI enforces compiler-estimated **per-function** frame budgets:
all <= 4096 bytes, the packed segmented QR <= 2048 bytes, and three direct
piecewise fitter + QR frame subtotals <= 5120 bytes. It also cross-compiles
the real nanopb `McuModelAdapter` and reports its C++ methods and exported
entry-point frames. These are regression budgets, **not** thread stack-size
recommendations or measured high-water.

### Fast-path stack isolation verified by ARM compiler

The actual Cortex-M7 ARM GCC `-Os -fstack-usage` reports (compile-only,
not real Zephyr high-water) were:

| MCU method | Before isolated rollback | After |
| --- | ---: | ---: |
| `McuModelAdapter::fit` | 664 B | **88 B** |
| `McuModelAdapter::fit_replacing_model` | inlined in `fit` | **648 B** |
| `McuModelAdapter::create` | 600 B | **600 B** |
| `McuModelAdapter::createFromProto` | 1,688 B | **1,688 B** |

The non-inlined replacement helper owns the fixed 512-byte prior-parameter
snapshot; the normal same-algorithm fit now avoids this frame. The ARM CI
enforces `fit <= 192 B` and `fit_replacing_model <= 1024 B` to prevent
regression. This does not remove the full segmented fitting/QR call frames;
a 4 KiB fitting thread remains **unproven and potentially undersized**.
Collect stack high-water with actual production Zephyr Kconfig, interrupts,
ADC and display load.

## 2. SRAM, stack, and heap

Use a representative production Zephyr build, not an empty test application.

1. Enable supported Zephyr thread-stack instrumentation, e.g.
   CONFIG_THREAD_STACK_INFO=y, CONFIG_INIT_STACKS=y,
   CONFIG_THREAD_MONITOR=y, CONFIG_THREAD_ANALYZER=y,
   if supported by the specific board/Kconfig. Verify the resolved config.
2. Record the fitting thread's configured stack and **maximum used /
   minimum free stack** before, during and after worst-case fits. Measure
   nested calls and task switching with normal ISR load; GCC .su only
   reports per-function frames.
3. Record .text, .rodata, .data, .bss and total flash/SRAM in the actual
   linked ELF/map. Use arm-none-eabi-size -A firmware.elf as a starting point.
4. Record heap allocation count and peak consumption around a **single
   fit call**, covering operator new, new[] and any relevant C allocators.
   Scope instrumentation to avoid counting unrelated Zephyr allocations.
5. Separately measure in-place factory construction, serialization and
   inverse evaluation. The host no-heap test covers C++ new/new[] during
   bounded fitting; it does not establish that every legacy helper or
   application function is allocation-free.

A failed stack/allocation check needs diagnosis and a repeated measurement;
do not silently relax budgets.

## 3. Numerical and failure matrix

### PC sample-dependent deviation after model replacement

- `PcModelAdapter` owns its calibration point vectors after a successful
  `fit` or explicitly accepted `setPoint`. The displayed deviation R
  is only meaningful while those samples belong to the active coefficients.
- After a successful `create`, `createFromProto`, or `deserialize`
  coefficient load, discard the old point vectors: the incoming payload
  carries **coefficients, not the sample set**. Deviation R must remain
  unavailable (NaN) until new samples are supplied. A rejected load leaves
  the previously accepted coefficients **and** sample vectors unchanged.
- `PcModelAdapter::setPoint` accepts exactly paired finite vectors of
  2–16 observations. It checks `x.size()==y.size()` **before** reading
  either vector's elements; malformed or oversized views must preserve
  the previously accepted samples. The setter is deliberately `void`;
  the caller must independently report input validation errors.
- Qt regressions `loadedCoefficientsDiscardStaleSampleMetrics` and
  `invalidPcSampleViewsPreserveAcceptedDeviation` cover the above.
  The current-head GitHub Linux, Windows, and macOS application CI
  has now executed and passed the complete Qt CTest suite, including
  these regressions. This still does not establish MCU thread safety.

### MCU direct coefficient decoding and stale samples

- `McuModelAdapter::deserialize(raw,n)` is transactional for its
  coefficient update: failed parses keep the accepted model and associated
  sample view; on success the adapter clears `m_x/m_y/m_n` because the
  coefficient message carries no samples. `calculate_deviation_r()` then
  returns NaN until `setPoint()` associates a new valid view.
- `testMcuDirectDeserializeInvalidatesStaleSamples` verifies the
  failure-atomic case, successful coefficient replacement, unavailable
  previous R, and explicit reassociation. This ran in the actual
  generated-nanopb CI, not only in a standalone mock.

### Non-owning MCU calibration sample views

- `McuModelAdapter::setPoint(x,y,n)` accepts only two nonnull,
  `alignof(double)`-aligned byte views with `2 <= n <= 16`.
  Invalid pointers, misaligned views, zero/one-point and oversized
  requests leave the **previous accepted sample view unchanged**.
  `points_view` also rejects invalid counts before evaluation.
- The setter cannot determine allocated buffer lengths or lifetime.
  The caller must provide at least `n * sizeof(double)` readable bytes
  in **each** buffer, retain ownership for the entire view lifetime,
  and avoid concurrent mutation while deviation metrics read them.
  Pointer alignment and count checks do not prove memory validity.
- `testSetPointRejectsInvalidExternalViews` exercises these rejections
  after a valid linear calibration. It verifies previous R is retained,
  then uses a different valid sample view to verify replacement.
  The generated nanopb host regression and sanitizer suites have
  passed on hosted CI; on-device memory/lifetime acceptance is still required
  before promoting the PR out of Draft.

Run the **same immutable datasets** against the original PC revision,
the current PC implementation and STM32H7:

- All 13 algorithms, at supported minimum, 8 and 16 samples where valid.
- Invalid 0, 1 and 17-point requests, null buffers, NaN/Inf, duplicates,
  unsorted concentrations, constant/noisy signals, near-singular data and
  inputs likely to overflow. Verify last-accepted model state remains intact.
- Segmented manual breakpoints: valid/invalid counts, ascending ordering,
  duplicate/out-of-range knots; polynomial degrees 2, 3, 4 and 5.
- Ascending and descending curves, endpoint/inside/outside-domain forward
  and inverse results, including clamping and NaN behavior.
- Repeated creation/destruction in a single static factory slot.
- PC protobuf and MCU nanopb: bytes, wrong method, malformed, truncated
  and oversized inputs. Preserve the exact wire schema.

Record **fit success/failure, all coefficients, evaluation results and wire
bytes**, not just RMSE. Compare PC/MCU using agreed per-model absolute and
relative tolerances, accounting explicitly for float wire rounding.
A synthetic reference set cannot substitute for accepted historical data.

### Real-data fixture contract

Each anonymized fixture must record a stable ID and version, algorithm ID,
ordered concentrations and responses, units, calibration domain, knots,
degree where relevant, expected success/failure, approved baseline
coefficients, forward/inverse checkpoints and the accepted numerical
tolerances. Include the origin of expected values. Remove patient, customer
and device identifiers. Only commit the fixtures and comparison runner
after numerical acceptance criteria have been reviewed.

### Model readiness and publication

- Constructing a model with `create(algo, empty)` reserves its type and
  storage but does **not** make zero-filled coefficients a valid fit.
  Before the first successful `fit` or coefficient `deserialize`,
  `ICalibModel::forward/inverse` return NaN, serialization and
  formatting return false, and deviation-R is unavailable.
- A failed initial fit leaves the model unready. A failed re-fit of a
  previously accepted model preserves both the prior coefficients and
  readiness. A successful decoding operation makes a model usable;
  a decoding failure must not turn a previously unready model into
  a usable one.
- `ModelCRTP::deserialize` must reject null, zero-length and
  over-`Limits::max_proto_bytes` parameter buffers **before** invoking the
  protobuf codec. Proto3's valid empty-message syntax does not imply a
  valid completed calibration: empty parameters must never publish default
  zero coefficients. Likewise, heap and in-place `ModelFactory` constructors
  reject nonzero byte lengths paired with null pointers.
- A **nonempty Proto3 message containing only unknown fields** is also
  not a completed calibration: its decoded known scalar coefficients are
  all default zero. The shared parameter codec now rejects messages
  whose recognized-field encoding is empty. PC first discards retained
  unknown fields before its canonical size check; nanopb re-encodes the
  decoded message in a sizing-only output stream (no 512-byte extra
  stack buffer or dynamic allocation). Mixed known + unknown fields
  must still decode successfully to support schema evolution.
  The Qt and nanopb tests cover all ten scalar model types for rejection,
  preservation of a previously accepted fit and a valid mixed-message
  acceptance case. Actual generated C++/nanopb integration execution
  remains a release gate.
- The supported maximum parameter layouts, according to the current
  `fitting.proto` field types and `fitting.options` counts, have conservative
  encoded upper estimates below the 512-byte buffer (15 spline spans:
  405 bytes; 12 multiline spans: 204 bytes; 12 degree-5 polynomial
  spans: 398 bytes). These are **schema calculations**, not measured
  nanopb output or proof of successful restore.
- This readiness flag gates publication, not clinical acceptance:
  parameter validation and domain-specific invertibility checks remain
  independent, and an inverse that has no unique concentration can still
  return NaN.
- The portable `ModelInverseInvalidInputTest`, Qt 13-model robustness
  regression, and nanopb MCU regression now contain readiness checks.
  The Qt/nanopb tests remain **unverified** until full CI or local
  dependency-backed CTest actually runs.

### Rejecting invalid or unrepresentable concentration ranges

- `ModelAdapterBase::setDomain` is a no-op for reversed, NaN/Inf or
  finite-but-unrepresentable float-wire endpoints; it must preserve the
  previous calibration and must **not** make an inferred domain explicit.
  The API returns `void`, so callers requiring validation feedback
  must validate their own inputs before calling it.
- Both PC and MCU `fit` preflight the effective concentration range
  against `[-FLT_MAX,FLT_MAX]` before replacing an existing model,
  and reject nonzero-width double domains whose float endpoints round
  to the same number. A finite double can otherwise serialize as Inf
  or collapse distinct limits into a single concentration.
  Representative cases: `[16777216,16777217]` and `[1e-50,2e-50]`.
- Qt `invalidSetDomainPreservesAcceptedCalibration` and MCU
  `testInvalidDomainDoesNotCorruptCalibration` cover invalid updates,
  implicit domain derivation, and rejection of finite `1e40` calibrators.
  These additions require the complete Qt/nanopb CTest runs for release.

### Working concentration domain for MCU fit

- A fresh `McuModelAdapter::fit` without an explicitly configured range
  must adopt `min(x)` and `max(x)` from the accepted calibrators, matching
  the PC adapter. The previous implicit `[0,0]` range could clamp every
  successful inverse result to zero.
- Subsequent successful fits with an implicit domain must refresh the range
  from their own samples. Explicit `setDomain(low,high)` and a domain loaded
  from a valid fitting message are authoritative and must not be overwritten.
- An unsuccessful same-algorithm refit, including numerical failure after
  domain-dependent evaluation, must retain both coefficients and the last
  accepted domain; the MCU adapter also retains its previous non-owning
  sample view. The caller still owns the lifetime of those sample buffers.
- The nanopb host regression `testFreshFitDomain` asserts that the domain
  is applied to inverse clamping and saved into `fluor_Fitting.lineMin/lineMax`.
  **These checks still require a successful full nanopb CTest run.**

### Restore fit settings when reloading segmented coefficients

- Parameter decoding must restore the **manual interior knots** for
  `SplineCubic`, `MultiLine` and `Poly`, and the **degree (2–5)**
  for `Poly`, in addition to the visible coefficient arrays.
  Otherwise a successfully loaded model can evaluate correctly, but a
  later fit silently uses default nodes or a quadratic instead of the
  saved polynomial degree. The MCU single-slot rollback path also
  reconstructs models through this same decoder.
- `testLoadedPiecewiseRetainsRefitConfiguration` loads a three-span
  spline, multiline and degree-five polynomial, repeats a 16-point
  monotone fit, and checks that segment boundaries `40` and `70`,
  segment count three and polynomial degree five survive. Each case
  also exercises a failed different-algorithm refit and reloading from
  the snapshot before the subsequent successful fit.
- `ModelCRTP::deserialize` now validates/reconstructs the configuration
  before publishing the decoded coefficients. The derived models keep
  their fixed arrays; no additional permanent state or heap allocation
  is introduced. Full nanopb execution and real MCU stack measurements
  are still required before release.

### Failure-atomic loading of existing calibrations

- A valid, previously accepted MCU calibration must remain available when
  `createFromProto` receives an invalid algorithm, field mismatch, malformed
  parameter structure, invalid range or failed nanopb encoding. Validation
  occurs **before** the in-place model is destroyed.
- The raw `create(algo,bytes,n)` path also snapshots any currently accepted
  model before trying a new decoder. When construction/decoding fails,
  restore the previous algorithm, coefficients, working domain, explicit-domain
  flag and non-owning sample view. A successful replacement still installs
  the requested model.
- Both paths use a bounded 512-byte stack snapshot, not dynamic allocation or
  a second permanent model. If the existing model cannot be serialized,
  reject the replacement without modifying it. If a malformed codec cannot
  reconstruct a previously serialized model, recovery can still fail: treat
  this as a release blocker, not a successful rollback.
- The nanopb regression now requires failed full-protobuf and raw-byte loads
  to retain the last accepted result across all 13 model types and checks
  that a later valid replacement succeeds. Full generated-code CTest execution
  and MCU stack measurements are still pending.

### Refitting failure semantics (single-slot MCU adapter)

- Invalid requests rejected by the early preflight (nonfinite input,
  fewer than two or more than sixteen samples, or unknown algorithm) must
  not erase an existing usable calibration.
- A refit of the **same algorithm** must retain the last accepted coefficients,
  valid domain and sample view on numerical failure.
- For a **different algorithm**, the adapter serializes a previously accepted
  model into a bounded `Limits::max_proto_bytes` (512-byte) stack snapshot
  before touching the only model slot. After a candidate fit or construction
  failure, it reconstructs the previous model in that slot and restores its
  algorithm, domain and non-owning sample pointers. The implementation uses
  no heap and does not add a second permanent `Storage` member.
- If a valid old calibration cannot be serialized in the fixed buffer, the
  replacement is **rejected before destroying it**. The recovery path assumes
  that the canonical bytes emitted by an accepted model can be decoded by
  the same model's decoder; a codec defect causing restore failure still
  results in an unavailable model and must be treated as a release blocker.
- The nanopb tests now exercise cross-algorithm rollback for all 13 models,
  including the maximum 15 spline segments and 12 degree-5 polynomial
  segments, and compare post-recovery wire bytes exactly. **These new tests
  have not yet executed in the full nanopb build**. Measure fitting-thread
  stack high-water and worst-case snapshot/restore latency on STM32H7 before
  accepting this implementation.
- The MCU regression executable uses `assert()`. Keep `NDEBUG` disabled:
  the source and nanopb CMake configuration reject Release-like builds.
  A compilation check is not a substitute for running its CTest binary.

## 4. Timing and operational stability

- Record initial and steady-state CPU frequency.
- For each case, time at least 100 repetitions in the fitting thread:
  median, p95, maximum and failure-path latency.
- Use a Zephyr-supported cycle counter/timing API or Cortex-M7 DWT CYCCNT
  if enabled. Handle 32-bit wrap and convert cycles using measured clock.
- Perform at least 1000 accepted/invalid fit attempts while normal display,
  ADC/DMA and communication activity runs. Observe watchdog behavior,
  acquisition deadlines and memory drift.
- Include the intended operating temperatures if product timing requires it.

Do not invent latency or SRAM budgets. Derive limits from the production
real-time and available-memory constraints and record them before sign-off.

## 5. Release gate status

| Gate | Required evidence | Status |
| --- | --- | --- |
| Native compiler core | GCC, Clang, MSVC, Apple Clang CTests | Passed on fully green `57b9825`; recheck merge head |
| Full desktop application | Linux/Windows/macOS CTest | 11/11 passed on all three OS at `57b9825`; recheck merge head |
| Cortex-M7 + nanopb adapter static frames | ARM GNU `-Os -fstack-usage`, bounds and function coverage | Passed on `e03e2fb`; measured `createFromProto` = 1688 B/frame |
| MCU memory | ELF/map, flash/SRAM attribution | Pending |
| MCU stack | Production thread high-water and margin | Pending |
| MCU heap | Success/failure allocation counts and peak | Pending |
| MCU timing | Under-load cycle and latency distribution | Pending |
| Real samples | Signed-off PC/MCU numerical and wire fixtures | Pending |
| macOS 14 compatibility | Rebuilt dependencies and macOS 14 test | Pending |

Keep the PR Draft until applicable gates have verifiable evidence and the
device/application owner has approved measured budgets.
