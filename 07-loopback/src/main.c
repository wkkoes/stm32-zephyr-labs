#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/can.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

static const struct device *const can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

CAN_MSGQ_DEFINE(rx_msgq, 8);



int main(void)
{
    if(!device_is_ready(can_dev))
    {
        LOG_ERR("CAN device not ready");
        return -ENODEV;
    }

    int ret = can_set_mode(can_dev, CAN_MODE_LOOPBACK);
    if(ret != 0)
    {
        LOG_ERR("error settling up can mode");
        return ret;
    }

    can_start(can_dev);

    const struct can_filter filter = {
        .id = 0x123,
        .mask = CAN_STD_ID_MASK,
        .flags = 0,
    };

    int filter_id = can_add_rx_filter_msgq(can_dev, &rx_msgq, &filter);
    if(filter_id < 0)
    {
        LOG_ERR("error initializing rx filter");
        return filter_id;
    }

    uint8_t counter = 0;

    while(1)
    { 
        struct can_frame tx_frame = { .id = (counter % 2 == 0) ? 0x123 : 0x777, .dlc = 2, .flags = 0, .data = {0xAA, counter}};

        int ret = can_send(can_dev, &tx_frame, K_MSEC(100), NULL, NULL);
        if(ret != 0)
        {
            LOG_ERR("TX failed (%d)", ret);
            k_msleep(1000);
            continue;
        }

        struct can_frame rx_frame;
        ret = k_msgq_get(&rx_msgq, &rx_frame, K_MSEC(100));
        if(ret == 0)
        {
            LOG_INF("RX id=0x%03x dlc=%d data =[0x%02x, %u]", rx_frame.id, rx_frame.dlc, rx_frame.data[0], rx_frame.data[1]);
        }
        else 
        {
            LOG_WRN("RX timeout (%d)", ret);
        }

        counter++;
        k_msleep(1000);

    }
}