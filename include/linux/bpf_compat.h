/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Helpers of newer kernels that the eBPF core uses.
 *
 * Kept in one place, and only visible to eBPF files, so the rest of the
 * stock tree does not have to change for them.
 */
#ifndef _LINUX_BPF_COMPAT_H
#define _LINUX_BPF_COMPAT_H

#include <linux/atomic.h>
#include <linux/compiler.h>
#include <linux/capability.h>
#include <linux/cryptohash.h>
#include <linux/kernel.h>
#include <linux/list.h>
#include <linux/lockdep.h>
#include <linux/mm.h>
#include <linux/preempt.h>
#include <linux/rcupdate.h>
#include <linux/timekeeping.h>

/* only a debug check (CONFIG_DEBUG_ATOMIC_SLEEP) in newer kernels */
#ifndef cant_sleep
#define cant_sleep()		do { } while (0)
#endif

#ifndef U32_MIN
#define U32_MIN			((u32)0)
#endif

/* returns the old value, like atomic64_fetch_add_unless() */
#ifndef atomic64_fetch_add_unless
#define atomic64_fetch_add_unless(v, a, u) ___atomic_add_unless(v, a, u, 64)
#endif

#ifndef sizeof_field
#define sizeof_field(type, member)	FIELD_SIZEOF(type, member)
#endif

#if !defined(CONFIG_LOCKDEP) && !defined(lockdep_is_held)
#define lockdep_is_held(lock)	1
#endif

#ifndef rcu_replace_pointer
#define rcu_replace_pointer(rcu_ptr, ptr, c)				\
({									\
	typeof(ptr) __tmp = rcu_dereference_protected((rcu_ptr), (c));	\
	rcu_assign_pointer((rcu_ptr), (ptr));				\
	__tmp;								\
})
#endif

static inline int hlist_unhashed_lockless(const struct hlist_node *h)
{
	return !READ_ONCE(h->pprev);
}

static inline void *kvcalloc(size_t n, size_t size, gfp_t flags)
{
	return kvmalloc_array(n, size, flags | __GFP_ZERO);
}

static inline u64 ktime_get_coarse_ns(void)
{
	struct timespec64 ts = get_monotonic_coarse64();

	return timespec64_to_ns(&ts);
}

static inline u64 ktime_get_boottime_ns(void)
{
	return ktime_get_boot_ns();
}

#define SHA1_DIGEST_WORDS	SHA_DIGEST_WORDS
#define SHA1_BLOCK_SIZE		SHA_MESSAGE_BYTES
#define SHA1_WORKSPACE_WORDS	SHA_WORKSPACE_WORDS
#define sha1_init(buf)		sha_init(buf)
#define sha1_transform(digest, data, w)	sha_transform(digest, data, w)

/* 4.14 hides kernel addresses with %pK; be as strict as kptr_restrict=1 */
static inline bool kallsyms_show_value(const struct cred *cred)
{
	return capable(CAP_SYSLOG);
}

/*
 * 4.14 arm64 only makes the vmalloc alias read-only, never the linear map,
 * and vfree() drops that alias. There is no permission to reset.
 */
static inline void set_vm_flush_reset_perms(void *addr)
{
}

#endif /* _LINUX_BPF_COMPAT_H */
