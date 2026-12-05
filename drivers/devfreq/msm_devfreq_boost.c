/* msm_devfreq_boost */
#include <linux/msm_devfreq_boost.h>
#include <linux/workqueue.h>
#include <linux/input.h>
#include <linux/slab.h>
#include <linux/atomic.h>
#include <linux/module.h>
#include "governor.h"

#define MSM_CPUBW_FREQ  3879
#define BOOST_DURATION 80

static atomic_t is_boost = ATOMIC_INIT(0);
static int is_enabled = 1;
module_param(is_enabled, int, 0644);
static u64 touch_ns;

static struct devfreq *msm_cpubw_df;
static struct work_struct boost;
static struct delayed_work uboost;

void devfreq_register(struct devfreq *df) {
    if (!df || !df->dev.parent)
        return;

    if (strstr(dev_name(df->dev.parent), "cpubw"))
        msm_cpubw_df = df;
}

unsigned long msm_devfreq_boost_freq_get(struct devfreq *df) {
    if (is_enabled) {
        if (!msm_cpubw_df || df != msm_cpubw_df || !atomic_read(&is_boost))
            return 0;

        return MSM_CPUBW_FREQ;
    }
    else 
        return 0;
}
    

static void update_cpubw(void) {
    if (!msm_cpubw_df)
        return;
    mutex_lock(&msm_cpubw_df->lock);
    update_devfreq(msm_cpubw_df);
    mutex_unlock(&msm_cpubw_df->lock);    
}

static void sboost_work(struct work_struct *work) {
    if (!atomic_read(&is_boost)) {
        atomic_set(&is_boost, 1);
        update_cpubw();
    }
    mod_delayed_work(system_power_efficient_wq, &uboost, msecs_to_jiffies(BOOST_DURATION));
}

static void uboost_work(struct work_struct *work) {
    if (atomic_read(&is_boost)) {
        atomic_set(&is_boost, 0);
        update_cpubw();
    }
}

static void touch_input(struct input_handle *handle, unsigned int type, unsigned int code, int value) {
    if (is_enabled) {
        u64 now;

        if (type == EV_KEY && value == 0)
            return;

        now = ktime_get_ns();

        if (now - touch_ns < 25 * NSEC_PER_MSEC)
            return;

        touch_ns = now;

        queue_work(system_power_efficient_wq, &boost);
    }
    
}

static int touch_con(struct input_handler *handler, struct input_dev *dev, const struct input_device_id *id) {
    struct input_handle *handle;
    int err;

    handle = kzalloc(sizeof(*handle), GFP_KERNEL);
    if (!handle)
        return -ENOMEM;

    handle->dev = dev;
    handle->handler = handler;
    handle->name = "msm_devfreq_boost";

    if ((err = input_register_handle(handle)))
        goto err_free;
    if ((err = input_open_device(handle)))
        goto err_unreg;

    return 0;

err_unreg:
    input_unregister_handle(handle);
err_free:
    kfree(handle);
    return err;        
}

static void touch_remove(struct input_handle *handle) {
    input_close_device(handle);
    input_unregister_handle(handle);
    kfree(handle);
}

static const struct input_device_id touch_ids[] = {
    { .flags = INPUT_DEVICE_ID_MATCH_EVBIT, .evbit = { BIT_MASK(EV_ABS) } },
    { .flags = INPUT_DEVICE_ID_MATCH_EVBIT, .evbit = { BIT_MASK(EV_KEY) } },
    { },
};

static struct input_handler touch_handler = {
    .event = touch_input,
    .connect = touch_con,
    .disconnect = touch_remove,
    .name = "msm_devfreq_boost",
    .id_table = touch_ids,
};

static int __init msm_devfreq_boost_init(void) {
    INIT_WORK(&boost, sboost_work);
    INIT_DELAYED_WORK(&uboost, uboost_work);

    return input_register_handler(&touch_handler);
}
late_initcall(msm_devfreq_boost_init);
