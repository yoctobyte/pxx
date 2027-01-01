from py_ev_base import Event as BaseEvent, BACK
class Event(BaseEvent):
    def __new__(cls) -> 'Self':
        return object.__new__(cls)
    def __init__(self): self.v = 0
    def set(self): self.v = 1; return "set"
class Backend:
    @classmethod
    def create_event(cls): return Event()
BACK.append(Backend)
