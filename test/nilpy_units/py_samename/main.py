from py_samename.blocks import Parser
from py_samename.r.html import Html
def py_samename(t): return Html().render(Parser().parse(t))
