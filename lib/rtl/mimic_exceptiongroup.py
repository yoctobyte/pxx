# The exceptiongroup backport, for a program that asks for it below Python 3.11,
# which is what sys.version_info says here: the groups are built in.
from _pxxeg import BaseExceptionGroup, ExceptionGroup
