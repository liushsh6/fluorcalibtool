# FluorCalibTool V4 — shared reagent configuration (incompatible)

## Data model
Qt/PC/Linux uses the same QxOrm PO classes. STM32H7 can implement small
plain structs with SQLite IDs. Both devices use the same database tables:
t_item, t_sub_item, t_samp_type, d_peak, d_fitting, d_fitt_point,
d_range_profile, t_range, d_binding, d_raw_data.

BindingPo persists to **d_binding**, referencing item/subitem/sample/curve/range
by SQLite IDs. There is NO dilution factor or multiplier calculation.

## Database and constraints
- Qt QxOrm registrations are the *only* manually maintained schema definitions.
- `DatabaseInitializer::createTables()` creates V4 tables using
  `qx::dao::create_table<T>()`. SQLite PRAGMA user_version = 4.
- Never create database FOREIGN KEY, cascading triggers or business UNIQUE/CHECK.
- Use SQLite transactions and software validation of ownership, existence,
  uniqueness of a binding cell, ranges, subitem/sample limits and related rows.
- Create a *fresh* reference DB through Qt/QxOrm, then run
  `python3 tools/export_schema_v4.py database_shared_v4.db mcu/schema_v4.sql`.
  This generated DDL is what STM32H7 uses; it is not manually maintained.
- PC data file is **database_shared_v4.db**, no V3 migration. Back up old files.

## On-wire protocol
- V4 frame = protobuf ItemPackage, DEFLATE, Base45 for QR.
- `Binding` replaces `CalibrationBinding`; wire tag 4 is permanently reserved.
- Indexes in ItemPackage are *local to the packet*, not SQLite row IDs.
- Each binding references one subitem, sample type, curve and range profile.
- Transmit **only used** fitting coefficients and range profiles, not PC
  calibration points/debug raw signals/unused profiles.
- A failed validation/import must leave the existing reagent untouched.

## Measurement
1. Acquire expected samples; validate peak/control signal.
2. Extract C/T1…T5 using reagent-specific peak settings.
3. Apply SubItem formula to compute reaction response.
4. Find exactly one Binding for (subitem,sample type).
5. Invert referenced Fitting to concentration, without multiplication.
6. Return valid/out-of-domain/invalid status; when valid classify the
   unrounded concentration using its RangeProfile and resultCode/label.
7. Qt and MCU use one shared C++11 result evaluator with fixed-size inputs.

## Limits and testing
Up to 5 subitems, 6 sample types, 30 cells, 6 peaks, 6 ranges per profile.
Test QxOrm/SQLite round trips, QR/card, 13 fit models, range boundaries,
negative/invalid responses, malformed input, fixed MCU buffers and maximum
QR size. All public Chinese UI/operation log phrases must use Qt translation;
runtime logs must use English.
