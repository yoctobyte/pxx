import threading
def go():
    r = []
    t = threading.Thread(target=r.append, args=(7,)); t.start(); t.join()
    return r
