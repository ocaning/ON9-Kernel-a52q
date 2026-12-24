/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ON9 cloak - hide the on-device root directory (/data/adb) from unprivileged
 * application processes. Written from scratch for ON9.
 * The VFS call sites only need this tiny predicate; all logic lives in
 * drivers/kernelsu/feature/on9_cloak.c.
 */
#ifndef _LINUX_ON9_CLOAK_H
#define _LINUX_ON9_CLOAK_H

struct dentry;

#ifdef CONFIG_ON9_CLOAK
bool on9_cloak_deny(struct dentry *dentry);
#else
static inline bool on9_cloak_deny(struct dentry *dentry) { return false; }
#endif

#endif /* _LINUX_ON9_CLOAK_H */
