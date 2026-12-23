{ SPDX-License-Identifier: Zlib }
unit mimic__pxxpow;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The float `**` of an IMPORTED Python module. The main program installs
  PyPowHook as its first statement, after every module it imports has run, so
  PySubLower (compiler/pysub.inc) puts `import _pxxpow` at the head of a module
  that uses `**`, and the initialization below runs before that module's body. }

interface

implementation

uses pylib, math;

function PowD(b, e: Double): Double;
begin
  Result := Power(b, e);
end;

initialization
  PyPowHook := @PowD;
end.
