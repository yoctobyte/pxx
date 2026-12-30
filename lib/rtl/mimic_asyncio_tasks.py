# SPDX-License-Identifier: 0BSD
"""asyncio.tasks"""
from asyncio import (
    ALL_COMPLETED, FIRST_COMPLETED, FIRST_EXCEPTION, Task, all_tasks, as_completed, create_task,
    current_task, ensure_future, gather, run_coroutine_threadsafe, shield, sleep, wait, wait_for,
)
