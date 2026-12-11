/*
 * battery.h - Battery monitoring module interface
 *
 * Handles ADC-based battery voltage monitoring and percentage calculation.
 */

#ifndef BATTERY_H
#define BATTERY_H

#include "app.h"
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/adc.h>
#include <stdbool.h>

/**
 * @brief Initialize battery ADC
 * @return 0 on success, negative errno on failure
 */
__must_check int battery_init(void);

/**
 * @brief Start an asynchronous battery ADC read
 *
 * Initiates a non-blocking ADC conversion. Use battery_read_done() to
 * poll for completion, then battery_finish_read() to process the result.
 *
 * @return 0 on success, -EBUSY if a read is already in progress,
 *         negative errno on failure
 */
__must_check int battery_start_read(void);

/**
 * @brief Check if the asynchronous ADC read has completed (non-blocking)
 * @return true if the conversion finished, false if still in progress
 */
bool battery_read_done(void);

/**
 * @brief Process the completed ADC result and update battery state
 * @param battery_state Pointer to battery state structure to update
 * @return 0 on success, negative errno on failure
 */
__must_check int battery_finish_read(struct battery_state *battery_state);

/**
 * @brief Convert ADC value to battery voltage
 * @param adc_value Raw ADC value (12-bit)
 * @return Battery voltage in volts
 */
float battery_adc_to_voltage(int16_t adc_value);

/**
 * @brief Convert battery voltage to percentage
 * @param voltage Battery voltage in volts
 * @return Percentage (0-100)
 */
int battery_voltage_to_percentage(float voltage);

#endif /* BATTERY_H */
