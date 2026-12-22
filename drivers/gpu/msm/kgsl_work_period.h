/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef __KGSL_WORK_PERIOD_H
#define __KGSL_WORK_PERIOD_H

#include <linux/types.h>

struct kgsl_work_period;

/**
 * kgsl_work_period_get - Get the GPU time counter of the calling application
 *
 * Return: The counter shared by all processes with the same uid, or NULL if it
 * could not be allocated. The other functions accept NULL.
 */
struct kgsl_work_period *kgsl_work_period_get(void);

/**
 * kgsl_work_period_put - Release a counter from kgsl_work_period_get()
 * @period: Counter to release
 */
void kgsl_work_period_put(struct kgsl_work_period *period);

/**
 * kgsl_work_period_update - Account finished GPU work
 * @period: Counter of the application that submitted the work
 * @active_ns: Time the GPU spent on the work
 */
void kgsl_work_period_update(struct kgsl_work_period *period, u64 active_ns);

#endif
