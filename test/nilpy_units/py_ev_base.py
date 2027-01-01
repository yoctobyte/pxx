BACK = []
class Event:
    def __new__(cls):
        return BACK[0].create_event()
    def set(self): raise NotImplementedError
