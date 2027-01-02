// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2023-2025, Qualcomm Innovation Center, Inc. All rights reserved.
 */

#include <trace/hooks/dtask.h>
#include "kernel/locking/mutex.h"
#include "walt.h"

static void android_vh_alter_mutex_list_add(void *unused, struct mutex *lock,
				struct mutex_waiter *waiter,
				bool *already_on_list)
{
	struct walt_task_struct *wts_waiter =
		(struct walt_task_struct *)android_task_vendor_data(current);
	struct mutex_waiter *first, *pos;
	struct walt_task_struct *wts;

	if (unlikely(walt_disabled))
		return;

	if (!lock || !waiter || *already_on_list || !is_mvp(wts_waiter))
		return;

	/* wait_lock protects a circular list with no sentinel. */
	first = lock->first_waiter;
	if (!first)
		return;

	pos = first;
	do {
		/* Never displace a waiter involved in a direct handoff. */
		if (pos == first && (atomic_long_read(&lock->owner) &
				     (MUTEX_FLAG_HANDOFF | MUTEX_FLAG_PICKUP)))
			continue;

		wts = android_task_vendor_data(pos->task);
		if (!is_mvp(wts)) {
			list_add_tail(&waiter->list, &pos->list);
			if (pos == first)
				lock->first_waiter = waiter;
			*already_on_list = true;
			break;
		}
	} while ((pos = list_next_entry(pos, list)) != first);
}

void walt_mvp_lock_ordering_init(void)
{
	register_trace_android_vh_alter_mutex_list_add(android_vh_alter_mutex_list_add, NULL);
}
