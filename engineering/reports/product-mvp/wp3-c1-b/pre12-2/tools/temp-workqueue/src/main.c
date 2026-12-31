/* System workqueue regression for the real Zephyr temperature driver. */
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

static K_SEM_DEFINE(completed, 0, 1);
static int fetch_result = -999;
static void fetch_temperature(struct k_work *work)
{
    ARG_UNUSED(work);
    const struct device *dev = DEVICE_DT_GET(DT_NODELABEL(temp));
    printk("TEMP_WORKQUEUE_FETCH_START\n");
    fetch_result = device_is_ready(dev) ? sensor_sample_fetch(dev) : -1;
}
static void sentinel(struct k_work *work)
{
    ARG_UNUSED(work);
    k_sem_give(&completed);
}
K_WORK_DEFINE(fetch_work, fetch_temperature);
K_WORK_DEFINE(sentinel_work, sentinel);

int main(void)
{
    int first = k_work_submit(&fetch_work);
    int second = k_work_submit(&sentinel_work);
    int rc = k_sem_take(&completed, K_SECONDS(3));
    printk("TEMP_WORKQUEUE_RESULT fetch=%d sentinel=%d submit=%d,%d\n",
           fetch_result, rc == 0, first, second);
    return 0;
}
