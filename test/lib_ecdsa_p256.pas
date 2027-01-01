program lib_ecdsa_p256;
{ ECDSA P-256 / SHA-256 signature verification against a generated vector.
  And ECDH over the same curve: the vector of RFC 5903 8.1. }
uses ecdsa_p256;

procedure SayBool(const tag: string; b: Boolean);
begin
  if b then writeln(tag, '=ok') else writeln(tag, '=FAIL');
end;

function Nyb(c: Char): Integer;
begin
  if (c >= '0') and (c <= '9') then Nyb := Ord(c) - Ord('0')
  else Nyb := Ord(c) - Ord('a') + 10;
end;

function Hx(const h: AnsiString): AnsiString;
var i, hi, lo: Integer;
begin
  Result := ''; i := 1;
  while i + 1 <= Length(h) do
  begin hi := Nyb(h[i]); lo := Nyb(h[i+1]); Result := Result + Chr((hi shl 4) or lo); i := i + 2; end;
end;

var qxy, sig, bad, a, b, pa, pb: AnsiString;
begin
  qxy := Hx('b1ab4b73b2e71321695c5aabb915904e0d83c701168326c35ceb70382ca79e1df6e6999669283857d7057b6415aec1e4fcd3f46ccc40b092f602296f5520d6b5');
  sig := Hx('2e71054a947dce3e6d1b6fa7bfa791b5a79c2fda797acc0b7a47380a0dbb4f4d69bca97149feeb0206088147f15503db6134a4291d427ae746f75883d672b521');

  SayBool('ecdsa-verify', EcdsaP256Verify(qxy, 'ecdsa test message', sig));

  bad := sig;
  bad[64] := Chr(Ord(bad[64]) xor 1);
  SayBool('ecdsa-bad-sig', not EcdsaP256Verify(qxy, 'ecdsa test message', bad));

  a := Hx('c88f01f510d9ac3f70a292daa2316de544e9aab8afe84049c62a9c57862d1433');
  b := Hx('c6ef9c5d78ae012a011164acb397ce2088685d8f06bf9be0b283ab46476bee53');
  pa := Chr(4) + EcdsaP256PubFromPriv(a);
  pb := Chr(4) + EcdsaP256PubFromPriv(b);
  SayBool('ecdh-public', pa = Hx('04dad0b65394221cf9b051e1feca5787d098dfe637fc90b9ef945d0c37725811805271a0461cdb8252d61f1c456fa3e59ab1f45b33accf5f58389e0577b8990bb3'));
  SayBool('ecdh', EcdhP256(a, pb) = Hx('d6840f6b42f6edafd13116e0e12565202fef8e9ece7dce03812464d04b9442de'));
  SayBool('ecdh-other-side', EcdhP256(b, pa) = EcdhP256(a, pb));
  bad := pb;
  bad[65] := Chr(Ord(bad[65]) xor 1);
  SayBool('ecdh-off-the-curve', EcdhP256(a, bad) = '');
  SayBool('ecdh-no-point', (EcdhP256(a, '') = '') and (EcdhP256(a, Copy(pb, 2, 64)) = '') and
                           (EcdhP256(a, Chr(2) + Copy(pb, 2, 64)) = ''));
end.
