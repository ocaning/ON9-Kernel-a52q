/* ON9 modification (2026-12-26, KernelSU-Next v3.4.0-legacy): see ON9-CHANGES.md. */
#ifndef __KSU_UAPI_FEATURE_H
#define __KSU_UAPI_FEATURE_H

enum ksu_feature_id {
    KSU_FEATURE_SU_COMPAT = 0,
    KSU_FEATURE_KERNEL_UMOUNT = 1,
    KSU_FEATURE_SULOG = 2,
    KSU_FEATURE_ADB_ROOT = 3,
    KSU_FEATURE_SELINUX_HIDE = 4,
    // 5 was webview_zygote_umount (v3.3.0), keep it unused so stale configs don't apply
    KSU_FEATURE_SHELL_SU_ADB_ONLY = 6,

    // custom extensions
    KSU_FEATURE_AVC_SPOOF = 10003,
    // ON9 cloak (hide /data/adb from apps)
    KSU_FEATURE_ON9_CLOAK = 10100,

    KSU_FEATURE_MAX
};

#endif
