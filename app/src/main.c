/*
 * STM32F429ZGT6 buzzer demo.
 *
 * The buzzer is described by the devicetree node aliased as `buzzer0`
 * (PC1, active buzzer driven through GPIO). The application only uses the
 * generic Zephyr buzzer API, so a PWM-based passive buzzer can be used later
 * by changing the devicetree, without touching this file.
 */

#include <zephyr/device.h>
#include <zephyr/drivers/buzzer.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(main, CONFIG_APP_LOG_LEVEL);

#define BUZZER_NODE DT_ALIAS(buzzer0)

BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(BUZZER_NODE),
	     "buzzer0 alias is missing or disabled in devicetree");

/* How long each beep lasts and how long to wait before the next one. */
#define BEEP_ON_MS       120U
#define BEEP_INTERVAL_MS 1500U

int main(void)
{
	const struct device *const buzzer = DEVICE_DT_GET(BUZZER_NODE);
	int ret;

	if (!device_is_ready(buzzer)) {
		LOG_ERR("Buzzer device %s is not ready", buzzer->name);
		return 0;
	}

	LOG_INF("Buzzer demo started: %u ms beep every %u ms",
		BEEP_ON_MS, BEEP_INTERVAL_MS);

	while (true) {
		/* Non-blocking: the driver turns the buzzer off after the duration. */
		ret = buzzer_beep(buzzer, BEEP_ON_MS);
		if (ret < 0) {
			LOG_ERR("Failed to start beep (%d)", ret);
		}

		k_sleep(K_MSEC(BEEP_INTERVAL_MS));
	}

	return 0;
}
