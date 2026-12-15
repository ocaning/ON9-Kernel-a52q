/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __KGSL_WORK_PERIOD_H
#define __KGSL_WORK_PERIOD_H

#include <linux/types.h>

struct kgsl_work_period;

struct kgsl_work_period *kgsl_work_period_get(uid_t uid);
void kgsl_work_period_put(struct kgsl_work_period *wp);
void kgsl_work_period_add(struct kgsl_work_period *wp, u64 ticks);

#endif
