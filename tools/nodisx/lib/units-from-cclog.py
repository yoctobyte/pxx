"""units-from-cclog.py TOP CCLOG RECIPEDIR: turn a cclog (one line per gcc
run: `cd DIR && gcc 'ARG' ...`) into the recipe's units and link files.

  units  <obj> <dir> <src> <flag>...   obj and dir relative to TOP, src
         relative to dir; flags are the -D, -U, -I and -include words, an
         -I under TOP rewritten relative to dir
  link   <prog> <obj>...                one line per program; `-lnl-tiny`
         expands to libnl-tiny's objects, in compile order

HOST SIDE, for record.sh (wpa_supplicant, iw). A -c run with no .c file
(a compiler-option probe) is skipped. Fails if a host path is left in either file."""
import os
import shlex
import sys

top, cclog, rdir = (os.path.realpath(sys.argv[1]), sys.argv[2], sys.argv[3])


def rel(path, base):
    return os.path.relpath(os.path.normpath(path), base)


units = []
obj_of = {}          # absolute gcc object -> recipe obj
nl_objs = []
links = []
for line in open(cclog):
    cdpart, _, cmd = line.rstrip('\n').partition(' && ')
    cwd = os.path.realpath(cdpart[3:])
    args = shlex.split(cmd)[1:]
    srcs = [a for a in args if a.endswith('.c')]
    if '-c' in args and not srcs:
        continue   # a Makefile's compiler-option probe (`-c -x c /dev/null`)
    if '-c' in args:
        o = os.path.normpath(os.path.join(cwd, args[args.index('-o') + 1]))
        src = srcs[-1]
        flags = []
        i = 0
        while i < len(args):
            a = args[i]
            if a in ('-I', '-D', '-U', '-include'):
                a, i = a + args[i + 1], i + 1
            if a.startswith('-I'):
                p = a[2:]
                if os.path.isabs(p):
                    p = rel(p, cwd)
                flags.append('-I' + p)
            elif a.startswith(('-D', '-U', '-include')):
                flags.append(shlex.quote(a))
            i += 1
        ro = rel(o, top)
        obj_of[o] = ro
        if os.path.basename(cwd) == 'libnl-tiny' or '/libnl-tiny/' in cwd + '/':
            nl_objs.append(ro)
        units.append(' '.join([ro, rel(cwd, top), src] + flags))
    elif '-o' in args:
        prog = args[args.index('-o') + 1]
        objs = []
        for a in args:
            if a.endswith('.o'):
                objs.append(obj_of[os.path.normpath(os.path.join(cwd, a))])
            elif a == '-lnl-tiny':
                objs += nl_objs
        links.append(' '.join([prog] + objs))
for name, lines in (('units', units), ('link', links)):
    text = '\n'.join(lines) + '\n'
    if top in text:
        sys.exit('units-from-cclog: a host path is left in ' + name)
    open(os.path.join(rdir, name), 'w').write(text)
print('%d units, %d programs' % (len(units), len(links)))
