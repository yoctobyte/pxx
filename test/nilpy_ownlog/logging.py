# SPDX-License-Identifier: 0BSD
DEBUG = 10
class Logger:
    def info(self, msg, *args):
        print("mine:", msg % args)
def getLogger(name):
    return Logger()
def info(msg): print("root", msg)
