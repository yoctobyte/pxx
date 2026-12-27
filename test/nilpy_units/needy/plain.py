import json
try:
    import not_installed_anywhere
except ImportError:
    not_installed_anywhere = None


def show(x):
    return json.dumps(x) + str(not_installed_anywhere)
