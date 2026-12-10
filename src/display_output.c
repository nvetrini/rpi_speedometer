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
  return 0;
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

static void display_print_lines(const char *line1, const char *line2,
                                const char *line3, const char *line4) {
  int y = 0;

  if (display_dev == NULL || !display_initialized) {
    return;
  }

  cfb_framebuffer_clear(display_dev, false);

  if (line1 != NULL) {
    cfb_print(display_dev, line1, 0, y);
  }
  y += display_font_height;

  if (line2 != NULL) {
    cfb_print(display_dev, line2, 0, y);
  }
  y += display_font_height;

  if (line3 != NULL) {
    cfb_print(display_dev, line3, 0, y);
  }
  y += display_font_height;

  if (line4 != NULL) {
    cfb_print(display_dev, line4, 0, y);
  }

  cfb_framebuffer_finalize(display_dev);
}

/**
 * @brief Show startup banner while the application initializes
 */
void display_show_banner(void) {
  char line1[DISPLAY_LINE_SIZE];
  char line2[DISPLAY_LINE_SIZE];
  char line3[DISPLAY_LINE_SIZE];
  char line4[DISPLAY_LINE_SIZE];

  if (!display_initialized || display_dev == NULL) {
    return;
  }

  snprintk(line1, sizeof(line1), "==========");
  snprintk(line2, sizeof(line2), "RPi Speedo");
  snprintk(line3, sizeof(line3), "v%d.%d",
           CONFIG_APP_VERSION_MAJOR, CONFIG_APP_VERSION_MINOR);
  snprintk(line4, sizeof(line4), "==========");

  display_print_lines(line1, line2, line3, line4);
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
  char line1[DISPLAY_LINE_SIZE];
  char line2[DISPLAY_LINE_SIZE];
  char line3[DISPLAY_LINE_SIZE];
  char line4[DISPLAY_LINE_SIZE];
  int speed_whole;
  unsigned int speed_frac;

  if (!display_initialized || display_dev == NULL) {
    return;
  }

  if (button_state->in_settings_mode) {
    snprintk(line1, sizeof(line1), "=== SETTINGS ===");
    snprintk(line2, sizeof(line2), "Wheel: %d cm", wheel_config->diameter_cm);
    snprintk(line3, sizeof(line3), "Btn1 +1  Btn2 -1");
    snprintk(line4, sizeof(line4), "Dbl-press B1 exit");
  } else {
    int val_whole;
    unsigned int val_frac;

    line3[0] = '\0';
    if (battery_state == NULL || !battery_state->valid) {
      snprintk(line4, sizeof(line4), "BAT: N/A");
    } else {
      line4[0] = '\0';
    }

    switch (button_state->display_page) {
    case DISPLAY_PAGE_AVG_SPEED:
      val_whole = (int)runtime_state->avg_speed_kmh;
      val_frac =
          (unsigned int)((runtime_state->avg_speed_kmh - val_whole) * 10.0f);
      if (val_frac > 9U) {
        val_frac = 9U;
      }
      snprintk(line1, sizeof(line1), "Avg Speed");
      snprintk(line2, sizeof(line2), "%d.%01u km/h", val_whole, val_frac);
      break;
    case DISPLAY_PAGE_DISTANCE:
      snprintk(line1, sizeof(line1), "Distance");
      snprintk(line2, sizeof(line2), "%u m", runtime_state->total_distance_m);
      break;
    case DISPLAY_PAGE_BATTERY:
      snprintk(line1, sizeof(line1), "Battery");
      if (battery_state != NULL && battery_state->valid) {
        snprintk(line2, sizeof(line2), "%d%%", battery_state->percentage);
      } else {
        snprintk(line2, sizeof(line2), "N/A");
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
      snprintk(line1, sizeof(line1), "Speed");
      snprintk(line2, sizeof(line2), "%d.%01u km/h", speed_whole, speed_frac);
      break;
    }
  }

  display_print_lines(line1, line2, line3, line4);

  if (!button_state->in_settings_mode && battery_state != NULL &&
      battery_state->valid) {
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

void display_render(const struct button_state *button_state,
                    const struct wheel_config *wheel_config,
                    const struct runtime_state *runtime_state,
                    const struct battery_state *battery_state) {
  /* Display not enabled */
}

bool display_is_available(void) { return false; }

uint8_t display_get_font_height(void) { return 8; }

#endif /* IS_ENABLED(CONFIG_DISPLAY) && ... */
