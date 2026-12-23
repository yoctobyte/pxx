class Conf:
    timeout = 5
    tags = {}
    hits = 0
    def show(self):
        return self.timeout
def early():
    return Conf()
