class D:
    def __init__(self): self.t = 0
    def update(self, dt, forward=0.0, lift=0.0, floor=None):
        self.t += dt; return (dt, forward, lift, floor)
