# SPDX-License-Identifier: 0BSD
"""`multiprocessing.pool`. ThreadPool takes processes too: a function given to
it works on a copy of what the program has."""
from multiprocessing import AsyncResult, AsyncResult as ApplyResult, AsyncResult as MapResult, Pool, Pool as ThreadPool
