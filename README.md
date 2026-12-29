# Redline kernel for the POCO F3

The Linux 4.19 kernel of our Android 17 sources for the POCO F3, Redmi K40 and Mi 11X (`alioth`). It starts from the LineageOS kernel for the Snapdragon 865 family (SM8250), which follows the long-term CIP branch, and adds fixes for the screen, touch, charging, Wi-Fi and graphics.

[Build guide](https://github.com/PocoF3Releases) · [Telegram](https://t.me/PocoF3_Updates) · [Kernel notes](https://github.com/PocoF3Releases/Agents.md/blob/main/memory/kernel-frameworks.md) · [Security policy](SECURITY.md)

## What is different here

| Area | Change |
| --- | --- |
| Brightness | The screen uses Xiaomi's brightness range. Its upper half is high brightness mode, so automatic brightness can use it in sunlight. |
| Anti-flicker | DC dimming follows the brightness slider, works together with night light, and keeps dark shades and colors. |
| Heat | The screen can dim and leave high brightness mode when the phone is hot. Each of these has its own switch in the driver. |
| Wi-Fi | Downloads send fewer small replies (TCP ACKs) that compete with the data. This helps most when packets arrive out of order. `net.ipv4.tcp_ack_spacing_us` sets the spacing, `0` turns it off. |
| Touch | Game touch settings come back after the screen was off. The charger noise filter follows the USB cable, also after sleep. It is off while the screen is dark, so double-tap to wake also works on the cable. |
| Vibration | Xiaomi's own AW8697 driver for this phone, with checks for bad input and failed writes. |
| Batteries | Extra profiles for replacement batteries. If the battery is not recognized, sensors on the board keep its reported temperature from being too low. |
| USB | Android's webcam mode can read the video formats. The phone stops offering power again and again to a computer that is switched off. |
| Graphics | The GPU driver reports GPU time per app and total GPU memory to Android. |
| VPN and memory | WireGuard is built in. Compressed memory (ZRAM) uses LZ4 by default, and the LZ4 and Zstandard code is newer. |

A large part of the other commits checks sizes, locks and error paths in the camera, audio, display, touch, USB and network drivers.

## Use it

Run this at the top of your Synkaeon source tree. The folder must not exist yet.

```sh
git clone -b cnb https://github.com/Synkaeon-Devices/kernel_xiaomi_sm8250-alioth kernel/xiaomi/sm8250
```

The ROM build compiles the kernel with `alioth_defconfig`. It needs the matching device and vendor sources: brightness, thermal control and vibration depend on both sides. [All steps](https://github.com/PocoF3Releases)

We do not document a build of the kernel alone.

## Change the configuration

Do not edit `alioth_defconfig` by hand. It is generated from Qualcomm's base file and two fragments:

- [`sm8250-common.config`](arch/arm64/configs/vendor/xiaomi/sm8250-common.config) for all devices
- [`alioth.config`](arch/arm64/configs/vendor/xiaomi/alioth.config) for this phone

```sh
scripts/update_defconfig          # write the new defconfig
scripts/update_defconfig --check  # only compare
```

## Other devices

The tree also has configuration fragments and device trees for `apollo`, `cas`, `cmi`, `dagu`, `elish`, `enuma`, `lmi`, `munch`, `psyche`, `thyme` and `umi`. Only `alioth` has a ready defconfig here. Our changes are not tested on the others.

Good to know before you port or debug:

- The `alioth` panel has 60 and 120 Hz. The 90 Hz mode is removed because its colors differ.
- After a kernel crash the phone restarts into recovery.
- Changes to the device tree end up in `dtbo` and `vendor_boot`, not only in `boot`.

## Credits

Based on [LineageOS/android_kernel_qcom_sm8250](https://github.com/LineageOS/android_kernel_qcom_sm8250) (`lineage-20`), with code from Xiaomi, Qualcomm and the Linux community. The authors are kept in the commits.

The kernel is licensed under GPL-2.0 with the Linux syscall note. See [COPYING](COPYING) and the notices in each file. The original kernel documentation starts at [README](README).
