# Reviewed data integrity fixes

> **For agentic workers:** Apply the tasks below with failing regression tests first. Retain the existing ItemPo, ItemEditSession, ItemRepository and Qt test infrastructure.

**Goal:** Repair the three reviewed data integrity defects and the invalid/hanging test scenarios without introducing parallel persistence, parsing or validation implementations.

**Architecture:** The current ItemPo remains authoritative. CalibPageWgt uses one calibration-row parser for fitting and editing, preserving database row identities. ItemRepository synchronizes the final binding collection with its existing transaction and syncOwnedRows helper. ItemValidation checks original integer values before conversion for every affected enum field.

**Tech stack:** Existing C++17 / Qt 5.15 / QxOrm / SQLite / Protobuf, with portable calibration code retaining its C++11 requirements.

## Constraints and decisions

- The user explicitly requested fixes to the current uncommitted workspace. Work in place, preserve all pre-existing changes and do not commit or create another checkout.
- Reuse the current source of truth and existing helpers; do not add compatibility layers, replacement repositories or redundant validators.
- Preserve partial draft bindings, successful fitted coefficients and persisted child IDs. Continue to reject foreign child IDs and roll back failed transactions.
- Keep empty calibration rows absent; preserve explicit numeric zero calibrators and reject partial/invalid rows atomically.
- Validate raw qint64 enum values without unsigned wrapping; check valid values and invalid negative, wide and aliasing inputs through shared boundaries.
- Correct test fixtures/fault injection rather than weakening production validation or removing assertions.
- Use temporary application data for smoke tests; preserve existing user databases.
- Task files before these fixes are backed up in /tmp/fluor-reviewed-fix-baseline for review of the incremental changes.

## Tasks

### 1. Calibration row parsing

- [x] Add clipboard-driven regression tests for blank rows, numeric zero, partial rows and saved row identity retention.
- [x] Run the new test against the current implementation and observe the empty-row defect.
- [x] Make the existing row parser provide the row mapping needed by synchronization; consume its validated values rather than converting cells again.
- [x] Run CalibrationDocumentUiTest and affected fitting tests.

### 2. Binding synchronization and repository tests

- [x] Cover changing/clearing curve and range references followed by deleting their old parents in a single save, including full removal and ID retention.
- [x] Observe the current retained-binding ownership error.
- [x] Let the existing binding synchronizer own binding deletion/update according to the final candidate; retain scoped child cleanup and transactional ownership checks.
- [x] Correct the invalid overlapping range fixture and make rollback fault injection exercise an actual write.
- [x] Apply the same final-collection rule to measurements moved to another sample before deleting their old sample; retain the existing metadata-only UPDATE so saved waveform BLOBs remain immutable.
- [x] Run ItemRepositoryTest, PoRelationsTest and ItemEditSessionTest.

### 3. Enum validation boundaries

- [x] Add tests for formulaType=256 and other narrowing aliases across all qint64 enum fields, with Draft/Export and save/package rejection checks.
- [x] Observe the current false acceptance.
- [x] Validate raw values before narrowing, reuse the existing enum definitions/model lookup, and retain valid boundary values.
- [x] Run ItemValidationTest, ItemPackageTest and affected portable/package tests.

### 4. Test lifecycle and full verification

- [x] Use a clean saved session for the debug creation test; also test that a dirty session is rejected with a handled prompt.
- [x] Bound the UI test timeout and isolate smoke-test configuration/database storage without altering normal application data handling.
- [x] Build Linux Debug, run the full CTest suite with writable temporary data, and investigate remaining failures.
- [x] Review the incremental diff against the baseline, run diff checks and report actual platform/test limitations.

## Verification record

- Baseline from the review: Linux Debug build succeeds; repository and relation fixture tests fail, project UI test hangs; smoke and socket tests have separate environment restrictions.
- Shared build/test commands are serialized with /tmp/fluor-reviewed-fix-build.lock so concurrent task work cannot race the Ninja build directory.
- Calibration UI: two new regression failures observed before repair; 22 Qt test cases pass after repair, plus 6 affected CTest targets.
- Binding persistence: eight retained-binding failures observed before repair; ItemRepositoryTest 35, PoRelationsTest 20 and ItemEditSessionTest 4 cases pass after repair.
- Enum validation: 128 validation/boundary failures and four package failures observed before repair; six related CTest targets pass after repair.
- Project UI: formerly hanging test now passes with a clean saved session; dirty-session rejection has separate coverage, 19 cases pass. AppSmokeTest passes with a temporary configuration/database and leaves no temporary database directory behind.
- Initial integrated Linux Debug build succeeds; 22/23 CTest targets pass in the restricted sandbox. DeviceServerTest also passes when run with the loopback socket permission it requires.
- Final independent review identified the same early-delete pattern for measurements moved between samples; include it in task 2 rather than leave a second persistence rule for raw_data.
- Measurement move regressions: four cases fail before repair (success reported but saved records missing, or UPDATE fault injection bypassed), then pass after removing the premature raw_data deletion. Final repository/relation/session totals are 39/20/4 passing cases.
- Final Linux Debug build succeeds. Full CTest: 23/23 targets pass, 0 failures, 4.06 seconds, with loopback socket permission enabled. Logs: /tmp/fluor-fix-final-build.log and /tmp/fluor-fix-final-test.log.
- Independent final review of the incremental patch passes with no unresolved P1/P2. Windows/macOS execution was not available in this environment.
