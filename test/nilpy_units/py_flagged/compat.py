import sys

have = False
try:
    import nosuch_json as json

    have = True
except ImportError:
    import json

if have:
    from nosuch_json import JSONDecodeError
else:
    from json import JSONDecodeError

if sys.platform == "emscripten":
    from .notthere import inject

    inject()
