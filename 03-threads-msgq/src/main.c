#include <stdint.h>
#include <stdbool.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>

#define LED0_NODE DT_ALIAS(led0)
#define BUTTON_NODE DT_ALIAS(sw0)

#define DEBOUNCE_TIME_MS 50
#define BUTTON_PRESSED 1

#define LED_THREAD_STACK 1024
#define LED_THREAD_PRIORITY 5

#define MONITOR_THREAD_STACK 1024
#define MONITOR_THREAD_PRIORITY 6


static const struct gpio_dt_spec led0 = GPIO_DT_SPEC_GET(LED0_NODE, gpios);
static const struct gpio_dt_spec button = GPIO_DT_SPEC_GET(BUTTON_NODE, gpios);

static struct gpio_callback button_cb_data;
static struct k_work_delayable button_work;

LOG_MODULE_REGISTER(app, LOG_LEVEL_INF);

K_MUTEX_DEFINE(stats_mutex);

enum app_event_type{
    EV_BUTTON_PRESSED,
    EV_BUTTON_RELEASED
};

struct app_event {
    enum app_event_type type;
    int64_t timestamp_ms;
};

struct app_stats {
    enum app_event_type type;
    int64_t timestamp_ms;
};

static struct app_stats shared_stats = {
    .type = EV_BUTTON_RELEASED, 
    .timestamp_ms = 0
};


static const char *event_type_to_str(enum app_event_type type)
{
    switch(type)
    {
        case EV_BUTTON_PRESSED:
            return "BUTTON_PRESSED";
        
        case EV_BUTTON_RELEASED:
            return "BUTTON_RELEASED";

    }
    return "UNKNOWN";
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

    else
    {
        ev.type = EV_BUTTON_RELEASED;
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

    while(1)
    {
        if(k_msgq_get(&app_msgq, &ev, K_FOREVER) == 0)
        {
            if(ev.type == EV_BUTTON_PRESSED)
            {
                gpio_pin_set_dt(&led0, 1);
                LOG_INF("Button pressed at @ %lld ms", ev.timestamp_ms);

                k_mutex_lock(&stats_mutex, K_FOREVER);
                shared_stats.type = EV_BUTTON_PRESSED;
                shared_stats.timestamp_ms = ev.timestamp_ms;
                k_mutex_unlock(&stats_mutex);
            }

            else if(ev.type == EV_BUTTON_RELEASED)
            {
                gpio_pin_set_dt(&led0, 0);
                LOG_INF("Button released at @ %lld ms", ev.timestamp_ms);

                k_mutex_lock(&stats_mutex, K_FOREVER);
                shared_stats.type = EV_BUTTON_RELEASED;
                shared_stats.timestamp_ms = ev.timestamp_ms;
                k_mutex_unlock(&stats_mutex);
            }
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
        k_msleep(2000);

        struct app_stats snapshot;

        k_mutex_lock(&stats_mutex, K_FOREVER);
        
        snapshot = shared_stats;

        k_mutex_unlock(&stats_mutex);

        LOG_INF("Current State: %s at @ %lld ms", event_type_to_str(snapshot.type), snapshot.timestamp_ms);
    }

}
K_THREAD_DEFINE(monitor_thread, MONITOR_THREAD_STACK, monitor_thread_function, NULL, NULL, NULL, MONITOR_THREAD_PRIORITY, 0, 0);


void button_isr(const struct device *port, struct gpio_callback *cb, gpio_port_pins_t pins)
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
        LOG_ERR("[LED] error initializing gpio");
        return 0;
    }

    ret = gpio_pin_configure_dt(&led0, GPIO_OUTPUT_INACTIVE);
    if(ret < 0)
    {
        LOG_ERR("LED device not ready");
        return ret;
    }

    if(!gpio_is_ready_dt(&button))
    {
        LOG_ERR("[BUTTON] error initializing gpio");
        return 0;
    }

    ret = gpio_pin_configure_dt(&button, GPIO_INPUT);
    if(ret < 0)
    {
        LOG_ERR("Button device not ready");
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

    ret =  gpio_pin_interrupt_configure_dt(&button,GPIO_INT_EDGE_BOTH);
    if(ret != 0)
    {
        LOG_ERR("Error initializing button irq");
        return ret;
    }
    return 0;
}