class Base:
    @property
    def kind(self):
        return "base"


def show(o: Base):
    return o.kind
