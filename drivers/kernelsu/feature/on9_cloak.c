// SPDX-License-Identifier: GPL-2.0
/*
 * ON9 cloak: make the single root directory /data/adb (and everything under
 * it) return -ENOENT to non-root application processes, so that on-device
 * root leaves no visible path trace.
 *
 * Original, deliberately minimal design for ON9:
 *   - exactly one, hard-wired target (/data/adb), resolved once to a pinned
 *     dentry;
 *   - membership is a plain dentry-ancestry test (is_subdir);
 *   - the only two call sites are the two pathname resolvers in fs/namei.c;
 *   - who to hide from is decided by KSU-Next's existing umount policy, so the
 *     KSU manager and root-granted apps keep full access.
 *
 * Runtime on/off goes through the KSU-Next feature channel (feature id
 * KSU_FEATURE_ON9_CLOAK); default off. Module bind-mount traces are already
 * removed per app by kernel_umount, so no mount/stat spoofing is needed here.
 */

#define pr_fmt(fmt) "on9_cloak: " fmt

#include <linux/cred.h>
#include <linux/dcache.h>
#include <linux/fs.h>
#include <linux/mutex.h>
#include <linux/namei.h>
#include <linux/path.h>
#include <linux/printk.h>
#include <linux/types.h>

#include "on9_cloak.h"
#include "../policy/allowlist.h"
#include "../policy/feature.h"

/* is_subdir() is a global VFS helper (fs/dcache.c); declare it in case this
 * tree's dcache.h does not prototype it. */
extern bool is_subdir(struct dentry *new_dentry, struct dentry *old_dentry);

#define ON9_CLOAK_TARGET "/data/adb"

static DEFINE_MUTEX(on9_cloak_lock);
static struct path on9_cloak_path;	/* pinned once, never released */
static bool on9_cloak_resolved;		/* set once under the lock */
static bool on9_cloak_enabled;		/* hot-path flag, acquire/release */

/* Decide whether the calling task is one we hide root from: an application
 * (or isolated/app-zygote) uid that KSU would also unmount modules for. The
 * KSU manager and apps granted root return false and keep seeing /data/adb. */
static bool on9_cloak_hide_caller(void)
{
	uid_t uid = current_uid().val;

	if (uid < FIRST_APPLICATION_UID)
		return false;
	return ksu_uid_should_umount(uid);
}

bool on9_cloak_deny(struct dentry *dentry)
{
	struct dentry *root;

	if (likely(!smp_load_acquire(&on9_cloak_enabled)))
		return false;
	/* Paired release in on9_cloak_set() guarantees the path is populated. */
	root = on9_cloak_path.dentry;
	if (unlikely(!root) || !dentry)
		return false;
	/* Cheap reject first: only /data's filesystem can hold the target. */
	if (dentry->d_sb != root->d_sb)
		return false;
	if (!is_subdir(dentry, root))
		return false;
	/* Target hit (rare): only now consult the per-uid policy. */
	return on9_cloak_hide_caller();
}

static int on9_cloak_get(u64 *value)
{
	*value = smp_load_acquire(&on9_cloak_enabled) ? 1 : 0;
	return 0;
}

static int on9_cloak_set(u64 value)
{
	int ret = 0;

	mutex_lock(&on9_cloak_lock);
	if (value) {
		if (!on9_cloak_resolved) {
			ret = kern_path(ON9_CLOAK_TARGET,
					LOOKUP_FOLLOW | LOOKUP_DIRECTORY,
					&on9_cloak_path);
			if (ret) {
				/* Target not present yet (e.g. /data not
				 * mounted). Not fatal: stay off, the toggle can
				 * be retried once it exists. */
				pr_warn("cannot resolve %s: %d, staying off\n",
					ON9_CLOAK_TARGET, ret);
				mutex_unlock(&on9_cloak_lock);
				return 0;
			}
			on9_cloak_resolved = true;
			pr_info("target %s pinned\n", ON9_CLOAK_TARGET);
		}
		smp_store_release(&on9_cloak_enabled, true);
		pr_info("enabled\n");
	} else {
		smp_store_release(&on9_cloak_enabled, false);
		pr_info("disabled\n");
	}
	mutex_unlock(&on9_cloak_lock);
	return ret;
}

static const struct ksu_feature_handler on9_cloak_handler = {
	.feature_id = KSU_FEATURE_ON9_CLOAK,
	.name = "on9_cloak",
	.get_handler = on9_cloak_get,
	.set_handler = on9_cloak_set,
};

void ksu_on9_cloak_init(void)
{
	if (ksu_register_feature_handler(&on9_cloak_handler))
		pr_err("register feature failed\n");
}

void ksu_on9_cloak_exit(void)
{
	ksu_unregister_feature_handler(KSU_FEATURE_ON9_CLOAK);
}
