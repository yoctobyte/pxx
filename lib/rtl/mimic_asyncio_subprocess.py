# SPDX-License-Identifier: 0BSD
"""asyncio.subprocess"""
from subprocess import DEVNULL, PIPE, STDOUT

from _pxxaionet import _Process, create_subprocess_exec, create_subprocess_shell

Process = _Process
