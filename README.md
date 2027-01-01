# ON9 Kernel for the Galaxy A52 4G (a52q)

ON9 Kernel is Linux 4.14.190 for the Samsung Galaxy A52 4G (SM-A525F). It is made for ON9, an Android 17 ROM for this phone. The source is Samsung's stock A52 kernel plus 60 commits, and KernelSU-Next is built in.

This is version 1.6. It is an unofficial kernel. Samsung and the KernelSU-Next developers have nothing to do with it, so please don't send them bug reports about it.

ON9 1.7 and 1.8 use this same kernel. No kernel source change was made for them; their boot image differs only in its Android boot values and the AVB flags in its ramdisk fstab.

## Before you use it

- SELinux only logs. `CONFIG_SECURITY_SELINUX_LOG_ONLY` records most denials without blocking them, although Android still reports "Enforcing". The exceptions are apps that read the MAC address or neighbour table over netlink, or pass a pty over binder. Those are blocked. Your phone is less protected than with the stock kernel.
- Samsung's integrity layers (DEFEX, FIVE, PROCA, RKP/KDP) are off.
- It is made for the ON9 ROM. Other ROMs and other A52 models are untested.
- There are no flashable images in this repository, only source.

You use it at your own risk. There is no warranty.

## Source

| | |
|---|---|
| Base | Samsung A525FXXSBFYC1, Linux 4.14.190 |
| Imported from | [Simon1511/android_kernel_samsung_sm7125](https://github.com/Simon1511/android_kernel_samsung_sm7125), branch `source` |
| Base commit | `343810c5cf4dee4719210d3c059f4face45a857b` |
| Kernel v1.4 | `7e0ec89fd6603f7f5b5728e86686892120849f3b` |
| Kernel v1.6 code | `f51288beed468b63838a9227d714fa5487ca0fbc` |

To see every change made to Samsung's source:

```
git diff 343810c5cf4d f51288bee
```

`git diff 7e0ec89fd660 f51288bee` shows the changes since v1.4.

## Changes from stock

Android 17 needed most of the work:

- EROFS with LZ4, DMA-BUF heaps and an LZ4 ramdisk
- BPF features, hooks and trace events for Android 17's BPF programs. `uname` reports 5.15 to `netbpfload`, `bpfloader` and `netd`; everything else sees 4.14.190
- userfaultfd and mremap support for the ART garbage collector
- binder freeze and the cgroup v2 freezer
- FUSE passthrough for MediaProvider
- `close_range()`, which Android 17 uses to start the DNS and DHCP helper for hotspot and USB tethering
- sdFAT 2.8.1, so SD cards mount

The rest is tuning and fixes: touch boost, low-latency scheduler hints, a GPU level count fix, ThinLTO, and small fixes in f2fs, fuse, audio, input, charging and the Qualcomm drivers.

### Changes to KernelSU-Next

For root there is KernelSU-Next v3.4.0-legacy (33327, upstream commit `e5f5ec998de8`) in `drivers/kernelsu`. ON9 modifies it; the complete list of changed files is in [`drivers/kernelsu/ON9-CHANGES.md`](drivers/kernelsu/ON9-CHANGES.md).

Since v1.4 the kernel has two root-hiding features in that same directory:

- `on9_cloak` (feature 10100): when turned on, `/data/adb` and everything under it returns `ENOENT` to app processes. It is off by default. The same uid policy KernelSU uses for module unmounts decides who is hidden from, so the manager and apps given root still see the directory.
- SELinux context hiding: the `selinux_hide` feature is served by `drivers/kernelsu/feature/on9_selhide.c`. It hides the KernelSU SELinux types from app queries and from access queries that would expose the extra policy.

To review the changes to KernelSU-Next against the imported source:

```
git diff b4c305ae6 HEAD -- drivers/kernelsu
```

## Build

You need [Proton Clang 13](https://github.com/kdrag0n/proton-clang) with its `bin` directory first in `PATH`, plus gcc for the host tools.

```
./build_a52q.sh /path/to/this/repo /path/to/out
```

The kernel ends up in `out/arch/arm64/boot/Image`. The configuration is `a52q_a17_defconfig`.

`build_a52q.sh` sets a fixed build user, host and date in the style of Samsung's stock kernel. Change those lines if you want your own build string.

## Credits

- Samsung, for the A52 kernel source
- [Simon1511](https://github.com/Simon1511/android_kernel_samsung_sm7125), for the repository this one is based on
- Gao Xiang and the other EROFS developers, and Sebastiano Barezzi and Michael Bestas of LineageOS, who brought it to the 4.14 kernel
- ExtremeXT, for the sdFAT 2.8.1 update (Samsung's code)
- [KernelSU-Next](https://github.com/KernelSU-Next/KernelSU-Next) and its contributors, and [KernelSU](https://github.com/tiann/KernelSU) by tiann, which it is forked from
- The Linux, Android common kernel and LineageOS developers. Commits that backport their work say so in the message

Claude AI was used to write parts of the code and this README.

## License

The kernel is licensed under the GNU General Public License, version 2 only. The full text is in [COPYING](COPYING), and individual files keep their own copyright and license notices.

KernelSU-Next's kernel code is GPL-2.0. Its license is in [drivers/kernelsu/LICENSE](drivers/kernelsu/LICENSE).
