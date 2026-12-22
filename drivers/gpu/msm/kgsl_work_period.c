// SPDX-License-Identifier: GPL-2.0-only
/*
 * Per-application GPU time for the power/gpu_work_period event.
 *
 * Finished work is added up per uid and reported at a fixed interval while the
 * GPU is in use. All applications share the same period boundaries, so the
 * periods of one uid never overlap and are reported in order.
 */

#include <linux/cred.h>
#include <linux/ktime.h>
#include <linux/list.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>

#include "kgsl_work_period.h"

#define CREATE_TRACE_POINTS
#include "kgsl_power_trace.h"

/* A period may last one second at most. Leave room for a late worker. */
#define KGSL_WORK_PERIOD_MS 800

struct kgsl_work_period {
	struct list_head node;
	uid_t uid;
	unsigned int refs;
	/* GPU time since the last report */
	u64 active_ns;
};

/* Protects everything below and all counters */
static DEFINE_SPINLOCK(work_period_lock);
static LIST_HEAD(work_periods);
static u64 period_begin;
static u64 period_end;
static bool period_open;

static void kgsl_work_period_report(struct work_struct *work)
{
	struct kgsl_work_period *period, *tmp;
	u64 begin, end;

	spin_lock(&work_period_lock);

	end = ktime_get_raw_ns();
	begin = max_t(u64, period_begin, end - NSEC_PER_SEC);

	list_for_each_entry_safe(period, tmp, &work_periods, node) {
		if (period->active_ns) {
			trace_gpu_work_period(0, period->uid, begin, end,
				min_t(u64, period->active_ns, end - begin));
			period->active_ns = 0;
		}

		if (!period->refs) {
			list_del(&period->node);
			kfree(period);
		}
	}

	period_end = end;
	period_open = false;

	spin_unlock(&work_period_lock);
}

static DECLARE_DELAYED_WORK(work_period_work, kgsl_work_period_report);

struct kgsl_work_period *kgsl_work_period_get(void)
{
	uid_t uid = from_kuid(&init_user_ns, current_uid());
	struct kgsl_work_period *period, *new;

	new = kzalloc(sizeof(*new), GFP_KERNEL);

	spin_lock(&work_period_lock);

	list_for_each_entry(period, &work_periods, node) {
		if (period->uid == uid)
			goto found;
	}

	period = new;
	new = NULL;
	if (!period)
		goto out;

	period->uid = uid;
	list_add_tail(&period->node, &work_periods);
found:
	period->refs++;
out:
	spin_unlock(&work_period_lock);
	kfree(new);

	return period;
}

void kgsl_work_period_put(struct kgsl_work_period *period)
{
	if (!period)
		return;

	spin_lock(&work_period_lock);

	/* Time that was not reported yet is still due, see the worker */
	if (!--period->refs && !period->active_ns) {
		list_del(&period->node);
		kfree(period);
	}

	spin_unlock(&work_period_lock);
}

void kgsl_work_period_update(struct kgsl_work_period *period, u64 active_ns)
{
	if (!period || !active_ns || !trace_gpu_work_period_enabled())
		return;

	spin_lock(&work_period_lock);

	period->active_ns += active_ns;

	if (!period_open) {
		u64 now = ktime_get_raw_ns();

		/* The work already ran, so start the period before it */
		period_begin = max_t(u64, period_end,
			now - min_t(u64, active_ns, now));
		period_open = true;
		queue_delayed_work(system_power_efficient_wq,
			&work_period_work,
			msecs_to_jiffies(KGSL_WORK_PERIOD_MS));
	}

	spin_unlock(&work_period_lock);
}
