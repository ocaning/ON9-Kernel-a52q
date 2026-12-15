// SPDX-License-Identifier: GPL-2.0
/*
 * GPU time per application, reported to Android with power:gpu_work_period.
 *
 * A period opens with the first command that retires after an idle phase and
 * is reported WORK_PERIOD_MS later.  There is no timer while the GPU is idle
 * and nothing is accounted while nobody listens to the event.
 */
#include <linux/kernel.h>
#include <linux/ktime.h>
#include <linux/list.h>
#include <linux/math64.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>

#include "kgsl_trace_power.h"
#include "kgsl_work_period.h"

#define WORK_PERIOD_GPU_ID	1

/*
 * Android wants periods of one second at most.  A period starts up to
 * WORK_PERIOD_LEAD_NS before the retire that opens it, the rest is room for a
 * late worker.
 */
#define WORK_PERIOD_MS		800
#define WORK_PERIOD_LEAD_NS	(100 * NSEC_PER_MSEC)

/* the always on counter runs at 19.2 MHz */
#define TICKS_PER_SEC		19200000

struct kgsl_work_period {
	struct list_head node;
	uid_t uid;
	/* open processes of this uid, plus one while ticks is not zero */
	unsigned int refs;
	u64 ticks;
};

static LIST_HEAD(periods);
/* protects everything below and the members of struct kgsl_work_period */
static DEFINE_SPINLOCK(periods_lock);
static bool period_open;
static u64 period_begin;
static u64 period_end;

static u64 ticks_to_ns(u64 ticks)
{
	return div_u64(ticks * 10000, 192);
}

static void work_period_put_locked(struct kgsl_work_period *wp)
{
	if (--wp->refs)
		return;

	list_del(&wp->node);
	kfree(wp);
}

static void work_period_report(struct work_struct *work)
{
	struct kgsl_work_period *wp, *tmp;

	spin_lock(&periods_lock);
	period_end = min_t(u64, ktime_get_ns(), period_begin + NSEC_PER_SEC);

	list_for_each_entry_safe(wp, tmp, &periods, node) {
		if (!wp->ticks)
			continue;

		trace_gpu_work_period(WORK_PERIOD_GPU_ID, wp->uid,
			period_begin, period_end,
			min(ticks_to_ns(wp->ticks), period_end - period_begin));
		wp->ticks = 0;
		work_period_put_locked(wp);
	}

	period_open = false;
	spin_unlock(&periods_lock);
}

static DECLARE_DELAYED_WORK(period_work, work_period_report);

/* All processes of a uid share one entry.  Returns NULL without memory. */
struct kgsl_work_period *kgsl_work_period_get(uid_t uid)
{
	struct kgsl_work_period *wp, *new;

	new = kzalloc(sizeof(*new), GFP_KERNEL);

	spin_lock(&periods_lock);
	list_for_each_entry(wp, &periods, node) {
		if (wp->uid == uid) {
			wp->refs++;
			spin_unlock(&periods_lock);
			kfree(new);
			return wp;
		}
	}

	if (new) {
		new->uid = uid;
		new->refs = 1;
		list_add(&new->node, &periods);
	}
	spin_unlock(&periods_lock);

	return new;
}

void kgsl_work_period_put(struct kgsl_work_period *wp)
{
	if (!wp)
		return;

	spin_lock(&periods_lock);
	work_period_put_locked(wp);
	spin_unlock(&periods_lock);
}

/* A command of this application retired after ticks of GPU time */
void kgsl_work_period_add(struct kgsl_work_period *wp, u64 ticks)
{
	u64 now, lead;

	if (!trace_gpu_work_period_enabled() || !wp || !ticks)
		return;

	/* longer than a period can only be a broken measurement */
	ticks = min_t(u64, ticks, TICKS_PER_SEC);
	lead = min_t(u64, ticks_to_ns(ticks), WORK_PERIOD_LEAD_NS);
	now = ktime_get_ns();

	spin_lock(&periods_lock);
	if (!period_open) {
		period_open = true;
		/* periods must not overlap */
		period_begin = max(now - lead, period_end);
		queue_delayed_work(system_power_efficient_wq, &period_work,
				msecs_to_jiffies(WORK_PERIOD_MS));
	}
	if (!wp->ticks)
		wp->refs++;
	wp->ticks += ticks;
	spin_unlock(&periods_lock);
}
