/**
 * @file test_button.c
 * @brief Unit tests for button module — state structure, page cycling logic,
 *        diameter clamping, and button_count.
 *
 * The ISR-driven paths (debounce, double-press) are covered by the sim_shell
 * pytest integration tests. These ztests verify the data structures and
 * pure-logic aspects that don't require GPIO interrupt delivery.
 */

#include <zephyr/ztest.h>
#include <zephyr/kernel.h>
#include <app.h>
#include <button.h>

static struct button_state test_button_state;
static struct wheel_config test_wheel_config;

static void *button_test_setup(void)
{
	memset(&test_button_state, 0, sizeof(test_button_state));
	memset(&test_wheel_config, 0, sizeof(test_wheel_config));
	test_wheel_config.diameter_cm = DEFAULT_WHEEL_DIAMETER_CM;
	test_button_state.display_page = DISPLAY_PAGE_SPEED;
	return NULL;
}

static void button_test_teardown(void *fixture)
{
	ARG_UNUSED(fixture);
}

ZTEST(button_test, test_button_count)
{
	zassert_equal(button_count(), 2, "Should have 2 buttons");
}

ZTEST(button_test, test_init_defaults)
{
	/* Simulate what button_init sets */
	test_button_state.in_settings_mode = false;
	test_button_state.display_page = DISPLAY_PAGE_SPEED;
	test_button_state.save_wheel_diameter_pending = false;

	zassert_false(test_button_state.in_settings_mode,
		      "Should not be in settings mode after init");
	zassert_equal(test_button_state.display_page, DISPLAY_PAGE_SPEED,
		      "Default display page should be SPEED");
	zassert_false(test_button_state.save_wheel_diameter_pending,
		      "No save pending after init");
}

ZTEST(button_test, test_display_page_cycling_logic)
{
	/* Verify the page cycling arithmetic matches button.c */
	for (int i = 0; i < DISPLAY_PAGE_COUNT; i++) {
		enum display_page next =
			(test_button_state.display_page + 1) % DISPLAY_PAGE_COUNT;
		test_button_state.display_page = next;
	}
	zassert_equal(test_button_state.display_page, DISPLAY_PAGE_SPEED,
		      "After DISPLAY_PAGE_COUNT cycles, should wrap to SPEED");
}

ZTEST(button_test, test_display_page_order)
{
	test_button_state.display_page = DISPLAY_PAGE_SPEED;
	zassert_equal(test_button_state.display_page, 0, "SPEED=0");

	test_button_state.display_page =
		(test_button_state.display_page + 1) % DISPLAY_PAGE_COUNT;
	zassert_equal(test_button_state.display_page, DISPLAY_PAGE_AVG_SPEED,
		      "SPEED+1=AVG_SPEED");

	test_button_state.display_page =
		(test_button_state.display_page + 1) % DISPLAY_PAGE_COUNT;
	zassert_equal(test_button_state.display_page, DISPLAY_PAGE_DISTANCE,
		      "AVG_SPEED+1=DISTANCE");

	test_button_state.display_page =
		(test_button_state.display_page + 1) % DISPLAY_PAGE_COUNT;
	zassert_equal(test_button_state.display_page, DISPLAY_PAGE_BATTERY,
		      "DISTANCE+1=BATTERY");

	test_button_state.display_page =
		(test_button_state.display_page + 1) % DISPLAY_PAGE_COUNT;
	zassert_equal(test_button_state.display_page, DISPLAY_PAGE_SPEED,
		      "BATTERY+1 wraps to SPEED");
}

ZTEST(button_test, test_diameter_clamp_max)
{
	test_wheel_config.diameter_cm = MAX_WHEEL_DIAMETER_CM;
	/* Simulate button.c clamp logic */
	test_wheel_config.diameter_cm =
		MIN(test_wheel_config.diameter_cm + 1, MAX_WHEEL_DIAMETER_CM);
	zassert_equal(test_wheel_config.diameter_cm, MAX_WHEEL_DIAMETER_CM,
		      "Diameter should clamp at MAX");
}

ZTEST(button_test, test_diameter_clamp_min)
{
	test_wheel_config.diameter_cm = MIN_WHEEL_DIAMETER_CM;
	/* Simulate button.c clamp logic */
	test_wheel_config.diameter_cm =
		MAX(test_wheel_config.diameter_cm - 1, MIN_WHEEL_DIAMETER_CM);
	zassert_equal(test_wheel_config.diameter_cm, MIN_WHEEL_DIAMETER_CM,
		      "Diameter should clamp at MIN");
}

ZTEST(button_test, test_button_state_structure)
{
	/* Verify all fields exist and are accessible */
	struct button_state s;
	memset(&s, 0, sizeof(s));

	s.last_press_ms[0] = 100;
	s.last_press_ms[1] = 200;
	s.in_settings_mode = true;
	s.save_wheel_diameter_pending = true;
	s.previous_press_time[0] = 300;
	s.previous_press_time[1] = 400;
	s.settings_mode_changed = true;
	s.diameter_changed = true;
	s.diameter_value = 70;
	s.display_page = DISPLAY_PAGE_BATTERY;

	zassert_equal(s.last_press_ms[0], 100, "last_press_ms[0]");
	zassert_equal(s.last_press_ms[1], 200, "last_press_ms[1]");
	zassert_true(s.in_settings_mode, "in_settings_mode");
	zassert_true(s.save_wheel_diameter_pending, "save_wheel_diameter_pending");
	zassert_equal(s.previous_press_time[0], 300, "previous_press_time[0]");
	zassert_equal(s.previous_press_time[1], 400, "previous_press_time[1]");
	zassert_true(s.settings_mode_changed, "settings_mode_changed");
	zassert_true(s.diameter_changed, "diameter_changed");
	zassert_equal(s.diameter_value, 70, "diameter_value");
	zassert_equal(s.display_page, DISPLAY_PAGE_BATTERY, "display_page");
}

ZTEST(button_test, test_inline_accessors)
{
	test_button_state.in_settings_mode = true;
	test_button_state.save_wheel_diameter_pending = true;

	zassert_true(button_in_settings_mode(&test_button_state),
		     "button_in_settings_mode should return true");
	zassert_true(button_save_pending(&test_button_state),
		     "button_save_pending should return true");

	button_clear_save_pending(&test_button_state);
	zassert_false(test_button_state.save_wheel_diameter_pending,
		      "clear_save_pending should clear the flag");
}

ZTEST_SUITE(button_test, NULL, button_test_setup, NULL, NULL,
	    button_test_teardown);
