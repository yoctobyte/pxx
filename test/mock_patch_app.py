import os
import time
import random
from mock_patch_api import Client, fetch
class Store:
    kind = "real"
    def __init__(self, path: str): self.path = path
    def load(self, k: str) -> str: return self.path + "/" + k
    @staticmethod
    def make(p): return Store(p)
def helper(x): return "real " + str(x)
def run(x): return helper(x)
def save(k):
    s = Store("p")
    return s.load(k)
def made(): return Store.make("q").load("z")
def get(u):
    c = Client(u)
    return c.get("/x"), fetch(u)
def use(s: Store, n: int) -> str: return s.load("u" * n)
def nap():
    time.sleep(3)
    return os.getcwd()
def rd(p):
    with open(p) as f: return f.read()
class Svc:
    def __init__(self, store: Store): self.store = store
    def go(self) -> str: return self.store.load("svc")
LIMIT = 5
def lim(): return LIMIT
CONF = {"a": 1}
