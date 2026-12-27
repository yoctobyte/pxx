# A module whose import is expected to FAIL, so that the diagnostic can be
# checked for its `in:` line. The error is one of syntax: a name that nothing
# binds is a NameError when the line runs.
#
# THE LINE NUMBER HERE IS NOT PINNED and must not be: the Makefile row asserts
# the PATH. What made this bug expensive was a line number with no file beside
# it, so pinning one here would be the same mistake in the test.
def boom():
    return (1 2)
