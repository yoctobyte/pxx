import py_ev_base
class Event(py_ev_base.Event):
    def __new__(cls):
        return super().__new__(cls) if cls is None else object.__new__(cls)
    def __init__(self): self.v = 5
class Backend:
    @classmethod
    def create_event(cls): return Event()
py_ev_base.BACK.append(Backend)
