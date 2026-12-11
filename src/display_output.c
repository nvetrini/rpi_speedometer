/*
 * display_output.c - Display output module
 *
 * Handles rendering of application state to the OLED display (SH1106).
 *
 * @implements REQ-HW-030, REQ-HW-031, REQ-SW-501, REQ-SW-502, REQ-SW-503,
 * REQ-SW-504, REQ-SW-505, REQ-SW-506, REQ-SW-507, REQ-SW-508, REQ-SW-509
 * @tests tests/display/src/test_display.c
 */

#include <display_output.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/display/cfb.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/printk.h>

LOG_MODULE_REGISTER(display);

#if IS_ENABLED(CONFIG_DISPLAY) && IS_ENABLED(CONFIG_CHARACTER_FRAMEBUFFER) &&  \
    DT_HAS_CHOSEN(zephyr_display)

static const struct device *display_dev;
static uint8_t display_font_height;
static bool display_initialized = false;

/* Snapshot of last rendered state for change detection */
struct display_snapshot {
	bool in_settings_mode;
	enum display_page display_page;
	int diameter_cm;
	float last_speed_kmh;
	float avg_speed_kmh;
	uint32_t total_distance_m;
	int battery_percentage;
	bool battery_valid;
};
static struct display_snapshot snapshot;
static bool snapshot_valid;

static bool snapshot_equal(const struct display_snapshot *a,
			   const struct display_snapshot *b)
{
	return a->in_settings_mode == b->in_settings_mode &&
	       a->display_page == b->display_page &&
	       a->diameter_cm == b->diameter_cm &&
	       a->last_speed_kmh == b->last_speed_kmh &&
	       a->avg_speed_kmh == b->avg_speed_kmh &&
	       a->total_distance_m == b->total_distance_m &&
	       a->battery_percentage == b->battery_percentage &&
	       a->battery_valid == b->battery_valid;
}

/**
 * @brief Initialize display
 * @implements REQ-SW-508, REQ-SW-509
 * @return 0 on success, negative errno on failure
 */
int display_init(void) {
  int ret;
  uint8_t font_width;

  display_dev = DEVICE_DT_GET_OR_NULL(DT_CHOSEN(zephyr_display));
  if (NULL == display_dev || !device_is_ready(display_dev)) {
    LOG_WRN("Display device not ready");
    return -ENODEV;
  }

  ret = display_set_pixel_format(display_dev, PIXEL_FORMAT_MONO10);
  if (ret < 0) {
    ret = display_set_pixel_format(display_dev, PIXEL_FORMAT_MONO01);
  }
  if (ret < 0) {
    LOG_WRN("Display does not support mono pixel formats: %d", ret);
    return ret;
  }

  ret = cfb_framebuffer_init(display_dev);
  if (ret < 0) {
    LOG_WRN("Failed to initialize display framebuffer: %d", ret);
    return ret;
  }

  ret = cfb_framebuffer_set_font(display_dev, 0);
  if (ret < 0) {
    LOG_WRN("Failed to select default display font: %d", ret);
    return ret;
  }

  ret = cfb_get_font_size(display_dev, 0, &font_width, &display_font_height);
  if (ret < 0 || display_font_height == 0U) {
    display_font_height = 8U;
  }

  ret = display_blanking_off(display_dev);
  if (ret < 0 && ret != -ENOSYS) {
    LOG_WRN("Failed to unblank display: %d", ret);
  }

  display_initialized = true;
  snapshot_valid = false;
  return 0;
}

bool display_state_changed(const struct button_state *button_state,
			   const struct wheel_config *wheel_config,
			   const struct runtime_state *runtime_state,
			   const struct battery_state *battery_state)
{
	struct display_snapshot cur;

	cur.in_settings_mode = button_state->in_settings_mode;
	cur.display_page = button_state->display_page;
	cur.diameter_cm = wheel_config->diameter_cm;
	cur.last_speed_kmh = runtime_state->last_speed_kmh;
	cur.avg_speed_kmh = runtime_state->avg_speed_kmh;
	cur.total_distance_m = runtime_state->total_distance_m;
	cur.battery_percentage =
		(battery_state != NULL) ? battery_state->percentage : -1;
	cur.battery_valid = (battery_state != NULL) && battery_state->valid;

	if (!snapshot_valid) {
		snapshot = cur;
		snapshot_valid = true;
		return true;
	}

	if (!snapshot_equal(&snapshot, &cur)) {
		snapshot = cur;
		return true;
	}

	return false;
}

void display_reset_snapshot(void)
{
	snapshot_valid = false;
}

#define BATTERY_ICON_W 12
#define BATTERY_ICON_H 8
#define BATTERY_ICON_X 116

/* SH1106 is vertically tiled: each byte = one column of 8 pixels (bit 0 = top).
 * Icon uses rows 1-6 (6 px tall, centered in the 8 px page).
 * Col 0 = left wall, cols 1-8 = interior, col 9 = right wall, col 10 = gap,
 * col 11 = nub.
 * 0x7E = bits 1-6 (body outline / full fill), 0x42 = bits 1,6 (top+bottom only),
 * 0x18 = bits 3-4 (nub).
 */
static const uint8_t battery_icon_empty[BATTERY_ICON_W] = {
    0x7E, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42, 0x42,
    0x42, 0x7E, 0x00, 0x18,
};
static const uint8_t battery_icon_low[BATTERY_ICON_W] = {
    0x7E, 0x7E, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x42,
    0x42, 0x7E, 0x00, 0x18,
};
static const uint8_t battery_icon_half[BATTERY_ICON_W] = {
    0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x42, 0x42, 0x42,
    0x42, 0x7E, 0x00, 0x18,
};
static const uint8_t battery_icon_high[BATTERY_ICON_W] = {
    0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E,
    0x42, 0x7E, 0x00, 0x18,
};
static const uint8_t battery_icon_full[BATTERY_ICON_W] = {
    0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E,
    0x7E, 0x7E, 0x00, 0x18,
};

static const uint8_t *battery_icon_select(int percentage) {
  if (percentage < 0) {
    percentage = 0;
  }
  if (percentage > 100) {
    percentage = 100;
  }
  if (percentage <= 10) {
    return battery_icon_empty;
  }
  if (percentage <= 35) {
    return battery_icon_low;
  }
  if (percentage <= 60) {
    return battery_icon_half;
  }
  if (percentage <= 85) {
    return battery_icon_high;
  }
  return battery_icon_full;
}

static void draw_battery_icon(const struct device *dev, int16_t x, int16_t y,
                              int percentage) {
  const uint8_t *bmp = battery_icon_select(percentage);

  struct display_buffer_descriptor desc = {
      .buf_size = BATTERY_ICON_W,
      .width = BATTERY_ICON_W,
      .pitch = BATTERY_ICON_W,
      .height = BATTERY_ICON_H,
  };
  display_write(dev, x, y, &desc, bmp);
}

#define DISPLAY_MAX_LINES 4

static void display_print_lines(const char *const *lines, int num_lines) {
  int y = 0;

  if (display_dev == NULL || !display_initialized) {
    return;
  }

  cfb_framebuffer_clear(display_dev, false);

  for (int i = 0; i < num_lines && i < DISPLAY_MAX_LINES; i++) {
    if (lines[i] != NULL && lines[i][0] != '\0') {
      cfb_print(display_dev, lines[i], 0, y);
    }
    y += display_font_height;
  }

  cfb_framebuffer_finalize(display_dev);
}

/**
 * @brief Show startup banner while the application initializes
 */
void display_show_banner(void) {
  char lines[4][DISPLAY_LINE_SIZE];
  const char *ptrs[4];

  if (!display_initialized || display_dev == NULL) {
    return;
  }

  snprintk(lines[0], sizeof(lines[0]), "==========");
  snprintk(lines[1], sizeof(lines[1]), "RPi Speedo");
  snprintk(lines[2], sizeof(lines[2]), "v%d.%d",
           CONFIG_APP_VERSION_MAJOR, CONFIG_APP_VERSION_MINOR);
  snprintk(lines[3], sizeof(lines[3]), "==========");
  for (int i = 0; i < 4; i++) {
    ptrs[i] = lines[i];
  }

  display_print_lines(ptrs, 4);
}

/**
 * @brief Render application state to display
 * @implements REQ-SW-501, REQ-SW-502, REQ-SW-503, REQ-SW-504, REQ-SW-505,
 * REQ-SW-506, REQ-SW-507
 * @param button_state Pointer to button state
 * @param wheel_config Pointer to wheel configuration
 * @param runtime_state Pointer to runtime state
 * @param battery_state Pointer to battery state
 */
void display_render(const struct button_state *button_state,
                    const struct wheel_config *wheel_config,
                    const struct runtime_state *runtime_state,
                    const struct battery_state *battery_state) {
  char lines[4][DISPLAY_LINE_SIZE];
  const char *ptrs[4] = {lines[0], lines[1], lines[2], lines[3]};
  int speed_whole;
  unsigned int speed_frac;

  if (!display_initialized || display_dev == NULL) {
    return;
  }

  lines[3][0] = '\0';

  if (button_state->in_settings_mode) {
    snprintk(lines[0], sizeof(lines[0]), "=== SETTINGS ===");
    snprintk(lines[1], sizeof(lines[1]), "Wheel: %d cm",
             wheel_config->diameter_cm);
    snprintk(lines[2], sizeof(lines[2]), "Btn1 +1 Btn2 -1");
    snprintk(lines[3], sizeof(lines[3]), "Dbl-press B1 exit");
  } else {
    int val_whole;
    unsigned int val_frac;

    /* Line 1 is always a separator in normal mode */
    snprintk(lines[1], sizeof(lines[1]), "----------------");

    switch (button_state->display_page) {
    case DISPLAY_PAGE_AVG_SPEED:
      val_whole = (int)runtime_state->avg_speed_kmh;
      val_frac =
          (unsigned int)((runtime_state->avg_speed_kmh - val_whole) * 10.0f);
      if (val_frac > 9U) {
        val_frac = 9U;
      }
      snprintk(lines[0], sizeof(lines[0]), "Avg Speed");
      snprintk(lines[2], sizeof(lines[2]), "%d.%01u km/h", val_whole, val_frac);
      break;
    case DISPLAY_PAGE_DISTANCE:
      snprintk(lines[0], sizeof(lines[0]), "Distance");
      snprintk(lines[2], sizeof(lines[2]), "%u m",
               runtime_state->total_distance_m);
      break;
    case DISPLAY_PAGE_BATTERY:
      snprintk(lines[0], sizeof(lines[0]), "Battery");
      if (battery_state != NULL && battery_state->valid) {
        snprintk(lines[2], sizeof(lines[2]), "%d%%", battery_state->percentage);
      } else {
        snprintk(lines[2], sizeof(lines[2]), "N/A");
      }
      break;
    case DISPLAY_PAGE_SPEED:
    default:
      speed_whole = (int)runtime_state->last_speed_kmh;
      speed_frac =
          (unsigned int)((runtime_state->last_speed_kmh - speed_whole) * 10.0f);
      if (speed_frac > 9U) {
        speed_frac = 9U;
      }
      snprintk(lines[0], sizeof(lines[0]), "Speed");
      snprintk(lines[2], sizeof(lines[2]), "%d.%01u km/h", speed_whole,
               speed_frac);
      break;
    }
  }

  display_print_lines(ptrs, 4);

  /* Battery icon only on the battery page, on the last line */
  if (!button_state->in_settings_mode &&
      button_state->display_page == DISPLAY_PAGE_BATTERY &&
      battery_state != NULL && battery_state->valid) {
    draw_battery_icon(display_dev, BATTERY_ICON_X,
                      3 * display_font_height, battery_state->percentage);
  }
}

/**
 * @brief Check if display is available
 * @implements REQ-SW-509
 * @return true if display is available, false otherwise
 */
bool display_is_available(void) {
  return display_initialized && (display_dev != NULL);
}

uint8_t display_get_font_height(void) { return display_font_height; }

#else

int display_init(void) { return 0; }

void display_show_banner(void) {}

bool display_state_changed(const struct button_state *button_state,
			   const struct wheel_config *wheel_config,
			   const struct runtime_state *runtime_state,
			   const struct battery_state *battery_state)
{
	ARG_UNUSED(button_state);
	ARG_UNUSED(wheel_config);
	ARG_UNUSED(runtime_state);
	ARG_UNUSED(battery_state);
	return true;
}

void display_reset_snapshot(void) {}

void display_render(const struct button_state *button_state,
                    const struct wheel_config *wheel_config,
                    const struct runtime_state *runtime_state,
                    const struct battery_state *battery_state) {
  /* Display not enabled */
}

bool display_is_available(void) { return false; }

uint8_t display_get_font_height(void) { return 8; }

#endif /* IS_ENABLED(CONFIG_DISPLAY) && ... */
