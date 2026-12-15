/* SPDX-License-Identifier: GPL-2.0 */
/*
 * RCU Tasks Trace only protects sleepable eBPF programs. None of the program
 * types enabled here can be sleepable, so plain RCU is the same protection.
 */
#ifndef __LINUX_RCUPDATE_TRACE_H
#define __LINUX_RCUPDATE_TRACE_H

#include <linux/rcupdate.h>

static inline int rcu_read_lock_trace_held(void)
{
	return rcu_read_lock_held();
}

static inline void rcu_read_lock_trace(void)
{
	rcu_read_lock();
}

static inline void rcu_read_unlock_trace(void)
{
	rcu_read_unlock();
}

static inline void call_rcu_tasks_trace(struct rcu_head *rhp, rcu_callback_t func)
{
	call_rcu(rhp, func);
}

static inline void synchronize_rcu_tasks_trace(void)
{
	synchronize_rcu();
}

static inline void rcu_barrier_tasks_trace(void)
{
	rcu_barrier();
}

#endif /* __LINUX_RCUPDATE_TRACE_H */
