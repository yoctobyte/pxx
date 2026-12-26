import os
LIMIT = int(os.environ.get("NO_SUCH_LIMIT", "20"))
def get(): return LIMIT
