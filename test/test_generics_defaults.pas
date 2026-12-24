{$mode delphi}{$H+}
uses {$ifndef PXX}cwstring,{$endif} SysUtils, Generics.Defaults;
type TE = (ea, eb, ec); TR = record a, b: Integer; end; TB = class function Cmp(constref a, b: Integer): Integer; end;
function TB.Cmp(constref a, b: Integer): Integer; begin Result := b - a; end;
function LenCmp(constref a, b: string): Integer; begin Result := Length(a) - Length(b); end;
function Sg(i: Integer): Integer; begin if i < 0 then Result := -1 else if i > 0 then Result := 1 else Result := 0; end;
function EqMod(constref a, b: Integer): Boolean; begin Result := a mod 10 = b mod 10; end;
function HMod(constref a: Integer): UInt32; begin Result := a mod 10; end;
var c: IComparer<Integer>; s: IComparer<string>; w: IComparer<WideString>; b: TB; r: IEqualityComparer<TR>; x, y: TR; e: IEqualityComparer<Integer>; 
begin
  c := TComparer<Integer>.Default; WriteLn(Sg(c.Compare(1, 2)), Sg(c.Compare(-1, -2)), Sg(c.Compare(3, 3)));
  WriteLn(Sg(TComparer<Cardinal>.Default.Compare($FFFFFFFF, 1)), Sg(TComparer<Byte>.Default.Compare(200, 100)), Sg(TComparer<ShortInt>.Default.Compare(-1, 1)), Sg(TComparer<QWord>.Default.Compare(QWord($FFFFFFFFFFFFFFFF), 1)), Sg(TComparer<Int64>.Default.Compare(-1, 1)));
  WriteLn(Sg(TComparer<Double>.Default.Compare(1.5, 1.25)), Sg(TComparer<Single>.Default.Compare(-1.5, 1.25)), Sg(TComparer<TE>.Default.Compare(ec, eb)), Sg(TComparer<Boolean>.Default.Compare(False, True)), Sg(TComparer<Char>.Default.Compare('b', 'a')));
  s := TComparer<string>.Default; WriteLn(Sg(s.Compare('abc', 'abd')), Sg(s.Compare('abc', 'ab')), Sg(s.Compare('', 'a')), Sg(s.Compare('', '')));
  w := TComparer<WideString>.Default; WriteLn(Sg(w.Compare('abc', 'abd')), Sg(w.Compare('abcdef', 'abcdee')), Sg(w.Compare('', '')));
  b := TB.Create; c := TComparer<Integer>.Construct(b.Cmp); WriteLn(c.Compare(1, 5)); s := TComparer<string>.Construct(LenCmp); WriteLn(s.Compare('xxxx', 'z'));
  r := TEqualityComparer<TR>.Default; x.a := 1; x.b := 2; y := x; WriteLn(r.Equals(x, y), r.GetHashCode(x) = r.GetHashCode(y)); y.b := 3; WriteLn(r.Equals(x, y));
  e := TEqualityComparer<Integer>.Construct(EqMod, HMod); WriteLn(e.Equals(3, 13), e.GetHashCode(27));
end.
