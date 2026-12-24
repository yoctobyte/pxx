class Label:
    def __init__(self, root, text="", **kw):
        self.o = {"text": text, "r": root}
    def __getitem__(self, k): return self.o[k]
    def name(self): return "L" + self.o["text"]
def mk(): return [1, 2, 3]
