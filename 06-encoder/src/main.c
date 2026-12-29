#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>

#define LED_NODE DT_ALIAS(led0)

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED_NODE, gpios);

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

static int32_t enc_pos = 0;
static void input_cb(struct input_event *evt, void *user_data)
{
    ARG_UNUSED(user_data);

    switch(evt->type)
    {
        case INPUT_EV_REL:
            if(evt->code == INPUT_REL_WHEEL)
            {
                enc_pos += evt->value;
                LOG_INF("Rotate: %+d | Position: %d", evt->value, enc_pos);
            }
            break;

        case INPUT_EV_KEY:
            if(evt->value == 1)
            {
                if(evt->code == INPUT_KEY_1)
                {
                    gpio_pin_toggle_dt(&led);
                    LOG_INF("short click, LED toggled");
                }

                else if(evt->code == INPUT_KEY_2)
                {
                    gpio_pin_set_dt(&led, 0);
                    enc_pos = 0;
                    LOG_INF("long press, position & led reset");
                }
            }
            break;

        default:
            break;
    }
}

INPUT_CALLBACK_DEFINE(NULL, input_cb, NULL);

int main(void)
{
    if(!gpio_is_ready_dt(&led))
    {
        LOG_ERR("LED device not ready");
        return -1;
    }

    int ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    if(ret < 0)
    {
        LOG_ERR("error initializing LED device");
        return ret;
    }


    LOG_INF("Encoder ready");
    return 0;
}