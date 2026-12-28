#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/display.h>
#include <zephyr/device.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/printk.h>

#define TIME_INTERVAL_MS 50

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

static const struct device *ssd1306 = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static const struct device *ina219 = DEVICE_DT_GET(DT_NODELABEL(ina219));


int main(void)
{
    if(!device_is_ready(ina219))
    {
        LOG_ERR("error initializing ina219 sensor");
        return -1;
    }

    if(!device_is_ready(ssd1306))
    {
    LOG_ERR("OLED device not ready");
    return -1;
    }

    int ret = cfb_framebuffer_init(ssd1306);
    if(ret != 0)
    {
        LOG_ERR("error initializing cfb buffer");
        return ret;
    }

    display_blanking_off(ssd1306);
    cfb_framebuffer_set_font(ssd1306, 0);
    cfb_framebuffer_clear(ssd1306, true);

    cfb_print(ssd1306, "OLED+ina219", 0, 16);
    cfb_framebuffer_finalize(ssd1306);

    while(1)
    {
        int ret = sensor_sample_fetch(ina219);
        if(ret != 0)
        {
            LOG_ERR("i2c fetch failded (%d)", ret);
            k_msleep(1000);
            continue;
        }

        struct sensor_value voltage;
        struct sensor_value current;
        struct sensor_value power;

        sensor_channel_get(ina219, SENSOR_CHAN_VOLTAGE, &voltage);
        sensor_channel_get(ina219, SENSOR_CHAN_CURRENT, &current);
        sensor_channel_get(ina219, SENSOR_CHAN_POWER, &power);

        double v = sensor_value_to_double(&voltage);             //[V]
        double m_a = sensor_value_to_double(&current) * 1000;    //[mA]
        double w = sensor_value_to_double(&power);               //[W]

        printk("\rV: %6.3f V | I: %7.2f mA | P: %6.3f W\033[K", v, m_a, w);
        k_msleep(TIME_INTERVAL_MS);
    }

}



