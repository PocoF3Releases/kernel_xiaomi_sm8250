/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _LINUX_TASK_WORK_H
#define _LINUX_TASK_WORK_H

#include <linux/list.h>
#include <linux/sched.h>

typedef void (*task_work_func_t)(struct callback_head *);

static inline void
init_task_work(struct callback_head *twork, task_work_func_t func)
{
	twork->func = func;
}

int task_work_add(struct task_struct *task, struct callback_head *twork, bool);
struct callback_head *task_work_cancel(struct task_struct *, task_work_func_t);
int task_work_add_exit(struct task_struct *, struct callback_head *);
bool task_work_cancel_exit(struct task_struct *, struct callback_head *);
void task_work_run(void);
void task_work_run_exit(struct task_struct *);

static inline void exit_task_work(struct task_struct *task)
{
	task_work_run();
	task_work_run_exit(task);
}

#endif	/* _LINUX_TASK_WORK_H */
