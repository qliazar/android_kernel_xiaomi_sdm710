#ifndef _MSM_DEVFREQ_BOOST_H
#define _MSM_DEVFREQ_BOOST_H

#include <linux/devfreq.h>

#ifdef CONFIG_MSM_DEVFREQ_BOOST
void devfreq_register(struct devfreq *df);
unsigned long msm_devfreq_boost_freq_get(struct devfreq *df);
#else
static inline void devfreq_register(struct devfreq *df) { }
static inline unsigned long msm_devfreq_boost_freq_get(struct devfreq *df)
{
	return 0;
}
#endif

#endif /* _MSM_DEVFREQ_BOOST_H */
