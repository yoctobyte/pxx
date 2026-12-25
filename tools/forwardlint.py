#!/usr/bin/env python3
"""Flag a call FPC cannot resolve: a routine used before it is declared.

pxx resolves names across a whole unit; FPC resolves them in SOURCE ORDER. So
a file can self-host perfectly and still break the bootstrap seed, silently,
and nothing in the per-fix loop looks — `make compiler/pascal26` compiles with
pxx. It has happened twice in ir_codegen_wasm32.inc, both times found only by
`gate.sh quick`'s FPC canary, which runs once at the end of a phase.

This asks FPC's question directly: it expands compiler.pas's {$include} chain
in order, exactly as FPC sees it, and reports any call to a routine whose
declaration — definition or `forward;` — comes later in that stream.

The include expansion is the whole point and the first version did without it.
That version reported SEVENTEEN failures on a tree that builds clean under FPC,
because this repo declares cross-file forwards in dedicated files
(forwards.inc, pyforwards.inc) pulled in at the right point in the chain, and a
per-file view cannot see them. A check that cries wolf is worse than no check;
it would have been suppressed within a day.

Deliberately narrow even so. A name is reported only when it is DECLARED
somewhere in the stream (so an RTL or unit routine is never reported), used
before that declaration, and not inside a comment or a string literal. The
failure mode chosen is a MISS, not a false alarm — the gate's real FPC build
stays the backstop either way.
"""
import os
import re
import sys

DEF = re.compile(r'^\s*(?:function|procedure)\s+([A-Za-z_]\w*)', re.I)
FWD = re.compile(r'\bforward\s*;', re.I)
INC = re.compile(r'\{\$i(?:nclude)?\s+([^}]+?)\s*\}', re.I)
# A conditional wrapped around a declaration on ONE line: this repo writes
# `{$ifndef PXX_NO_ARM32}procedure EmitSignalRuntimeArm32; forward;{$endif}`,
# and a declaration regex anchored at ^ cannot see past the directive.
DIRECTIVE = re.compile(r'\{\$[^}]*\}')
IDENT = re.compile(r'[A-Za-z_]\w*')

# A repeated `forward;` — the OTHER way this repo can self-host clean and fail
# the FPC seed. pxx accepts a routine forward-declared twice; FPC answers
# "Function is already declared Public/Forward" and aborts the whole compile.
# Cost a live incident on 2026-08-29: two agents bisecting, and every check a
# worker normally runs stayed green, because `make compiler/pascal26` compiles
# with pxx.
#
# Same MISS-not-false-alarm bias as the rest of this file, enforced twice:
# lines are compared only when the conditions of one stand around both (this
# scanner does not evaluate them, so two forwards in mutually exclusive branches
# are not a duplicate and reporting them would be a lie), and skipped is a line
# with a conditional of its own, and anything marked
# `overload`, where a repeated NAME is the entire point.
SIGN = re.compile(
    r'^\s*(?:function|procedure)\s+[A-Za-z_]\w*(.*?);\s*forward', re.I | re.S)
COND_OPEN = re.compile(r'\{\$(ifdef|ifndef|ifopt|if)\b', re.I)
COND_CLOSE = re.compile(r'\{\$(endif|ifend)\b', re.I)
COND_MARK = re.compile(r'\{\$((?:ifdef|ifndef|ifopt|if|else|elseif|endif|ifend)\b[^}]*)\}',
                       re.I)
COND_ANY = re.compile(r'\{\$(ifdef|ifndef|ifopt|if|else|elseif|endif|ifend)\b',
                      re.I)

# Names FPC's own system/sysutils units export. A use of one of these BEFORE
# this codebase's own definition is not a build failure — FPC resolves it to
# ITS routine and compiles — so it is reported as a NOTE rather than a FAIL.
#
# It is still worth printing. The seed build and the self-hosted build then run
# DIFFERENT implementations of that name for every call before the definition,
# and nothing anywhere says so. That is a real divergence, just not the one
# this check exists to gate.
#
# Curated, therefore incomplete, and incompleteness here can only cause a FALSE
# ALARM — the opposite of this file's chosen failure mode. Every entry was
# added because it actually fired on a tree FPC builds clean.
FPC_SYSTEM = {
    'lowercase', 'uppercase', 'copy', 'pos', 'length', 'setlength', 'insert',
    'delete', 'trim', 'val', 'str', 'inttostr', 'strtoint', 'abs', 'odd',
    'chr', 'ord', 'round', 'trunc', 'frac', 'int', 'sqr', 'sqrt', 'exp', 'ln',
    'assigned', 'high', 'low', 'inc', 'dec', 'writeln', 'write', 'readln',
    'halt', 'exit', 'move', 'fillchar', 'getmem', 'freemem', 'reallocmem',
    'comparestr', 'stringofchar', 'format', 'floattostr', 'strtofloat',
}


def strip(line, depth):
    """Remove comments and 'string' literals; return (code, brace depth).

    Braces NEST here. Standard Pascal says the first `}` closes, and both pxx
    and FPC accept `{ ... span_{nd-1} ... }` as one comment — measured, with a
    six-line program, after this scanner ended a comment early and reported a
    name that appears only in the prose. A tokenizer that disagrees with both
    compilers about where a comment ends is not a check, it is a generator of
    plausible-looking failures.

    A {$...} directive is a comment to Pascal but not to the include scanner,
    so directives are returned intact at depth 0 and filtered by the caller.
    """
    # most lines hold nothing to strip
    if depth > 0:
        if '{' not in line and '}' not in line:
            return '', depth
    elif ('{' not in line and "'" not in line and '//' not in line
          and '(*' not in line):
        return line, 0
    out, i, n = [], 0, len(line)
    while i < n:
        if depth > 0:
            c = line[i]
            if c == '{':
                depth += 1
            elif c == '}':
                depth -= 1
            i += 1
            continue
        c = line[i]
        if c == '{':
            if line.startswith('{$', i):
                j = line.find('}', i)
                if j < 0:
                    return ''.join(out), 1
                out.append(line[i:j + 1])
                i = j + 1
                continue
            depth = 1
            i += 1
        elif c == '(' and i + 1 < n and line[i + 1] == '*':
            j = line.find('*)', i + 2)
            if j < 0:
                return ''.join(out), 0     # (* *) does not nest; rare here
            i = j + 2
        elif c == "'":
            j = i + 1
            while j < n and line[j] != "'":
                j += 1
            i = j + 1
        elif c == '/' and i + 1 < n and line[i + 1] == '/':
            break
        else:
            out.append(c)
            i += 1
    return ''.join(out), depth


def expand(path, root, seen, out, cdepth=None):
    """Append (file, lineno, stripped-source, under-conditional) per line.

    `cdepth` is a one-element list so the {$ifdef} nesting survives recursion
    into an include. A line is flagged conditional when it is inside an open
    conditional OR carries one itself — the second half matters because this
    repo writes one-line forms like
    `{$ifndef PXX_NO_ARM32}procedure Foo; forward;{$endif}`, which open and
    close on the same line and would otherwise read as unconditional.
    """
    if cdepth is None:
        cdepth = [0, []]
    real = os.path.realpath(path)
    if real in seen:
        return
    seen.add(real)
    try:
        raw = open(path, encoding='utf-8', errors='replace').read().split('\n')
    except OSError:
        return
    depth = 0
    for ln, line in enumerate(raw, 1):
        code, depth = strip(line, depth)
        # every include on the line, in order: compiler.pas writes several on
        # one line (`{$include cxx_abi.inc}{$include cxx_sema.inc}...`), and
        # following only the first left the others unlinted (a use of
        # CxsIsTemplated before its definition in cxx_sema.inc passed here
        # and failed the FPC seed build)
        incs = [m.group(1).strip().strip("'\"") for m in INC.finditer(code)]
        incs = [n for n in incs if not n.startswith('%')]   # {$i %DATE%} and friends
        if incs:
            for name in incs:
                expand(os.path.join(root, name), root, seen, out, cdepth)
            continue
        # '' outside every conditional, None on a line with a directive of its
        # own, else the conditions around the line, outermost first
        marks = COND_MARK.findall(code)
        cond = None if marks else '|'.join(cdepth[1])
        for mark in marks:
            mark = re.sub(r'\s+', ' ', mark.strip().lower())
            if mark.startswith('if') and mark != 'ifend':
                cdepth[1].append(mark)
            elif cdepth[1]:
                was = cdepth[1].pop()
                if mark.startswith('else'):
                    cdepth[1].append(f'{mark} of {was}')
        cdepth[0] = max(0, cdepth[0]
                        + len(COND_OPEN.findall(code))
                        - len(COND_CLOSE.findall(code)))
        out.append((path, ln, DIRECTIVE.sub('', INC.sub('', code)), cond))


def analyse(stream):
    """Two passes: collect every declaration, then find uses that precede one.

    The second pass lowercases each LINE once rather than each identifier, and
    drops a name the moment it has been reported — 210k lines is enough for
    either detail to show up in the wall clock.
    """
    declared, decl_lines = {}, set()
    for pos, (_path, _ln, code, _cond) in enumerate(stream):
        m = DEF.match(code)
        if m:
            decl_lines.add(pos)
            # a nested routine (indented) is local to its parent: a same-named
            # local variable elsewhere (`add: Integer` beside a nested
            # `procedure Add`) is not a use of it
            if not code[:1].isspace():
                declared.setdefault(m.group(1).lower(), pos)

    bad, notes, seen = [], [], set()
    for pos, (path, ln, code, _cond) in enumerate(stream):
        if pos in decl_lines:
            continue
        low = code.lower()
        for um in IDENT.finditer(low):
            name = um.group(0)
            if name in seen:
                continue
            d = declared.get(name)
            if d is None or pos >= d:
                continue
            seen.add(name)
            row = (path, ln, code[um.start():um.end()],
                   stream[d][0], stream[d][1])
            if name in FPC_SYSTEM:
                notes.append(row)
            else:
                bad.append(row)
    return bad, notes


def duplicate_forwards(stream):
    """Report a routine given the same `forward;` twice in the FPC stream.

    Keyed on name AND normalised signature, so a genuine overload pair is not
    reported even if someone forgets the `overload` directive — the bias is to
    miss, and the gate's real FPC build stays the backstop either way.
    """
    first, dups = {}, []
    for path, ln, code, cond in stream:
        if cond is None:
            continue
        m = DEF.match(code)
        if not m or not FWD.search(code):
            continue
        if 'overload' in code.lower():
            continue
        sm = SIGN.match(code)
        key = (m.group(1).lower(),
               re.sub(r'\s+', '', sm.group(1)).lower() if sm else '')
        # both lines are there together when one's conditions are the other's too
        here = cond.split('|') if cond else []
        for was, at in first.setdefault(key, []):
            n = min(len(was), len(here))
            if was[:n] == here[:n]:
                dups.append((path, ln, m.group(1)) + at)
                break
        first[key].append((here, (path, ln)))
    return dups


def signature(stream, pos):
    """The parameter list at `pos` as [(modifier, name, type)], or None.

    Only a complete `(...)` within six lines counts, and a default value is
    dropped: the forward carries it and the body need not.
    """
    text = ''
    for _path, _ln, code, cond in stream[pos:pos + 6]:
        if cond != '':
            return None
        text += ' ' + code
        if ')' in text:
            break
    m = re.match(r'\s*(?:function|procedure)\s+\w+\s*(?:\(([^()]*)\))?', text, re.I)
    if not m or (m.group(1) is None and '(' in text.split(';')[0]):
        return None
    out = []
    for group in (m.group(1) or '').split(';'):
        g = re.match(r'\s*(?:(var|const|out)\s+)?([\w\s,]+?)\s*(?::\s*([^=]+?)\s*(?:=.*)?)?$',
                     group, re.I)
        if not g:
            if group.strip():
                return None
            continue
        for n in g.group(2).split(','):
            out.append(((g.group(1) or '').lower(), n.strip().lower(),
                        re.sub(r'\s+', '', g.group(3) or '').lower()))
    return out


def renamed_parameters(stream):
    """A body whose parameter names differ from its forward's.

    pxx takes either name list; FPC answers "Function header doesn't match the
    previous declaration" and the seed build stops (2026-12-24: a forward said
    `n`, the body `argNode`). Only names are compared, and only between a
    forward and a body that agree on everything else, so an overload is never
    reported.
    """
    fwd, out = {}, []
    for pos, (path, ln, code, cond) in enumerate(stream):
        m = DEF.match(code)
        if cond != '' or not m or code[:1].isspace():
            continue
        name, sig = m.group(1).lower(), signature(stream, pos)
        if sig is None:
            continue
        head = ' '.join(c for _p, _l, c, _c in stream[pos:pos + 6])
        if FWD.search(head.split('begin')[0]) and FWD.search(
                re.split(r'\)\s*(?::\s*\w+)?\s*;', head, maxsplit=1)[-1][:40]
                if '(' in code else code):
            fwd.setdefault(name, []).append((sig, path, ln))
            continue
        cands = fwd.get(name, [])
        if any(f[0] == sig for f in cands):
            continue
        shape = [(a, t) for a, _n, t in sig]
        for f in cands:
            if [(a, t) for a, _n, t in f[0]] == shape:
                out.append((path, ln, m.group(1), f[1], f[2]))
                break
    return out


def main(argv):
    entry = argv[1] if len(argv) > 1 else 'compiler/compiler.pas'
    root = os.path.dirname(os.path.realpath(entry))
    stream = []
    expand(entry, root, set(), stream)
    bad, notes = analyse(stream)
    dups = duplicate_forwards(stream)
    renamed = renamed_parameters(stream)
    for path, ln, name, dpath, dln in notes:
        print(f'note {path}:{ln}: uses {name} before this codebase declares it '
              f'at {dpath}:{dln} — FPC resolves it to its OWN system-unit '
              f'routine, so the seed build and the self-hosted build run '
              f'different implementations here. Builds either way.')
    for path, ln, name, dpath, dln in bad:
        print(f'FAIL {path}:{ln}: calls {name}, declared at '
              f'{dpath}:{dln}, which FPC has not seen yet')
    for path, ln, name, fpath, fln in dups:
        print(f'FAIL {path}:{ln}: {name} is already forward-declared at '
              f'{fpath}:{fln} — FPC rejects the second '
              f'("already declared Public/Forward") and aborts the compile')
    for path, ln, name, fpath, fln in renamed:
        print(f'FAIL {path}:{ln}: {name} names its parameters differently '
              f'from its forward at {fpath}:{fln}; FPC refuses that')
    if dups:
        print('     pxx tolerates a repeated forward and FPC does not, so this')
        print('     self-hosts clean and breaks the bootstrap seed. Delete the')
        print('     LATER one — the earlier declaration is the one a call')
        print('     between them depends on.')
    if bad:
        print('     pxx resolves across the unit and FPC resolves in source')
        print('     order, so this self-hosts and breaks the bootstrap seed.')
        print('     Add a `forward;` — near the top of the same file, or in')
        print('     forwards.inc / the frontend`s own forwards file.')
        return 1
    if dups or renamed:
        return 1
    print(f'ok  no use-before-declaration in the FPC include stream '
          f'and no duplicate forward ({len(stream)} lines from {entry})')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
