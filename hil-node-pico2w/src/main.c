#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/util/queue.h"
#include "hardware/clocks.h"
#include "hardware/irq.h"
#include "can2040.h"

#define CAN_PIO_NUM   0
#define CAN_BITRATE   500000
#define CAN_TX_GPIO   19   
#define CAN_RX_GPIO   18   

static struct can2040 cbus;
static queue_t rx_queue;

static void can2040_cb(struct can2040 *cd, uint32_t notify, struct can2040_msg *msg)
{
    (void)cd;

    if (notify == CAN2040_NOTIFY_RX) {
        queue_try_add(&rx_queue, msg);
    }
}

static void pio0_irq_handler(void)
{
    can2040_pio_irq_handler(&cbus);
}

static void canbus_init(void)
{
    uint32_t sys_clock = clock_get_hz(clk_sys);

    can2040_setup(&cbus, CAN_PIO_NUM);
    can2040_callback_config(&cbus, can2040_cb);

    irq_set_exclusive_handler(PIO0_IRQ_0, pio0_irq_handler);
    irq_set_priority(PIO0_IRQ_0, 1);
    irq_set_enabled(PIO0_IRQ_0, true);

    can2040_start(&cbus, sys_clock, CAN_BITRATE, CAN_RX_GPIO, CAN_TX_GPIO);
}

int main(void)
{
    stdio_init_all();
    queue_init(&rx_queue, sizeof(struct can2040_msg), 16);
    canbus_init();

    sleep_ms(1500);
    printf("Pico 2W CAN ready @ %d bps (TX=GP%d, RX=GP%d)\n",
           CAN_BITRATE, CAN_TX_GPIO, CAN_RX_GPIO);

    struct can2040_msg rx_msg;

    while (true) {
        if (queue_try_remove(&rx_queue, &rx_msg)) {
            printf("RX id=0x%03x dlc=%u data=[0x%02x, %u]\n",
                   (unsigned)(rx_msg.id & 0x7FF),
                   (unsigned)rx_msg.dlc,
                   rx_msg.data[0],
                   rx_msg.data[1]);

            struct can2040_msg tx_msg = rx_msg;
            tx_msg.data[0] = 0x55;

            int ret = can2040_transmit(&cbus, &tx_msg);
            if (ret < 0) {
                printf("TX failed (%d)\n", ret);
            }
        }
        tight_loop_contents();
    }
}