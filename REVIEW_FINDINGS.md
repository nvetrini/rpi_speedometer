# Zephyr RP2040 Speedometer Application - Review Findings

**Reviewer**: Mistral Vibe
**Project**: Wheel Sensor Speedometer (Zephyr RTOS / Raspberry Pi Pico)
**Status**: Updated after code review round 2. Fixed items from the 2024 review
  have been removed. Only current, open findings are listed below.

---

## 1. Testing Gaps

### 1.1 Console module has no dedicated unit tests
- **Missing**: Tests for `console_output.c` output formatting and message construction
- **Mitigation**: Partially covered by `tests/sim_shell/` pytest integration tests
- **Severity**: LOW

### 1.2 Wheel sensor and battery tests don't exercise real ISR delivery
- **Files**: `tests/wheel_sensor/src/test_wheel_sensor.c`, `tests/battery/src/test_battery.c`
- **Issue**: Tests manipulate state directly instead of driving GPIO/ADC emulators through the real ISR path
- **Mitigation**: The sim_shell pytest harness drives real GPIO emul interrupts for button paths
- **Severity**: LOW

### 1.3 Storage tests don't verify real NVS persistence
- **File**: `tests/storage/src/test_storage.c`
- **Issue**: Only tests bounds checking and mock-based init; no actual flash round-trip
- **Severity**: LOW

---

## 2. Code Quality Issues

### 2.1 Magic numbers
| File | Issue | Fix |
|------|-------|-----|
| `display_output.c` | Hardcoded `10.0f` multiplier for speed fraction | Use named constant |
| `battery.c` | Hardcoded `3.3f` and `4095.0f` for ADC conversion | Use named constants |
| `speed_calculator.c` | FIXME: float precision loss for large revolution counts (>2^24) | Use `uint64_t` intermediate (deferred) |

### 2.2 Error handling inconsistencies
- **File**: `src/storage.c`
- **Issue**: Lines 88, 97, 104 log `-ret` while lines 129+ log `ret` for the same negative-errno pattern
- **Severity**: LOW

### 2.3 Style inconsistencies
- Mixed `LOG_MODULE_REGISTER` usage across files
- Mixed `snprintk` / `printk` usage
- Inconsistent `__must_check` attributes
- **Severity**: LOW

---

## 3. Performance Issues

### 3.1 Display renders unconditionally every loop iteration
- **File**: `src/display_output.c` / `src/app.c`
- **Issue**: `display_render()` called every 1000ms even when state hasn't changed
- **Impact**: Unnecessary I2C traffic and power consumption
- **Severity**: MEDIUM
- **Fix**: Track previous rendered state; skip if unchanged

### 3.2 Battery read blocks main loop
- **File**: `src/app.c`
- **Issue**: `battery_read()` is a synchronous ADC read in the main loop
- **Severity**: MEDIUM (only fires every 60s)
- **Fix**: Use async ADC or dedicated thread

### 3.3 `fs_sync()` on every SD write
- **File**: `src/storage.c:213`
- **Issue**: Syncs flash after each log line (once per second)
- **Severity**: MEDIUM
- **Fix**: Batch writes; sync periodically

### 3.4 Work queue used for same-thread display updates
- **File**: `src/app.c`
- **Issue**: `k_work` adds latency for display render called from the same thread
- **Severity**: LOW
- **Fix**: Call `display_render()` directly; reserve work queue for ISR context

---

## 4. Architectural Issues

### 4.1 Button module directly modifies wheel config
- **File**: `src/button.c`
- **Issue**: ISR writes `wheel_config.diameter_cm` directly, violating separation of concerns
- **Severity**: MEDIUM
- **Fix**: Use callback or event mechanism

### 4.2 Shared state: some button_state fields are non-volatile
- **File**: `include/app.h`
- **Issue**: `previous_press_time[]` and `diameter_value` are non-volatile but accessed from both ISR and main thread. On Cortex-M0+ aligned 32-bit access is atomic so practical risk is low, but thread-safety is undocumented
- **Severity**: LOW
- **Fix**: Document M0+ atomicity guarantees or make all shared fields volatile/atomic

### 4.3 Duplicate wheel diameter storage
- **Files**: `include/app.h` — both `wheel_config.diameter_cm` and `button_state.diameter_value`
- **Severity**: LOW
- **Fix**: Use single source of truth

### 4.4 No devicetree node existence validation
- **Issue**: Modules rely on `device_is_ready()` only; missing nodes could fail silently
- **Severity**: LOW

---

## 5. Summary

| Category | Status | Score (1-10) |
|----------|--------|--------------|
| Functionality | Solid | 8/10 |
| Test Coverage | Good (ztest + pytest harness) | 8/10 |
| Code Quality | Good, minor inconsistencies | 7/10 |
| Performance | Acceptable, optimizable | 8/10 |
| Architecture | Reasonable, minor coupling | 8/10 |

### Previously critical issues — all resolved
- Wheel diameter unit inconsistency: fixed (66 cm correct)
- Headers not in `include/`: fixed
- SD card Kconfig: fixed via `SD_CARD_ENABLED` imply chain
- Missing `<math.h>`: fixed
- Missing button/display/sim tests: fixed

### Remaining open items
All remaining findings are LOW or MEDIUM severity — no critical blockers.
