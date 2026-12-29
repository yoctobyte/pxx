{ SPDX-License-Identifier: 0BSD }
program test_base64_zlib_from_pascal;
{ The units that serve both languages, from a program without the Python
  runtime: a call into pyeval there is an undefined name. }
uses base64, zlib, hashing;
begin
  WriteLn(Base64EncodeStr('hello'));
  WriteLn(Base64DecodeStr('aGVsbG8='));
end.
