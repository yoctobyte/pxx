from py_basemix import PyBase as Base
from py_stdmix import Std


class MP(Base, Std):
    def __init__(ctx, prec=1):
        Base.__init__(ctx)
        Std.__init__(ctx)
        ctx.m = 3


