undefined = 5
class Prov:
    @property
    def extras(self): return {}
    def extra(self, a, d=undefined):
        return self.extras.get(a, d)
