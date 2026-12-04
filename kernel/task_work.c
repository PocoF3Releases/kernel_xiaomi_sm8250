// SPDX-License-Identifier: GPL-2.0
#include <linux/spinlock.h>
#include <linux/task_work.h>
#include <linux/tracehook.h>

static struct callback_head work_exited; /* all we need is ->next == NULL */

/**
 * task_work_add - ask the @task to execute @work->func()
 * @task: the task which should run the callback
 * @work: the callback to run
 * @notify: send the notification if true
 *
 * Queue @work for task_work_run() below and notify the @task if @notify.
 * Fails if the @task is exiting/exited and thus it can't process this @work.
 * Otherwise @work->func() will be called when the @task returns from kernel
 * mode or exits.
 *
 * This is like the signal handler which runs in kernel mode, but it doesn't
 * try to wake up the @task.
 *
 * Note: there is no ordering guarantee on works queued here.
 *
 * RETURNS:
 * 0 if succeeds or -ESRCH.
 */
int
task_work_add(struct task_struct *task, struct callback_head *work, bool notify)
{
	struct callback_head *head;

	do {
		head = READ_ONCE(task->task_works);
		if (unlikely(head == &work_exited))
			return -ESRCH;
		work->next = head;
	} while (cmpxchg(&task->task_works, head, work) != head);

	if (notify)
		set_notify_resume(task);
	return 0;
}

/**
 * task_work_cancel - cancel a pending work added by task_work_add()
 * @task: the task which should execute the work
 * @func: identifies the work to remove
 *
 * Find the last queued pending work with ->func == @func and remove
 * it from queue.
 *
 * RETURNS:
 * The found work or NULL if not found.
 */
struct callback_head *
task_work_cancel(struct task_struct *task, task_work_func_t func)
{
	struct callback_head **pprev = &task->task_works;
	struct callback_head *work;
	unsigned long flags;

	if (likely(!task->task_works))
		return NULL;
	/*
	 * If cmpxchg() fails we continue without updating pprev.
	 * Either we raced with task_work_add() which added the
	 * new entry before this work, we will find it again. Or
	 * we raced with task_work_run(), *pprev == NULL/exited.
	 */
	raw_spin_lock_irqsave(&task->pi_lock, flags);
	while ((work = READ_ONCE(*pprev))) {
		if (work->func != func)
			pprev = &work->next;
		else if (cmpxchg(pprev, work, work->next) == work)
			break;
	}
	raw_spin_unlock_irqrestore(&task->pi_lock, flags);

	return work;
}

/**
 * task_work_add_exit - ask a task to execute work only when it exits
 * @task: the task which should run @work
 * @work: the callback to run
 *
 * Unlike task_work_add(), this work is not run when the task returns to
 * userspace or stops. It is run only from exit_task_work().
 *
 * RETURNS:
 * 0 if succeeds or -ESRCH if the task's exit work has already run.
 */
int task_work_add_exit(struct task_struct *task, struct callback_head *work)
{
	struct callback_head *head;
	unsigned long flags;
	int ret = 0;

	raw_spin_lock_irqsave(&task->pi_lock, flags);
	head = READ_ONCE(task->exit_works);
	if (unlikely(head == &work_exited)) {
		ret = -ESRCH;
	} else {
		work->next = head;
		WRITE_ONCE(task->exit_works, work);
	}
	raw_spin_unlock_irqrestore(&task->pi_lock, flags);

	return ret;
}

/**
 * task_work_cancel_exit - cancel one exact exit-work callback
 * @task: the task which owns @work
 * @work: the callback to cancel
 *
 * RETURNS:
 * true if @work was pending and canceled, false if exit owns it.
 */
bool task_work_cancel_exit(struct task_struct *task,
			   struct callback_head *work)
{
	struct callback_head **pprev = &task->exit_works;
	struct callback_head *entry;
	unsigned long flags;
	bool canceled = false;

	raw_spin_lock_irqsave(&task->pi_lock, flags);
	while ((entry = READ_ONCE(*pprev)) && entry != &work_exited) {
		if (entry != work) {
			pprev = &entry->next;
			continue;
		}
		WRITE_ONCE(*pprev, entry->next);
		canceled = true;
		break;
	}
	raw_spin_unlock_irqrestore(&task->pi_lock, flags);

	return canceled;
}

/**
 * task_work_run - execute the works added by task_work_add()
 *
 * Flush the pending works. Should be used by the core kernel code.
 * Called before the task returns to the user-mode or stops, or when
 * it exits. In the latter case task_work_add() can no longer add the
 * new work after task_work_run() returns.
 */
void task_work_run(void)
{
	struct task_struct *task = current;
	struct callback_head *work, *head, *next;

	for (;;) {
		/*
		 * work->func() can do task_work_add(), do not set
		 * work_exited unless the list is empty.
		 */
		raw_spin_lock_irq(&task->pi_lock);
		do {
			work = READ_ONCE(task->task_works);
			head = !work && (task->flags & PF_EXITING) ?
				&work_exited : NULL;
		} while (cmpxchg(&task->task_works, work, head) != work);
		raw_spin_unlock_irq(&task->pi_lock);

		if (!work)
			break;

		do {
			next = work->next;
			work->func(work);
			work = next;
			cond_resched();
		} while (work);
	}
}

/**
 * task_work_run_exit - execute callbacks reserved for task exit
 * @task: the exiting task, which must be current
 */
void task_work_run_exit(struct task_struct *task)
{
	struct callback_head *work, *next;

	raw_spin_lock_irq(&task->pi_lock);
	work = task->exit_works;
	task->exit_works = &work_exited;
	raw_spin_unlock_irq(&task->pi_lock);

	while (work) {
		next = work->next;
		work->func(work);
		work = next;
		cond_resched();
	}
}
