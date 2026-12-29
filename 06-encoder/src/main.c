#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>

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
            if((evt->code == INPUT_KEY_ENTER) && (evt->value == 1))
            {
                enc_pos = 0;
                LOG_INF("Button clicked, position reset");
            }
            break;

        default:
            break;
    }
}

INPUT_CALLBACK_DEFINE(NULL, input_cb, NULL);

int main(void)
{
    LOG_INF("Encoder ready");
    return 0;
}