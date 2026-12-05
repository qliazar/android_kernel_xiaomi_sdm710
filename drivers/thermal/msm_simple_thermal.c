/* msm_simple_thermal */
#include <linux/module.h>
#include <linux/init.h>
#include <linux/workqueue.h>
#include <linux/thermal.h>
#include <linux/cpufreq.h>
#include <linux/cpu.h>
#include <linux/atomic.h>

#define THERMAL_SENSOR_NAME "cpu0-gold-usr"
#define POLL_INTERVAL_MS 1000
#define KRYO_MAX_THROTTLE_FREQ 1996800
#define LP_MAX_THROTTLE_FREQ 1516800
static int max_temp =  75000;
static int min_temp =  70000;
module_param(max_temp, int , 0644);
module_param(min_temp, int , 0644);

static atomic_t is_throttle = ATOMIC_INIT(0);
static struct delayed_work msm_timer;
static struct thermal_zone_device *msm_device = NULL;
static struct notifier_block cpu_notify;

static int status = 0;
module_param(status, int, 0644);

static void update_cpus(void) {
    get_online_cpus();

    if (cpu_online(0))
        cpufreq_update_policy(0);

    if (cpu_online(6))
        cpufreq_update_policy(6);

    put_online_cpus();
}

static void msm_temp_check(struct work_struct *work) {
    int temp;
    int ret;

    if (msm_device == NULL) {
        msm_device = thermal_zone_get_zone_by_name(THERMAL_SENSOR_NAME);
        if (IS_ERR(msm_device)) {
            msm_device = NULL;
            goto reschedule;
        }
    }
    
    ret = thermal_zone_get_temp(msm_device, &temp);

    if (ret)
        goto reschedule;

    if (!atomic_read(&is_throttle) && temp >= max_temp) {
        atomic_set(&is_throttle, 1);
        update_cpus();
    }

    else if (atomic_read(&is_throttle) && temp <= min_temp) {
        atomic_set(&is_throttle, 0);
        update_cpus();
    }
  
reschedule:    
    mod_delayed_work(system_power_efficient_wq, &msm_timer, msecs_to_jiffies(POLL_INTERVAL_MS));
}   

static int msm_cpu_notifier(struct notifier_block *nb, unsigned long val, void *data) {

    struct cpufreq_policy *policy = data;
    unsigned int throttle_freq;

    if (val != CPUFREQ_ADJUST)
        return NOTIFY_OK;

    if (!atomic_read(&is_throttle))
        return NOTIFY_OK;

    throttle_freq = (policy->cpu < 6) ? LP_MAX_THROTTLE_FREQ : KRYO_MAX_THROTTLE_FREQ;

    if (policy->max > throttle_freq)
        cpufreq_verify_within_limits(policy, policy->cpuinfo.min_freq, throttle_freq);

    return NOTIFY_OK;
}

static int __init msm_simple_thermal_init(void) {
    status = 1;
    INIT_DELAYED_WORK(&msm_timer, msm_temp_check);
    mod_delayed_work(system_power_efficient_wq, &msm_timer, msecs_to_jiffies(5000));
    cpu_notify.notifier_call = msm_cpu_notifier;
    cpufreq_register_notifier(&cpu_notify, CPUFREQ_POLICY_NOTIFIER); 
    return 0;
}
late_initcall(msm_simple_thermal_init);
MODULE_LICENSE("GPL");