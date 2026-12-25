---
summary: "33 locals of the Nil Python front end that fpc's data flow analysis reports as possibly read before they are set"
type: bug
prio: 45
track: N
status: done
---

# Locals that may be read before they are set

A read of an unset local makes the compiled output depend on what the stack held: the C front end had one that gave two different
binaries for one input (bug-c-siblings-after-an-inline-function-pointer-read-an-unset-typedef-level). `tools/uninit_locals.py`
(40 s) lists candidates. About one in thirty of the shared and C ones was real; the rest set and read the variable under the same
condition. Not looked at yet (2026-12-25):

```
pylexer.inc:1911: bEnd: Integer | if (best >= 0) and (i >= bEnd) then Break;
pylexer.inc:2351: h: Integer | solo := (sEnd >= 0) and not PyNcBinds(lo, TokCount, h, sEnd, nm);
pylexer.inc:2349: k: Integer | sEnd := PyNcEnd(k);
pylexer.inc:3930: pyTokBase: Integer | if TokCount = pyTokBase + 1 then RecordTokSpan(pyTokBase, pyTokStart, P);
pylexer.inc:3930: pyTokStart: Integer | if TokCount = pyTokBase + 1 then RecordTokSpan(pyTokBase, pyTokStart, P);
pyparser.inc:733: dflt: Boolean | else if (CurTok.Kind = tkTrue) <> dflt then
pyparser.inc:4983: node: Integer | if (not dunderBuilt) and (node < 0) then
pyparser.inc:12855: ctorPi: Integer | if (ctorMi >= 0) and (nArgs = 1) and (Procs[ctorPi].ParamCount - 1 = 1) then
pyparser.inc:12537: kwCtorPi: Integer | if (kwFld >= 0) and (kwCtorMi >= 0) and (ProcPyStarIdx[kwCtorPi] >= 0) then
pyparser.inc:21635: starArg: Integer | ASTRight[starArg] := sigArg;
pyparser.inc:23025: argD: Integer | ASTRight[argD] := argE;
pyparser.inc:34727: cmSym: Integer | exitNode := PyCallMeth1(closeCi, 'close', PyMakeIdent(cmSym), -1);
pyparser.inc:37227: lenNode: Integer | ASTRight[node] := lenNode;
pyparser.inc:37189: vSym: Integer | ASTLeft[node] := PyMakeIdent(vSym);
pyparser.inc:37190: vListNode: Integer | ASTRight[node] := vListNode;
pyparser.inc:43447: svNl: TRawToken | Tokens[opAt + 2] := svNl;
pyparser.inc:43446: svVal: TRawToken | Tokens[opAt + 1] := svVal;
pyparser.inc:44396: symIdx: Integer | node := PyKwTakeArg(lhsNode, PyMakeIdent(symIdx), tyUnknown);
pyparser.inc:55226: k2: Integer | if isCtor and (Tokens[j + 4].Kind = tkIdent) and (k2 = j + 5) and
pyparser.inc:60213: savedTokPos: Integer | if myMixN > 0 then begin PyMixReplay := False; PyMixN := 0; TokPos := savedTokPo
pyparser.inc:61258: starAt: Integer | if (starBack < 0) or (starAt >= 0) then
pyparser.inc:61826: starEnd: Integer | TokCount := starEnd;
pysub.inc:614: init: Integer | if (new >= 0) and (init < 0) and sole then
pysub.inc:614: new: Integer | if (new >= 0) and (init < 0) and sole then
pysub.inc:619: e: Integer | PySubAliases(j, e, base);
pysub.inc:3044: def: Integer | if (Tokens[def + 2].Kind <> tkLParen) or (Tokens[def + 3].Kind <> tkIdent) or
pysub.inc:3061: k: Integer | for def := k + 1 to e - 1 do PyTbTok(b, Tokens[def])
pysub.inc:6229: suite: Boolean | else if (Tokens[i].Kind = tkSemicolon) and (d = 0) and not suite then
pyparser.inc:66163: node: Integer | ASTLeft[indexNode] := node;
pyparser.inc:66164: tk: TTypeKind | if tk = tyPointer then
pyparser.inc:66365: recName: Integer | if (tk = tyClass) and (recName >= REC_UCLASS_BASE) then
pyparser.inc:65130: propFOff: Integer | AppendChar(methName, TokChars[propFOff + i]);
pyparser.inc:76820: liftedVar: Integer | ASTLiftedVar[node] := liftedVar;
```

## Closed 2026-12-25: none of the 33 is real

Read one by one at the lines `tools/uninit_locals.py` gives today. Every read
stands under the condition that set the variable (`closeCi >= 0` for `cmSym`,
`isLiftedCall` for `liftedVar`, `myMixN > 0` for `savedTokPos`, the box's
`ParamCount = 5` for `starArg` and `argD`), behind a nested procedure that sets
it (`init`, `new`, `e`, `suite` in pysub.inc), behind an `out` parameter (`def`),
or behind an `Error`, which does not return. `k2` in the field typer is reused
for a class index, but only for a name that is no parameter, and the read asks
for a parameter. No code changed.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
