# Threat model: kernel

## System

One monolithic kernel for `alioth`, Linux 4.19 with Qualcomm and Xiaomi drivers. It runs Android 17 with old closed vendor services that depend on the existing ioctl interfaces.

## Assets

- Integrity of the kernel and of the separation between apps, SELinux domains and users
- User data in memory, camera and microphone data
- Keys and state of the trusted environment, reached through `qseecom` and `smcinvoke`
- Battery safety: charge limits, temperature limits and the battery check

## Attackers and what they control

- An installed app: system calls, `/dev/binder`, `/dev/hwbinder`, `/dev/kgsl-3d0`, `/dev/ion`, sockets
- A compromised vendor service: everything an app has, plus its own nodes, for example `/dev/video*`, `/dev/v4l-subdev*`, audio, `/dev/xiaomi-touch`
- A mobile network or Wi-Fi peer: packet contents and lengths that the modem and Wi-Fi drivers pass on (`rmnet`, WLAN)
- A USB-C partner: Power Delivery messages, USB gadget requests
- Compromised DSP or controller firmware: replies and shared memory

## Trust boundaries

1. User space to kernel: every pointer, size and handle
2. Kernel to DSP, modem and controllers: every reply and shared buffer
3. Network, radio and USB to kernel
4. Kernel to the trusted environment

## Entry points and risky parts

| Part | Path | Why |
| --- | --- | --- |
| Binder | `drivers/android/` | Every app reaches it. Lifetime and freeze rules |
| GPU | `drivers/gpu/msm/` | Every app reaches it. Mappings and memory lifetime |
| Camera | `techpack/camera*`, `drivers/media/platform/msm/` | Large ioctl surface, command buffers, shared memory |
| Audio and DSP | `techpack/audio/` | Lengths from the DSP and calibration data |
| Display | `techpack/display/`, `drivers/gpu/drm/msm/` | Shared buffers, fences |
| Mobile data | `drivers/net/ethernet/qualcomm/rmnet/` | Header lengths from the network |
| USB Power Delivery | `drivers/usb/pd/` | Messages in parts from the other side |
| Touch | `drivers/input/touchscreen/focaltech_spi/`, `drivers/input/touchscreen/xiaomi/` | Debug and firmware commands |
| Charging | `drivers/power/supply/` | Safety limits, battery check |

## Assumptions that the code cannot show

- SELinux is enforcing, and the policy decides which service opens which node. The policy is in the device trees and in `hardware/xiaomi`.
- The closed vendor services and firmware cannot be reviewed here.
- File permissions of device nodes come from `ueventd.qcom.rc` in the common device tree.

## How to check a fix

Build with the clang of the Android tree:

```sh
make O=out ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang CROSS_COMPILE=aarch64-linux-gnu- alioth_defconfig
make O=out ARCH=arm64 LLVM=1 LLVM_IAS=1 CC=clang CROSS_COMPILE=aarch64-linux-gnu- <changed object>.o
```

Then test the affected function on a phone. State which part was only compiled.
