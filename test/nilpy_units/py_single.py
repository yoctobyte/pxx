class Single(type):
    def __init__(cls, *args, **kwargs):
        cls.__instance = None
        super().__init__(*args, **kwargs)
    def __call__(cls):
        if cls.__instance is None: cls.__instance = super().__call__()
        return cls.__instance
