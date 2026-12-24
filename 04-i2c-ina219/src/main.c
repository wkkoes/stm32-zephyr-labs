#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/printk.h>

#define TIME_INTERVAL_MS 50

#define LED0_NODE DT_ALIAS(led0)

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

static const struct gpio_dt_spec led0 = GPIO_DT_SPEC_GET(LED0_NODE, gpios);
static const struct device *ina = DEVICE_DT_GET(DT_NODELABEL(ina219));


int main(void)
{
    int ret;

    if(!device_is_ready(ina))
    {
        LOG_ERR("error initializing ina219 sensor");
        return -1;
    }

    if(!gpio_is_ready_dt(&led0))
    {
        LOG_ERR("LED device not ready");
        return -1;
    }

    ret = gpio_pin_configure_dt(&led0, GPIO_OUTPUT_INACTIVE);
    if(ret < 0)
    {
        LOG_ERR("error initializing LED device");
        return ret;
    }



    while(1)
    {
        ret = sensor_sample_fetch(ina);
        if(ret < 0)
        {
            LOG_WRN("i2c fetch failed (%d)", ret);
            k_msleep(1000);
            continue;
        }

        struct sensor_value voltage;
        struct sensor_value current;
        struct sensor_value power;

        sensor_channel_get(ina, SENSOR_CHAN_VOLTAGE, &voltage);
        sensor_channel_get(ina, SENSOR_CHAN_CURRENT, &current);
        sensor_channel_get(ina, SENSOR_CHAN_POWER, &power);

        double v = sensor_value_to_double(&voltage);             //[V]
        double m_a = sensor_value_to_double(&current) * 1000;    //[mA]
        double w = sensor_value_to_double(&power);               //[W]

        if(v >= 5.0f)
        {
            gpio_pin_toggle_dt(&led0);
        }
        
        else
        {
            gpio_pin_set_dt(&led0, 0);
        }
        
        printk("\rV: %6.3f V | I: %7.2f mA | P: %6.3f W\033[K", v, m_a, w);
        k_msleep(TIME_INTERVAL_MS);
    }
}