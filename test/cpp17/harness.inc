{ The C++ front end for the Pascal-driven tests of this directory: every
  file from the AST to the ABI bridge, in compiler.pas's order, and the few
  outside names they use. One include, so a new call between two of those
  files cannot break a test (13 were red that way, each including its own
  subset). A new use of something outside them needs a stub here. }
const
  CXK_IDENT = 1; CXK_NUM = 2; CXK_STR = 3; CXK_CHR = 4; CXK_PUNCT = 5;   { cxxfront.inc's }
  CXK_MARK = 6; CXK_EOF = 7;
var
  CxSrc: AnsiString;
  CxTokKind: array of Byte;
  CxTokS: array of AnsiString;
  CxTokLine, CxTokFile, CxTokOff, CxTokEnd: array of Integer;
  CxTokN, CxFileN: Integer;
  CxFiles: array of AnsiString;
  CxFileLower: array of Boolean;

function AIntToStr(n: Integer): AnsiString;
begin
  Str(n, Result);
end;

function PxxDbgEnabled(const key: AnsiString): Boolean;
begin
  Result := False;
end;

procedure ErrorNoPos(const msg: AnsiString);
begin
  writeln('error: ', msg);
  Halt(1);
end;

procedure CxLex(const mainNm: AnsiString);
begin
  ErrorNoPos('harness: no lexer');
end;

function CxPackAt(tok: Integer): Integer;
begin
  Result := 0;
end;

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_parse.inc}
{$include ../../compiler/cxx_parse_expr.inc}
{$include ../../compiler/cxx_parse_decl.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}
{$include ../../compiler/cxx_traits.inc}
{$include ../../compiler/cxx_constexpr.inc}
{$include ../../compiler/cxx_abi.inc}
{$include ../../compiler/cxx_abi_bridge.inc}

{ sema's (cxx_sema.inc), which no test here runs: a type is resolved already,
  and nothing is dependent or found }
function CxlClosureOf(fn: Integer): Integer;
begin
  Result := -1;
end;

function CxsResolveTQuiet(t: Integer): Integer;
begin
  Result := t;
end;

function CxsResolveTQuietAt(t, scope: Integer): Integer;
begin
  Result := t;
end;

function CxsNamesUndeducedAutoAt(e, scope: Integer): Boolean;
begin
  Result := False;
end;

function CxsNodeDependent(n: Integer; depth: Integer): Boolean;
begin
  Result := False;
end;

procedure CxsPrepClass(cls: Integer);
begin
end;

function CxsResolveT(t: Integer): Integer;
begin
  Result := t;
end;

function CxsHasUserCtor(cls: Integer): Boolean;
begin
  Result := False;
end;

function CxsIsAggMember(f: Integer): Boolean;
begin
  Result := CtDKind[f] = cdkField;
end;

function CxsInheritedCtors(cls: Integer): Integer;
begin
  Result := -1;
end;

function CxsDeclaredNoexcept(f: Integer): Boolean;
begin
  Result := (CtDFlags[f] and cdfNoexcept) <> 0;
end;

function CxsConvFnTo(c, cls, depth: Integer): Integer;
begin
  Result := -1;
end;

procedure CxsAnalyseVarSpec(v: Integer);
begin
end;

function CxsVarInitDoneOf(v: Integer): Boolean;
begin
  Result := True;
end;

function CxsTmplFunc(d: Integer): Integer;
begin
  Result := -1;
end;

function CxsResolveArgTypes(l: Integer): Integer;
begin
  Result := l;
end;
