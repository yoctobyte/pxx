try:
    import uses_threads_itself
except ImportError:
    uses_threads_itself = None


def late():
    import asyncio

    async def two():
        return await asyncio.to_thread(lambda: 2)
    return asyncio.run(two())


def guarded():
    return uses_threads_itself.go() if uses_threads_itself else "without threads"
