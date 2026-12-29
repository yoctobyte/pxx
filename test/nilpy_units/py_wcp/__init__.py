import os
if os.environ.get("PY_WCP_NONE"):
    from .wcp import wcp
else:
    from ._wcp import wcp
