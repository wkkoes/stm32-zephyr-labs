#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/display.h>
#include <zephyr/device.h>
#include <zephyr/display/cfb.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

static const struct device *ssd1306 = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));


int main(void)
{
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

    cfb_print(ssd1306, "HELLO", 32, 32);
    cfb_framebuffer_finalize(ssd1306);

    return 0;
}



