# ON9 changes to KernelSU-Next

ON9 Kernel embeds KernelSU-Next v3.4.0-legacy (version 33327, upstream commit
`e5f5ec998de88b9fc43c62cff8f7ae12d3f4800a`) in this
directory. KernelSU-Next is a fork of KernelSU; the upstream projects are
<https://github.com/KernelSU-Next/KernelSU-Next> and
<https://github.com/tiann/KernelSU>. They, their contributors and the people
they credit own the original work. The licence is GPL-2.0; see `LICENSE`.

The following files differ from the imported v3.4.0-legacy source
(import commit `b4c305ae6f0b6a807c44ae13a84c35f299d3564b`). The changes were
made on 24-26 December 2026. The commit messages in `git log -- drivers/kernelsu`
give the reasoning for each change. This file is the modification notice for
those files.

To review the change against the import:
`git diff b4c305ae6 HEAD -- drivers/kernelsu`

Upstream: <https://github.com/KernelSU-Next/KernelSU-Next/commit/e5f5ec998de88b9fc43c62cff8f7ae12d3f4800a>.

| File | ON9 change |
|---|---|
| `Kbuild` | Build `feature/on9_selhide.o` instead of `feature/selinux_hide.o`; build `feature/on9_cloak.o` when `CONFIG_ON9_CLOAK` is enabled. |
| `Kconfig` | Add the `ON9_CLOAK` option (default n). |
| `core/init.c` | Call `ksu_on9_cloak_init()` when `CONFIG_ON9_CLOAK` is enabled. |
| `feature/on9_cloak.c`, `feature/on9_cloak.h` | New ON9 code: the `on9_cloak` feature handler. |
| `feature/on9_selhide.c` | New ON9 file, a modified copy of `feature/selinux_hide.c`. The hardened `selinux_hide` implementation now lives here. |
| `include/uapi/feature.h` | Add `KSU_FEATURE_ON9_CLOAK = 10100`. |
| `policy/feature.c` | Add the `"on9_cloak"` feature name. |

`feature/selinux_hide.c` (the imported file) is unchanged and is no longer
selected by Kbuild.

The `on9_cloak` feature also adds `include/linux/on9_cloak.h` and two calls in
`fs/namei.c` (`filename_lookup`, `do_filp_open`), plus `CONFIG_ON9_CLOAK=y` in
the a52q defconfig and fragment.

What the two features do:

- `on9_cloak` (feature 10100, default off): returns `-ENOENT` for `/data/adb`
  and everything below it, to the app uids chosen by KernelSU's existing
  `ksu_uid_should_umount` policy. The target is a single pinned dentry; the
  check is an `is_subdir` ancestry test. Code: `feature/on9_cloak.c`.
- `selinux_hide` (feature id 4): hides the KernelSU SELinux types from app
  context and access queries. Its implementation moved from
  `feature/selinux_hide.c` to `feature/on9_selhide.c` and was hardened
  (same-FD transaction handling, write timing, ignored access tail, dirty
  access replies, oversized writes).
