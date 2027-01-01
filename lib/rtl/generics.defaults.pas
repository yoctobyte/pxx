{ SPDX-License-Identifier: Zlib }
unit Generics.Defaults;
{ IComparer<T> / IEqualityComparer<T> and their defaults, for
  Generics.Collections. Own code; the names and the order the defaults give are
  FPC's: ordinals and floats by value, strings by byte (or code unit), a record
  by its bytes, a class or pointer by address. }

{$mode delphi}

interface

uses SysUtils, TypInfo;

type
  IComparer<T> = interface
    function Compare(constref Left, Right: T): Integer;
  end;

  TOnComparison<T> = function(constref Left, Right: T): Integer of object;
  TComparisonFunc<T> = function(constref Left, Right: T): Integer;
{$ifdef PXX_REFERENCE_TO}
  TComparison<T> = reference to function(const Left, Right: T): Integer;
{$endif}

  TComparer<T> = class(TInterfacedObject, IComparer<T>)
  public
    class function Default: IComparer<T>; static;
    function Compare(constref Left, Right: T): Integer; virtual; abstract;
    class function Construct(const AComparison: TOnComparison<T>): IComparer<T>; overload;
    class function Construct(const AComparison: TComparisonFunc<T>): IComparer<T>; overload;
{$ifdef PXX_REFERENCE_TO}
    class function Construct(const AComparison: TComparison<T>): IComparer<T>; overload;
{$endif}
  end;

  TDefaultComparer<T> = class(TComparer<T>)
  private
    FKind: Integer;
  public
    constructor Create;
    function Compare(constref Left, Right: T): Integer; override;
  end;

  TDelegatedComparerEvents<T> = class(TComparer<T>)
  private
    FComparison: TOnComparison<T>;
  public
    constructor Create(AComparison: TOnComparison<T>);
    function Compare(constref Left, Right: T): Integer; override;
  end;

  TDelegatedComparerFunc<T> = class(TComparer<T>)
  private
    FComparison: TComparisonFunc<T>;
  public
    constructor Create(AComparison: TComparisonFunc<T>);
    function Compare(constref Left, Right: T): Integer; override;
  end;

{$ifdef PXX_REFERENCE_TO}
  TDelegatedComparer<T> = class(TComparer<T>)
  private
    FComparison: TComparison<T>;
  public
    constructor Create(const AComparison: TComparison<T>);
    function Compare(constref Left, Right: T): Integer; override;
  end;
{$endif}

  IEqualityComparer<T> = interface
    function Equals(constref Left, Right: T): Boolean;
    function GetHashCode(constref Value: T): UInt32;
  end;

  TOnEqualityComparison<T> = function(constref Left, Right: T): Boolean of object;
  TEqualityComparisonFunc<T> = function(constref Left, Right: T): Boolean;
  TOnHasher<T> = function(constref Value: T): UInt32 of object;
  THasherFunc<T> = function(constref Value: T): UInt32;
{$ifdef PXX_REFERENCE_TO}
  TEqualityComparison<T> = reference to function(const Left, Right: T): Boolean;
  THasher<T> = reference to function(const Value: T): Integer;
{$endif}

  TEqualityComparer<T> = class(TInterfacedObject, IEqualityComparer<T>)
  public
    class function Default: IEqualityComparer<T>; static;
    function Equals(constref Left, Right: T): Boolean; virtual; abstract;
    function GetHashCode(constref Value: T): UInt32; virtual; abstract;
    class function Construct(const AEquality: TOnEqualityComparison<T>;
      const AHasher: TOnHasher<T>): IEqualityComparer<T>; overload;
{$ifdef PXX_REFERENCE_TO}
    class function Construct(const AEquality: TEqualityComparison<T>;
      const AHasher: THasher<T>): IEqualityComparer<T>; overload;
{$endif}
    class function Construct(const AEquality: TEqualityComparisonFunc<T>;
      const AHasher: THasherFunc<T>): IEqualityComparer<T>; overload;
  end;

  TDefaultEqualityComparer<T> = class(TEqualityComparer<T>)
  private
    FKind: Integer;
  public
    constructor Create;
    function Equals(constref Left, Right: T): Boolean; override;
    function GetHashCode(constref Value: T): UInt32; override;
  end;

  TDelegatedEqualityComparerEvents<T> = class(TEqualityComparer<T>)
  private
    FEquality: TOnEqualityComparison<T>;
    FHasher: TOnHasher<T>;
  public
    constructor Create(const AEquality: TOnEqualityComparison<T>; const AHasher: TOnHasher<T>);
    function Equals(constref Left, Right: T): Boolean; override;
    function GetHashCode(constref Value: T): UInt32; override;
  end;

{$ifdef PXX_REFERENCE_TO}
  TDelegatedEqualityComparer<T> = class(TEqualityComparer<T>)
  private
    FEquality: TEqualityComparison<T>;
    FHasher: THasher<T>;
  public
    constructor Create(const AEquality: TEqualityComparison<T>; const AHasher: THasher<T>);
    function Equals(constref Left, Right: T): Boolean; override;
    function GetHashCode(constref Value: T): UInt32; override;
  end;
{$endif}

  TDelegatedEqualityComparerFunc<T> = class(TEqualityComparer<T>)
  private
    FEquality: TEqualityComparisonFunc<T>;
    FHasher: THasherFunc<T>;
  public
    constructor Create(const AEquality: TEqualityComparisonFunc<T>; const AHasher: THasherFunc<T>);
    function Equals(constref Left, Right: T): Boolean; override;
    function GetHashCode(constref Value: T): UInt32; override;
  end;

{ What the default comparers do, on addresses: one copy for every T. AKind is a
  TTypeKind, ASize the size of the value. }
function CompareValuesOfKind(ALeft, ARight: Pointer; AKind, ASize: Integer): Integer;
function HashValueOfKind(AValue: Pointer; AKind, ASize: Integer): UInt32;

{ FNV-1a, with a final mix so that the low bits can index a table. }
function BytesHash(AData: PByte; ALength: Int64; AInit: UInt32 = 0): UInt32;

implementation

type
  PShortStr = ^ShortString;
  PUniStr = ^UnicodeString;

function BytesHash(AData: PByte; ALength: Int64; AInit: UInt32 = 0): UInt32;
var
  h: UInt32;
  i: Int64;
begin
  h := UInt32(2166136261) xor AInit;
  i := 0;
  while i < ALength do
  begin
    h := UInt32((UInt64(h xor AData[i]) * 16777619) and $FFFFFFFF);
    Inc(i);
  end;
  h := h xor (h shr 15);
  h := UInt32((UInt64(h) * 2246822507) and $FFFFFFFF);
  Result := h xor (h shr 13);
end;

function CompareBytes(ALeft, ARight: PByte; ALeftLen, ARightLen: Int64): Integer;
var
  i, n: Int64;
begin
  n := ALeftLen;
  if ARightLen < n then n := ARightLen;
  i := 0;
  while i < n do
  begin
    if ALeft[i] <> ARight[i] then
    begin
      if ALeft[i] < ARight[i] then Exit(-1) else Exit(1);
    end;
    Inc(i);
  end;
  if ALeftLen < ARightLen then Result := -1
  else if ALeftLen > ARightLen then Result := 1
  else Result := 0;
end;

function CompareUnsigned(ALeft, ARight: Pointer; ASize: Integer): Integer;
var
  a, b: UInt64;
begin
  case ASize of
    1: begin a := PByte(ALeft)^; b := PByte(ARight)^; end;
    2: begin a := PWord(ALeft)^; b := PWord(ARight)^; end;
    4: begin a := PCardinal(ALeft)^; b := PCardinal(ARight)^; end;
    8: begin a := PUInt64(ALeft)^; b := PUInt64(ARight)^; end;
  else
    Exit(CompareBytes(PByte(ALeft), PByte(ARight), ASize, ASize));
  end;
  if a < b then Result := -1 else if a > b then Result := 1 else Result := 0;
end;

function CompareSigned(ALeft, ARight: Pointer; ASize: Integer): Integer;
var
  a, b: Int64;
begin
  case ASize of
    1: begin a := PShortInt(ALeft)^; b := PShortInt(ARight)^; end;
    2: begin a := PSmallInt(ALeft)^; b := PSmallInt(ARight)^; end;
    4: begin a := PLongInt(ALeft)^; b := PLongInt(ARight)^; end;
  else
    a := PInt64(ALeft)^; b := PInt64(ARight)^;
  end;
  if a < b then Result := -1 else if a > b then Result := 1 else Result := 0;
end;

function CompareFloats(ALeft, ARight: Pointer; ASize: Integer): Integer;
var
  a, b: Double;
begin
  if ASize = 4 then
  begin
    a := PSingle(ALeft)^; b := PSingle(ARight)^;
  end
  else if ASize = 8 then
  begin
    a := PDouble(ALeft)^; b := PDouble(ARight)^;
  end
  else
  begin
    if PExtended(ALeft)^ < PExtended(ARight)^ then Exit(-1);
    if PExtended(ALeft)^ > PExtended(ARight)^ then Exit(1);
    Exit(0);
  end;
  if a < b then Result := -1 else if a > b then Result := 1 else Result := 0;
end;

function CompareWide(const ALeft, ARight: UnicodeString): Integer;
var
  i, n: Integer;
begin
  n := Length(ALeft);
  if Length(ARight) < n then n := Length(ARight);
  for i := 1 to n do
    if ALeft[i] <> ARight[i] then
    begin
      if Ord(ALeft[i]) < Ord(ARight[i]) then Exit(-1) else Exit(1);
    end;
  if Length(ALeft) < Length(ARight) then Result := -1
  else if Length(ALeft) > Length(ARight) then Result := 1
  else Result := 0;
end;

function CompareValuesOfKind(ALeft, ARight: Pointer; AKind, ASize: Integer): Integer;
begin
  case TTypeKind(AKind) of
    tkInteger, tkInt64, tkEnumeration: Result := CompareSigned(ALeft, ARight, ASize);
    tkFloat: Result := CompareFloats(ALeft, ARight, ASize);
    tkSString:
      Result := CompareBytes(PByte(@PShortStr(ALeft)^[1]), PByte(@PShortStr(ARight)^[1]),
        Length(PShortStr(ALeft)^), Length(PShortStr(ARight)^));
    tkAString, tkLString:
      Result := CompareBytes(PByte(PPointer(ALeft)^), PByte(PPointer(ARight)^),
        Length(PAnsiString(ALeft)^), Length(PAnsiString(ARight)^));
    tkWString, tkUString: Result := CompareWide(PUniStr(ALeft)^, PUniStr(ARight)^);
    tkVariant:
      if PVariant(ALeft)^ = PVariant(ARight)^ then Result := 0
      else if PVariant(ALeft)^ < PVariant(ARight)^ then Result := -1
      else Result := 1;
    tkRecord, tkSet, tkArray, tkMethod, tkObject:
      Result := CompareBytes(PByte(ALeft), PByte(ARight), ASize, ASize);
  else
    Result := CompareUnsigned(ALeft, ARight, ASize);
  end;
end;

function HashValueOfKind(AValue: Pointer; AKind, ASize: Integer): UInt32;
var
  d: Double;
  w: UnicodeString;
  c: Word;
  i: Integer;
  s: AnsiString;
begin
  case TTypeKind(AKind) of
    tkFloat:
      begin
        if ASize = 4 then d := PSingle(AValue)^
        else if ASize = 8 then d := PDouble(AValue)^
        else d := PExtended(AValue)^;
        if d = 0 then d := 0;   { -0.0 equals 0.0, so it hashes the same }
        Result := BytesHash(PByte(@d), 8);
      end;
    tkSString: Result := BytesHash(PByte(@PShortStr(AValue)^[1]), Length(PShortStr(AValue)^));
    tkAString, tkLString: Result := BytesHash(PByte(PPointer(AValue)^), Length(PAnsiString(AValue)^));
    tkWString, tkUString:
      begin
        w := PUniStr(AValue)^;
        Result := 0;
        for i := 1 to Length(w) do
        begin
          c := Ord(w[i]);
          Result := BytesHash(PByte(@c), 2, Result);
        end;
      end;
    tkVariant:
      begin
        s := PVariant(AValue)^;
        Result := BytesHash(PByte(PPointer(@s)^), Length(s));
      end;
  else
    Result := BytesHash(PByte(AValue), ASize);
  end;
end;

function KindOf(AInfo: Pointer): Integer;
var
  p: PTypeInfo;
begin
  p := AInfo;
  Result := Integer(p^.Kind);
  { an unsigned integer type orders as one }
  if (TTypeKind(Result) = tkInteger) and (GetTypeData(p) <> nil) and
     (GetTypeData(p)^.OrdType in [otUByte, otUWord, otULong, otUQWord]) then
    Result := Ord(tkQWord);
  {$ifdef PXX_CURRENCY64}
  { a Currency is stored as an Int64 }
  if (TTypeKind(Result) = tkFloat) and (GetTypeData(p) <> nil) and
     (GetTypeData(p)^.FloatType = ftCurr) then
    Result := Ord(tkInt64);
  {$endif}
end;

{ TComparer }

class function TComparer<T>.Default: IComparer<T>;
begin
  Result := TDefaultComparer<T>.Create;
end;

class function TComparer<T>.Construct(const AComparison: TOnComparison<T>): IComparer<T>;
begin
  Result := TDelegatedComparerEvents<T>.Create(AComparison);
end;

class function TComparer<T>.Construct(const AComparison: TComparisonFunc<T>): IComparer<T>;
begin
  Result := TDelegatedComparerFunc<T>.Create(AComparison);
end;

{$ifdef PXX_REFERENCE_TO}
class function TComparer<T>.Construct(const AComparison: TComparison<T>): IComparer<T>;
begin
  Result := TDelegatedComparer<T>.Create(AComparison);
end;

constructor TDelegatedComparer<T>.Create(const AComparison: TComparison<T>);
begin
  FComparison := AComparison;
end;

function TDelegatedComparer<T>.Compare(constref Left, Right: T): Integer;
begin
  Result := FComparison(Left, Right);
end;
{$endif}

constructor TDefaultComparer<T>.Create;
begin
  FKind := KindOf(TypeInfo(T));
end;

function TDefaultComparer<T>.Compare(constref Left, Right: T): Integer;
begin
  Result := CompareValuesOfKind(@Left, @Right, FKind, SizeOf(T));
end;

constructor TDelegatedComparerEvents<T>.Create(AComparison: TOnComparison<T>);
begin
  FComparison := AComparison;
end;

function TDelegatedComparerEvents<T>.Compare(constref Left, Right: T): Integer;
begin
  Result := FComparison(Left, Right);
end;

constructor TDelegatedComparerFunc<T>.Create(AComparison: TComparisonFunc<T>);
begin
  FComparison := AComparison;
end;

function TDelegatedComparerFunc<T>.Compare(constref Left, Right: T): Integer;
begin
  Result := FComparison(Left, Right);
end;

{ TEqualityComparer }

class function TEqualityComparer<T>.Default: IEqualityComparer<T>;
begin
  Result := TDefaultEqualityComparer<T>.Create;
end;

class function TEqualityComparer<T>.Construct(const AEquality: TOnEqualityComparison<T>;
  const AHasher: TOnHasher<T>): IEqualityComparer<T>;
begin
  Result := TDelegatedEqualityComparerEvents<T>.Create(AEquality, AHasher);
end;

class function TEqualityComparer<T>.Construct(const AEquality: TEqualityComparisonFunc<T>;
  const AHasher: THasherFunc<T>): IEqualityComparer<T>;
begin
  Result := TDelegatedEqualityComparerFunc<T>.Create(AEquality, AHasher);
end;

{$ifdef PXX_REFERENCE_TO}
class function TEqualityComparer<T>.Construct(const AEquality: TEqualityComparison<T>;
  const AHasher: THasher<T>): IEqualityComparer<T>;
begin
  Result := TDelegatedEqualityComparer<T>.Create(AEquality, AHasher);
end;

constructor TDelegatedEqualityComparer<T>.Create(const AEquality: TEqualityComparison<T>;
  const AHasher: THasher<T>);
begin
  FEquality := AEquality;
  FHasher := AHasher;
end;

function TDelegatedEqualityComparer<T>.Equals(constref Left, Right: T): Boolean;
begin
  Result := FEquality(Left, Right);
end;

function TDelegatedEqualityComparer<T>.GetHashCode(constref Value: T): UInt32;
begin
  Result := UInt32(FHasher(Value));
end;
{$endif}

constructor TDefaultEqualityComparer<T>.Create;
begin
  FKind := KindOf(TypeInfo(T));
end;

function TDefaultEqualityComparer<T>.Equals(constref Left, Right: T): Boolean;
begin
  Result := CompareValuesOfKind(@Left, @Right, FKind, SizeOf(T)) = 0;
end;

function TDefaultEqualityComparer<T>.GetHashCode(constref Value: T): UInt32;
begin
  Result := HashValueOfKind(@Value, FKind, SizeOf(T));
end;

constructor TDelegatedEqualityComparerEvents<T>.Create(const AEquality: TOnEqualityComparison<T>;
  const AHasher: TOnHasher<T>);
begin
  FEquality := AEquality;
  FHasher := AHasher;
end;

function TDelegatedEqualityComparerEvents<T>.Equals(constref Left, Right: T): Boolean;
begin
  Result := FEquality(Left, Right);
end;

function TDelegatedEqualityComparerEvents<T>.GetHashCode(constref Value: T): UInt32;
begin
  Result := FHasher(Value);
end;

constructor TDelegatedEqualityComparerFunc<T>.Create(const AEquality: TEqualityComparisonFunc<T>;
  const AHasher: THasherFunc<T>);
begin
  FEquality := AEquality;
  FHasher := AHasher;
end;

function TDelegatedEqualityComparerFunc<T>.Equals(constref Left, Right: T): Boolean;
begin
  Result := FEquality(Left, Right);
end;

function TDelegatedEqualityComparerFunc<T>.GetHashCode(constref Value: T): UInt32;
begin
  Result := FHasher(Value);
end;

end.
