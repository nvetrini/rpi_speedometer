# Zephyr RP2040 Speedometer Application - Review Findings

**Reviewer**: Mistral Vibe
**Project**: Wheel Sensor Speedometer (Zephyr RTOS / Raspberry Pi Pico)
**Round**: 3 — after async ADC, display snapshot, button tests, and doc updates.

---

## 1. Bugs / Correctness

### 1.1 `button.c` header comment stale — LOW
- **File**: `src/button.c:6`
- **Issue**: Says "Button 2: Single press decrements diameter in settings mode"
  but button 2 also cycles display pages in normal mode.

### 1.2 `AGENTS.md` wrong file reference — LOW
- **File**: `AGENTS.md:55`
- **Issue**: `BATTERY_SAMPLE_INTERVAL_S` listed as located in `main.c`; it is
  defined in `include/app.h`.

---

## 2. Testing Gaps

### 2.1 Console module has no dedicated unit tests — LOW
- Mitigation: partially covered by `tests/sim_shell/` pytest integration tests.

### 2.2 Wheel sensor and battery tests don't exercise real ISR delivery — LOW
- Tests manipulate state directly; sim_shell pytest drives real GPIO emul for
  button paths but not for wheel sensor or ADC.

### 2.3 Storage tests don't verify real NVS persistence — LOW
- Only bounds checking and mock-based init; no flash round-trip.

### 2.4 Battery async API not covered by unit tests — LOW
- `battery_start_read()` / `battery_read_done()` / `battery_finish_read()` have
  no ztest coverage; only the pure conversion functions are tested.

---

## 3. Code Quality

### 3.1 Magic numbers
| File | Issue |
|------|-------|
| `display_output.c` | Hardcoded `10.0f` for speed fraction |
| `battery.c` | Hardcoded `3.3f` / `4095.0f` for ADC conversion |
| `speed_calculator.c` | FIXME: float precision for >2^24 revolutions (deferred) |

### 3.2 Error logging inconsistency — LOW
- `src/storage.c`: lines 88/97/104 log `-ret`, lines 129+ log `ret`.

### 3.3 Style inconsistencies — LOW
- Mixed `LOG_MODULE_REGISTER`, `snprintk`/`printk`, `__must_check` usage.

### 3.4 `console_print_init()` blocks 2s — LOW
- `src/console_output.c`: hardcoded `k_sleep(K_MSEC(2000))` waiting for USB CDC.

### 3.5 `sim wheel` blocks shell — LOW
- `src/sim_shell.c` `cmd_wheel()` loops with `k_msleep()` inside the shell handler,
  blocking all other shell commands for the duration.

---

## 4. Performance

### 4.1 `fs_sync()` on every SD write — MEDIUM
- `src/storage.c`: syncs flash after each 1-second log line. Batch or sync periodically.

### 4.2 Work queue for same-thread display updates — LOW
- `src/app.c`: `k_work` adds latency; could call `display_render()` directly.

---

## 5. Architecture

### 5.1 Button ISR directly modifies wheel config — MEDIUM
- `src/button.c`: ISR writes `wheel_config.diameter_cm`. Use callback/event instead.

### 5.2 Non-volatile shared fields in `button_state` — LOW
- `previous_press_time[]`, `diameter_value` accessed from ISR + main. Safe on M0+
  (aligned 32-bit) but undocumented.

### 5.3 Duplicate diameter storage — LOW
- Both `wheel_config.diameter_cm` and `button_state.diameter_value`.

### 5.4 No devicetree node validation — LOW
- Only `device_is_ready()` checks; missing nodes fail silently.

---

## 6. Summary

| Category | Score (1-10) |
|----------|--------------|
| Functionality | 8/10 |
| Test Coverage | 8/10 |
| Code Quality | 7/10 |
| Performance | 8/10 |
| Architecture | 8/10 |

### Resolved since round 2
- Display redraw every loop → `display_state_changed()` snapshot
- Battery blocking ADC → `adc_read_async_dt()` async poll
- Wheel sensor debounce + edge mode fixed
- Battery/display test build failures fixed
- Button ztests added
- Docs (Architecture.md, AGENTS.md partially) updated

### New finding this round
- **1.1**: `memcmp` on uninitialized snapshot padding (MEDIUM, easy fix)

### Remaining open items
All LOW/MEDIUM severity — no critical blockers.
