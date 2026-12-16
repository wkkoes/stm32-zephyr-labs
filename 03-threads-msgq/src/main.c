#include <stdint.h>
#include <stdbool.h>
#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>

#define LED0_NODE DT_ALIAS(led0)
#define BUTTON_NODE DT_ALIAS(sw0)

#define DEBOUNCE_TIME_MS 50
#define LED_SLOW_BLINK_TIME_MS 500
#define LED_FAST_BLINK_TIME_MS 50

#define BUTTON_PRESSED 1

#define LED_THREAD_STACK 1024
#define LED_THREAD_PRIORITY 5

#define MONITOR_THREAD_STACK 1024
#define MONITOR_THREAD_PRIORITY 6
#define MONITOR_THREAD_WAKE_UP_TIME_MS 2000


static const struct gpio_dt_spec led0 = GPIO_DT_SPEC_GET(LED0_NODE, gpios);
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(BUTTON_NODE, gpios);

static struct gpio_callback button_cb_data;
static struct k_work_delayable button_work;

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

K_MUTEX_DEFINE(stats_mutex);

enum app_event_type {
    EV_BUTTON_PRESSED,
    EV_BUTTON_RELEASED
};

enum led_mode {
    LED_MODE_OFF,
    LED_MODE_ON,
    LED_MODE_BLINK_SLOW,
    LED_MODE_BLINK_FAST,
    LED_MODE_COUNT
};

static k_timeout_t mode_to_timeout(enum led_mode mode)
{
    switch(mode)
    {
        case LED_MODE_OFF:
        case LED_MODE_ON:
            return K_FOREVER;

        case LED_MODE_BLINK_SLOW:
            return K_MSEC(LED_SLOW_BLINK_TIME_MS);

        case LED_MODE_BLINK_FAST:
            return K_MSEC(LED_FAST_BLINK_TIME_MS);

        default:
            return K_FOREVER;
    }
}


struct app_event {
    enum app_event_type type;
    int64_t timestamp_ms;
};

struct app_stats {
    enum led_mode mode;
    int64_t timestamp_ms;
    uint32_t press_count;
};

static struct app_stats shared_stats = {
    .mode = LED_MODE_OFF,
    .timestamp_ms = 0,
    .press_count = 0
};


static const char *led_mode_to_str(enum led_mode mode)
{
    switch(mode)
    {
        case LED_MODE_OFF:
            return "LED_OFF";
        
        case LED_MODE_ON:
            return "LED_ON";

        case LED_MODE_BLINK_SLOW:
            return "LED_SLOW";

        case LED_MODE_BLINK_FAST:
            return "LED_FAST";

        default:
            return "LED_UNKNOWN";
    }
}


K_MSGQ_DEFINE(app_msgq, sizeof(struct app_event), 10, 8);


static void button_work_handler(struct k_work *work)
{
    ARG_UNUSED(work);
    
    struct app_event ev;
    int ret;

    int val = gpio_pin_get_dt(&button);
    if(val < 0)
    {
        LOG_ERR("[BUTTON] error reading from gpio");
        return;
    }

    if(val == BUTTON_PRESSED)
    {
        ev.type = EV_BUTTON_PRESSED;
    }

    else if(val != BUTTON_PRESSED)
    {
        return;
    }
    
    ev.timestamp_ms = k_uptime_get();

     ret =  k_msgq_put(&app_msgq, &ev, K_NO_WAIT);
     if(ret != 0)
    {
        LOG_WRN("Queue is full, missed event (%d)", ret);
    }
}

static void led_thread_function(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    struct app_event ev;
    enum led_mode current_mode = LED_MODE_OFF;
    int ret;

    while(1)
    {
        ret = k_msgq_get(&app_msgq, &ev, mode_to_timeout(current_mode));
        if(ret == 0)
        {
            if(ev.type == EV_BUTTON_PRESSED)
            {
                current_mode = (current_mode + 1) % LED_MODE_COUNT;
                LOG_INF("Button pressed, switching to mode: %s", led_mode_to_str(current_mode));

                switch(current_mode)
                {
                    case LED_MODE_OFF:
                        gpio_pin_set_dt(&led0, 0);
                        break;

                    case LED_MODE_ON:
                    case LED_MODE_BLINK_SLOW:
                    case LED_MODE_BLINK_FAST:
                        gpio_pin_set_dt(&led0, 1);
                        break;

                    default:
                        gpio_pin_set_dt(&led0, 0);
                        break;
                }

                k_mutex_lock(&stats_mutex, K_FOREVER);
                shared_stats.mode = current_mode;
                shared_stats.timestamp_ms = ev.timestamp_ms;
                shared_stats.press_count++;
                k_mutex_unlock(&stats_mutex);
            }
        }
            
        else if(ret == -EAGAIN)
        {
            gpio_pin_toggle_dt(&led0);
        }
    }
}
K_THREAD_DEFINE(led_thread, LED_THREAD_STACK, led_thread_function, NULL, NULL, NULL, LED_THREAD_PRIORITY, 0, 0);


static void monitor_thread_function(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    while(1)
    {
        k_msleep(MONITOR_THREAD_WAKE_UP_TIME_MS);

        struct app_stats snapshot;

        k_mutex_lock(&stats_mutex, K_FOREVER);
        
        snapshot = shared_stats;

        k_mutex_unlock(&stats_mutex);

        LOG_INF("Current State: %s @ %lld ms, #%lu", led_mode_to_str(snapshot.mode), snapshot.timestamp_ms, (unsigned long)snapshot.press_count);
    }

}
K_THREAD_DEFINE(monitor_thread, MONITOR_THREAD_STACK, monitor_thread_function, NULL, NULL, NULL, MONITOR_THREAD_PRIORITY, 0, 0);


static void button_isr(const struct device *port, struct gpio_callback *cb, gpio_port_pins_t pins)
{
    ARG_UNUSED(port);
    ARG_UNUSED(cb); 
    ARG_UNUSED(pins);

    k_work_reschedule(&button_work, K_MSEC(DEBOUNCE_TIME_MS));
}


int main(void)
{
    int ret;
    if(!gpio_is_ready_dt(&led0))
    {
        LOG_ERR("LED device not ready");
        return -ENODEV;
    }

    ret = gpio_pin_configure_dt(&led0, GPIO_OUTPUT_INACTIVE);
    if(ret < 0)
    {
        LOG_ERR("[LED] error initializing gpio");
        return ret;
    }

    if(!gpio_is_ready_dt(&button))
    {
        LOG_ERR("Button device not ready");
        return -ENODEV;
    }

    ret = gpio_pin_configure_dt(&button, GPIO_INPUT);
    if(ret < 0)
    {
        LOG_ERR("[BUTTON] error initializing gpio");
        return ret;
    }
    
    k_work_init_delayable(&button_work, button_work_handler);

    gpio_init_callback(&button_cb_data, button_isr, BIT(button.pin));

    ret = gpio_add_callback_dt(&button, &button_cb_data);
    if(ret != 0)
    {
        LOG_ERR("Error initializing button callback");
        return ret;
    }

    ret =  gpio_pin_interrupt_configure_dt(&button,GPIO_INT_EDGE_TO_ACTIVE);
    if(ret != 0)
    {
        LOG_ERR("Error initializing button irq");
        return ret;
    }
    return 0;
}