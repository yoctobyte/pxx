{ SPDX-License-Identifier: Zlib }
unit gset;
{ An ordered set; of fcl-stl by its interface. A height-balanced tree with parent
  links: an iterator stays good while other values come and go. TCompare.c(a, b)
  says that a comes before b. As in fpc the caller frees an iterator, a search
  that finds nothing gives nil, and `for x in it` starts AFTER the place where
  `it` stands. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

type
  generic TSetIterator<T, TNode> = class
  public
  type
    PNode = ^TNode;
    TLSetIterator = specialize TSetIterator<T, TNode>;
  var
    FNode: PNode;
    function GetData: T; inline;
    function Next: Boolean;
    function MoveNext: Boolean; inline;
    function GetEnumerator: TLSetIterator; inline;
    function Prev: Boolean;
    property Data: T read GetData;
    property Current: T read GetData;
  end;

  generic TSet<T, TCompare> = class
  public
  type
    PNode = ^Node;
    Node = record
      Data: T;
      Left, Right, Parent: PNode;
      Height: LongInt;
    end;
    TIterator = specialize TSetIterator<T, Node>;
  private
  var
    FBase, FFound: PNode;
    FSize: SizeUInt;
    procedure FreeAll(n: PNode);
    function Balanced(n: PNode): PNode;
    function RotLeft(n: PNode): PNode;
    function RotRight(n: PNode): PNode;
    function Put(n: PNode; const value: T): PNode;
    function CutMin(n: PNode): PNode;
    function Cut(n: PNode; const value: T): PNode;
    function Iter(n: PNode): TIterator;
  public
    constructor Create;
    destructor Destroy; override;
    function Find(value: T): TIterator;
    function FindLess(value: T): TIterator;
    function FindLessEqual(value: T): TIterator;
    function FindGreater(value: T): TIterator;
    function FindGreaterEqual(value: T): TIterator;
    function InsertAndGetIterator(value: T): TIterator;
    procedure Insert(value: T);
    function Min: TIterator;
    function Max: TIterator;
    procedure Delete(value: T);
    function Size: SizeUInt;
    function IsEmpty: Boolean;
    function NFind(value: T): PNode;
    function NFindLess(value: T): PNode;
    function NFindLessEqual(value: T): PNode;
    function NFindGreater(value: T): PNode;
    function NFindGreaterEqual(value: T): PNode;
    function NInsert(value: T): PNode;
    function NMin: PNode;
    function NMax: PNode;
  end;

implementation

function TSetIterator.GetData: T;
begin
  Result := FNode^.Data;
end;

function TSetIterator.Next: Boolean;
{ False at the last one, and the iterator stays there }
var n: PNode;
begin
  Result := False;
  if FNode = nil then Exit;
  n := FNode;
  if n^.Right <> nil then
  begin
    n := n^.Right;
    while n^.Left <> nil do n := n^.Left;
  end
  else
  begin
    while (n^.Parent <> nil) and (n^.Parent^.Right = n) do n := n^.Parent;
    n := n^.Parent;
    if n = nil then Exit;
  end;
  FNode := n;
  Result := True;
end;

function TSetIterator.Prev: Boolean;
var n: PNode;
begin
  Result := False;
  if FNode = nil then Exit;
  n := FNode;
  if n^.Left <> nil then
  begin
    n := n^.Left;
    while n^.Right <> nil do n := n^.Right;
  end
  else
  begin
    while (n^.Parent <> nil) and (n^.Parent^.Left = n) do n := n^.Parent;
    n := n^.Parent;
    if n = nil then Exit;
  end;
  FNode := n;
  Result := True;
end;

function TSetIterator.MoveNext: Boolean;
begin
  Result := Next;
end;

function TSetIterator.GetEnumerator: TLSetIterator;
begin
  Result := Self;
end;

constructor TSet.Create;
begin
  inherited Create;
  FBase := nil;
  FSize := 0;
end;

destructor TSet.Destroy;
begin
  FreeAll(FBase);
  inherited Destroy;
end;

procedure TSet.FreeAll(n: PNode);
begin
  if n = nil then Exit;
  FreeAll(n^.Left);
  FreeAll(n^.Right);
  Dispose(n);
end;

function TSet.RotLeft(n: PNode): PNode;
var r: PNode; a, b: LongInt;
begin
  r := n^.Right;
  n^.Right := r^.Left;
  if n^.Right <> nil then n^.Right^.Parent := n;
  r^.Left := n;
  r^.Parent := n^.Parent;
  n^.Parent := r;
  a := 0; b := 0;
  if n^.Left <> nil then a := n^.Left^.Height;
  if n^.Right <> nil then b := n^.Right^.Height;
  if b > a then a := b;
  n^.Height := a + 1;
  b := 0;
  if r^.Right <> nil then b := r^.Right^.Height;
  if n^.Height > b then b := n^.Height;
  r^.Height := b + 1;
  Result := r;
end;

function TSet.RotRight(n: PNode): PNode;
var l: PNode; a, b: LongInt;
begin
  l := n^.Left;
  n^.Left := l^.Right;
  if n^.Left <> nil then n^.Left^.Parent := n;
  l^.Right := n;
  l^.Parent := n^.Parent;
  n^.Parent := l;
  a := 0; b := 0;
  if n^.Left <> nil then a := n^.Left^.Height;
  if n^.Right <> nil then b := n^.Right^.Height;
  if b > a then a := b;
  n^.Height := a + 1;
  b := 0;
  if l^.Left <> nil then b := l^.Left^.Height;
  if n^.Height > b then b := n^.Height;
  l^.Height := b + 1;
  Result := l;
end;

function TSet.Balanced(n: PNode): PNode;
{ n with the right height and shape again; n^.Parent is kept in the answer }
var a, b, c, d: LongInt; k: PNode;
begin
  a := 0; b := 0;
  if n^.Left <> nil then begin a := n^.Left^.Height; n^.Left^.Parent := n; end;
  if n^.Right <> nil then begin b := n^.Right^.Height; n^.Right^.Parent := n; end;
  if (a <= b + 1) and (b <= a + 1) then
  begin
    if b > a then a := b;
    n^.Height := a + 1;
    Exit(n);
  end;
  c := 0; d := 0;
  if a > b then
  begin
    k := n^.Left;
    if k^.Left <> nil then c := k^.Left^.Height;
    if k^.Right <> nil then d := k^.Right^.Height;
    if d > c then n^.Left := RotLeft(k);
    Result := RotRight(n);
  end
  else
  begin
    k := n^.Right;
    if k^.Left <> nil then c := k^.Left^.Height;
    if k^.Right <> nil then d := k^.Right^.Height;
    if c > d then n^.Right := RotRight(k);
    Result := RotLeft(n);
  end;
end;

function TSet.Put(n: PNode; const value: T): PNode;
begin
  if n = nil then
  begin
    New(Result);
    Result^.Data := value;
    Result^.Left := nil;
    Result^.Right := nil;
    Result^.Parent := nil;
    Result^.Height := 1;
    FFound := Result;
    Inc(FSize);
    Exit;
  end;
  if TCompare.c(value, n^.Data) then n^.Left := Put(n^.Left, value)
  else if TCompare.c(n^.Data, value) then n^.Right := Put(n^.Right, value)
  else
  begin
    FFound := n;
    Exit(n);
  end;
  Result := Balanced(n);
end;

function TSet.CutMin(n: PNode): PNode;
{ the leftmost node goes to FFound; the rest is the answer }
begin
  if n^.Left = nil then
  begin
    FFound := n;
    Exit(n^.Right);
  end;
  n^.Left := CutMin(n^.Left);
  Result := Balanced(n);
end;

function TSet.Cut(n: PNode; const value: T): PNode;
var l, r, m: PNode;
begin
  if n = nil then Exit(nil);
  if TCompare.c(value, n^.Data) then n^.Left := Cut(n^.Left, value)
  else if TCompare.c(n^.Data, value) then n^.Right := Cut(n^.Right, value)
  else
  begin
    l := n^.Left;
    r := n^.Right;
    Dispose(n);
    Dec(FSize);
    if r = nil then Exit(l);
    r := CutMin(r);
    m := FFound;
    m^.Left := l;
    m^.Right := r;
    Exit(Balanced(m));
  end;
  Result := Balanced(n);
end;

function TSet.NInsert(value: T): PNode;
begin
  FBase := Put(FBase, value);
  FBase^.Parent := nil;
  Result := FFound;
end;

procedure TSet.Insert(value: T);
begin
  NInsert(value);
end;

procedure TSet.Delete(value: T);
begin
  FBase := Cut(FBase, value);
  if FBase <> nil then FBase^.Parent := nil;
end;

function TSet.Size: SizeUInt;
begin
  Result := FSize;
end;

function TSet.IsEmpty: Boolean;
begin
  Result := FSize = 0;
end;

function TSet.NFind(value: T): PNode;
begin
  Result := FBase;
  while Result <> nil do
    if TCompare.c(value, Result^.Data) then Result := Result^.Left
    else if TCompare.c(Result^.Data, value) then Result := Result^.Right
    else Exit;
end;

function TSet.NFindLess(value: T): PNode;
var n: PNode;
begin
  Result := nil;
  n := FBase;
  while n <> nil do
    if TCompare.c(n^.Data, value) then begin Result := n; n := n^.Right; end
    else n := n^.Left;
end;

function TSet.NFindLessEqual(value: T): PNode;
var n: PNode;
begin
  Result := nil;
  n := FBase;
  while n <> nil do
    if TCompare.c(value, n^.Data) then n := n^.Left
    else begin Result := n; n := n^.Right; end;
end;

function TSet.NFindGreater(value: T): PNode;
var n: PNode;
begin
  Result := nil;
  n := FBase;
  while n <> nil do
    if TCompare.c(value, n^.Data) then begin Result := n; n := n^.Left; end
    else n := n^.Right;
end;

function TSet.NFindGreaterEqual(value: T): PNode;
var n: PNode;
begin
  Result := nil;
  n := FBase;
  while n <> nil do
    if TCompare.c(n^.Data, value) then n := n^.Right
    else begin Result := n; n := n^.Left; end;
end;

function TSet.NMin: PNode;
begin
  Result := FBase;
  if Result <> nil then
    while Result^.Left <> nil do Result := Result^.Left;
end;

function TSet.NMax: PNode;
begin
  Result := FBase;
  if Result <> nil then
    while Result^.Right <> nil do Result := Result^.Right;
end;

function TSet.Iter(n: PNode): TIterator;
begin
  if n = nil then Exit(nil);
  Result := TIterator.Create;
  Result.FNode := n;
end;

function TSet.Find(value: T): TIterator;
begin
  Result := Iter(NFind(value));
end;

function TSet.FindLess(value: T): TIterator;
begin
  Result := Iter(NFindLess(value));
end;

function TSet.FindLessEqual(value: T): TIterator;
begin
  Result := Iter(NFindLessEqual(value));
end;

function TSet.FindGreater(value: T): TIterator;
begin
  Result := Iter(NFindGreater(value));
end;

function TSet.FindGreaterEqual(value: T): TIterator;
begin
  Result := Iter(NFindGreaterEqual(value));
end;

function TSet.InsertAndGetIterator(value: T): TIterator;
begin
  Result := Iter(NInsert(value));
end;

function TSet.Min: TIterator;
begin
  Result := Iter(NMin);
end;

function TSet.Max: TIterator;
begin
  Result := Iter(NMax);
end;

end.
