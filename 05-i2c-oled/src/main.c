#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/display.h>
#include <zephyr/device.h>
#include <zephyr/display/cfb.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/printk.h>


#define TIME_INTERVAL_MS 250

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
    k_msleep(2000);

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

        char voltage_buff[16];
        char current_buff[16];
        char power_buff[16];

        snprintk(voltage_buff, sizeof(voltage_buff), "V: %6.2f V", v);
        snprintk(current_buff, sizeof(current_buff), "I: %6.2f mA", m_a);
        snprintk(power_buff,   sizeof(power_buff),   "P: %6.2f W", w);

        cfb_framebuffer_clear(ssd1306, false);
        
        cfb_print(ssd1306, voltage_buff, 0, 0);
        cfb_print(ssd1306, current_buff, 0, 16);
        cfb_print(ssd1306, power_buff, 0, 32);
        
        cfb_framebuffer_finalize(ssd1306);


        printk("\rV: %6.3f V | I: %7.2f mA | P: %6.3f W\033[K", v, m_a, w);
        k_msleep(TIME_INTERVAL_MS);
    }

}



