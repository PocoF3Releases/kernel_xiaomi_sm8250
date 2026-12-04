# Security policy

Linux 4.19 kernel for the POCO F3, Redmi K40 and Mi 11X (`alioth`, SM8250). Only `alioth_defconfig` is built and shipped by us.

The [threat model](docs/security/threat-model.md) describes assets, entry points and trust boundaries. This file says how to judge a finding.

## Report a vulnerability

Use [private vulnerability reporting](https://github.com/Synkaeon-Devices/kernel_xiaomi_sm8250-alioth/security/advisories/new). Do not open a public issue or pull request for it.

Send the commit ID, the affected file and function, who can reach it, what happens, and how to reproduce it. A crash log or a small test program helps. Leave out serial numbers, accounts and personal data. This is a volunteer project without a bounty and without fixed response times.

Supported: the newest commit of the default branch and the newest public ROM built from it.

## Security invariants

Report any code that breaks one of these rules.

- Sizes, offsets, counts and indexes from user space are checked before they are used, without integer overflow, on every path of an ioctl, sysfs, procfs or debugfs handler.
- Data from the audio and compute DSPs, the modem, Wi-Fi firmware, a USB-C partner, the battery chip and touch controllers is untrusted. Its lengths are limited to the buffer that was really received.
- An object found through a handle or ID stays referenced until the last use. Removing it cannot race with a lookup.
- No uninitialized kernel memory and no kernel address reaches user space.
- Raw register access and firmware commands for touch controllers need a root-only node and `CAP_SYS_RAWIO`.
- `BINDER_FREEZE` and `BINDER_GET_FROZEN_INFO` work only on the `binder` context, not on `hwbinder` or `vndbinder`.
- The key of the battery chip (DS28E16) is never exported or logged, and user space cannot set the result of the check.
- Structures shared with the closed vendor files keep their layout. A fix must not change an ioctl number or structure size.

## Reportable findings

- Out-of-bounds access, use after free, races, reference leaks, information leaks and missing permission checks in code that `alioth_defconfig` builds.
- The same in drivers for other phones in this tree. Say that they are not part of our build.
- Missing security fixes from the 4.19 CIP or Android branches, if the affected code is built and reachable.
- A device node, sysfs or procfs file that is writable by more than its user needs.

A finding needs a concrete path: the attacker, the entry point, the missing check and the effect. Name the assumption if something could not be verified.

## Severity context

| Severity | Who can reach it |
| --- | --- |
| High | Any app without a special permission (Binder, GPU, ION, sockets), or a remote or attached party: mobile network, Wi-Fi, Bluetooth, USB |
| Medium | A compromised system or vendor service, such as the camera, audio or sensor service, or the DSP |
| Low | Root or a capability is needed, or the driver is not built for `alioth` |

Memory corruption raises the severity by impact, a pure crash lowers it. `CONFIG_CFI_CLANG`, `CONFIG_SHADOW_CALL_STACK`, `CONFIG_HARDENED_USERCOPY` and zeroing of new allocations are on. They make an attack harder but do not close a finding.

## Out of scope and accepted risks

- The bootloader is unlocked. Verified Boot is off on purpose (`--flags 3` in the common `BoardConfigCommon.mk`), and the AVB keys there are the public AOSP test keys. Users install root and custom kernels.
- Physical access to an unlocked phone, and anything that needs root, Magisk or a permissive SELinux state first.
- The battery chip is checked in anonymous mode with one secret for the whole product family. Another secret would need Xiaomi's provisioning.
- Goodix touch firmware cannot be checked by signature, because the key is not public. No running path flashes a staged image.
- Kernel options, style and old code without a reachable effect.
