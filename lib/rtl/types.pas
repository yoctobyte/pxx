{ SPDX-License-Identifier: Zlib }
unit types;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ FPC's Types: points, sizes and rectangles in whole numbers and in Single, the
  dynamic array names, TDuplicates and TValueRelationship. Own code; names and
  results are fpc's, checked against it. A rectangle is empty when its right or
  bottom edge is not beyond the left or top one; its right and bottom edges do
  not belong to it.

  Not here: the COM constants and interfaces (IStream, STG_...), the X11
  names, and TBitConverter. }

interface

type
  TBooleanDynArray = array of Boolean;
  TByteDynArray = array of Byte;
  TCardinalDynArray = array of Cardinal;
  TInt64DynArray = array of Int64;
  TIntegerDynArray = array of Integer;
  TLongWordDynArray = array of LongWord;
  TPointerDynArray = array of Pointer;
  TQWordDynArray = array of QWord;
  TShortIntDynArray = array of ShortInt;
  TSmallIntDynArray = array of SmallInt;
  TStringDynArray = array of AnsiString;
  TObjectDynArray = array of TObject;
  TWideStringDynArray = array of WideString;
  TWordDynArray = array of Word;
  TSingleDynArray = array of Single;
  TDoubleDynArray = array of Double;

  { -1 / 0 / +1 comparison result (Math.CompareValue, list sorters). }
  TValueRelationship = -1..1;

  { List insert policy on a duplicate key (fgl / TStringList.Duplicates). }
  TDuplicates = (dupIgnore, dupAccept, dupError);

  TArray4IntegerType = array[0..3] of LongInt;

  PSmallPoint = ^TSmallPoint;
  TSmallPoint = record
    X: SmallInt;
    Y: SmallInt;
  end;

  PSize = ^TSize;
  TSize = record
    cx: LongInt;
    cy: LongInt;
  public
    constructor Create(ax, ay: LongInt); overload;
    constructor Create(asz: TSize); overload;
    function Add(const asz: TSize): TSize;
    function Distance(const asz: TSize): Double;
    function IsZero: Boolean;
    function Subtract(const asz: TSize): TSize;
    {$ifdef PXX_UNIT_CLASS_OPERATOR}
    class operator = (const asz1, asz2: TSize): Boolean;
    class operator <> (const asz1, asz2: TSize): Boolean;
    class operator + (const asz1, asz2: TSize): TSize;
    class operator - (const asz1, asz2: TSize): TSize;
    {$endif}
    property Width: LongInt read cx write cx;
    property Height: LongInt read cy write cy;
  end;

  PPoint = ^TPoint;
  TPoint = record
    X: LongInt;
    Y: LongInt;
  public
    constructor Create(ax, ay: LongInt); overload;
    constructor Create(apt: TPoint); overload;
    class function Zero: TPoint; static;
    function Add(const apt: TPoint): TPoint;
    function Distance(const apt: TPoint): Double;
    function IsZero: Boolean;
    function Subtract(const apt: TPoint): TPoint;
    procedure SetLocation(const apt: TPoint); overload;
    procedure SetLocation(ax, ay: LongInt); overload;
    procedure Offset(const apt: TPoint); overload;
    procedure Offset(dx, dy: LongInt); overload;
    class function PointInCircle(const apt, acenter: TPoint; const aradius: Integer): Boolean; static;
    {$ifdef PXX_UNIT_CLASS_OPERATOR}
    class operator = (const apt1, apt2: TPoint): Boolean;
    class operator <> (const apt1, apt2: TPoint): Boolean;
    class operator + (const apt1, apt2: TPoint): TPoint;
    class operator - (const apt1, apt2: TPoint): TPoint;
    class operator Implicit (const aspt: TSmallPoint): TPoint;
    class operator Explicit (const apt: TPoint): TSmallPoint;
    {$endif}
  end;

  TSplitRectType = (srLeft, srRight, srTop, srBottom);

  PRect = ^TRect;
  TRect = record
  private
    function GetHeight: LongInt;
    function GetLocation: TPoint;
    function GetSize: TSize;
    function GetWidth: LongInt;
    procedure SetHeight(AValue: LongInt);
    procedure SetSize(AValue: TSize);
    procedure SetWidth(AValue: LongInt);
  public
    constructor Create(Origin: TPoint); overload;
    constructor Create(Origin: TPoint; AWidth, AHeight: LongInt); overload;
    constructor Create(ALeft, ATop, ARight, ABottom: LongInt); overload;
    constructor Create(P1, P2: TPoint; Normalize: Boolean = False); overload;
    constructor Create(R: TRect; Normalize: Boolean = False); overload;
    {$ifdef PXX_UNIT_CLASS_OPERATOR}
    class operator = (L, R: TRect): Boolean;
    class operator <> (L, R: TRect): Boolean;
    class operator + (L, R: TRect): TRect;   { the smallest around both }
    class operator * (L, R: TRect): TRect;   { what they share }
    {$endif}
    class function Empty: TRect; static;
    procedure NormalizeRect;
    function IsEmpty: Boolean;
    function Contains(Pt: TPoint): Boolean; overload;
    function Contains(R: TRect): Boolean; overload;
    function IntersectsWith(R: TRect): Boolean;
    class function Intersect(R1: TRect; R2: TRect): TRect; static; overload;
    procedure Intersect(R: TRect); overload;
    class function Union(R1, R2: TRect): TRect; static; overload;
    procedure Union(R: TRect); overload;
    class function Union(const Points: array of TPoint): TRect; static; overload;
    procedure Offset(DX, DY: LongInt); overload;
    procedure Offset(DP: TPoint); overload;
    procedure SetLocation(X, Y: LongInt); overload;
    procedure SetLocation(P: TPoint); overload;
    procedure Inflate(DX, DY: LongInt); overload;
    procedure Inflate(DL, DT, DR, DB: LongInt); overload;
    function CenterPoint: TPoint;
    function SplitRect(SplitType: TSplitRectType; ASize: LongInt): TRect; overload;
    function SplitRect(SplitType: TSplitRectType; Percent: Double): TRect; overload;
    property Height: LongInt read GetHeight write SetHeight;
    property Width: LongInt read GetWidth write SetWidth;
    property Size: TSize read GetSize write SetSize;
    property Location: TPoint read GetLocation write SetLocation;
    case LongInt of
      0: (Left, Top, Right, Bottom: LongInt);
      1: (TopLeft, BottomRight: TPoint);
      2: (Vector: TArray4IntegerType);
  end;

  PPointF = ^TPointF;
  TPointF = record
    x, y: Single;
  public
    function Add(const apt: TPoint): TPointF; overload;
    function Add(const apt: TPointF): TPointF; overload;
    function Distance(const apt: TPointF): Single;
    function DotProduct(const apt: TPointF): Single;
    function IsZero: Boolean;
    function Subtract(const apt: TPointF): TPointF; overload;
    function Subtract(const apt: TPoint): TPointF; overload;
    procedure SetLocation(const apt: TPointF); overload;
    procedure SetLocation(const apt: TPoint); overload;
    procedure SetLocation(ax, ay: LongInt); overload;
    procedure Offset(const apt: TPointF); overload;
    procedure Offset(const apt: TPoint); overload;
    procedure Offset(dx, dy: LongInt); overload;
    function Scale(afactor: Single): TPointF;
    function Ceiling: TPoint;
    function Truncate: TPoint;
    function Floor: TPoint;
    function Round: TPoint;
    function Length: Single;
    class function Create(const ax, ay: Single): TPointF; static; overload;
    class function Create(const apt: TPoint): TPointF; static; overload;
    {$ifdef PXX_UNIT_CLASS_OPERATOR}
    class operator = (const apt1, apt2: TPointF): Boolean;
    class operator <> (const apt1, apt2: TPointF): Boolean;
    class operator + (const apt1, apt2: TPointF): TPointF;
    class operator - (const apt1, apt2: TPointF): TPointF;
    class operator - (const apt1: TPointF): TPointF;
    class operator * (const apt1, apt2: TPointF): Single;   { the scalar product }
    class operator * (const apt1: TPointF; afactor: Single): TPointF;
    class operator * (afactor: Single; const apt1: TPointF): TPointF;
    {$endif}
  end;

  PRectF = ^TRectF;
  TRectF = record
  private
    function GetHeight: Single;
    function GetWidth: Single;
    procedure SetHeight(AValue: Single);
    procedure SetWidth(AValue: Single);
  public
    function Union(const r: TRectF): TRectF;
    procedure Offset(const dx, dy: Single);
    property Width: Single read GetWidth write SetWidth;
    property Height: Single read GetHeight write SetHeight;
    case Integer of
      0: (Left, Top, Right, Bottom: Single);
      1: (TopLeft, BottomRight: TPointF);
  end;

const
  LessThanValue    = TValueRelationship(-1);
  EqualsValue      = TValueRelationship(0);
  GreaterThanValue = TValueRelationship(1);

function EqualRect(const r1, r2: TRect): Boolean;
function Rect(ALeft, ATop, ARight, ABottom: LongInt): TRect;
function Bounds(ALeft, ATop, AWidth, AHeight: LongInt): TRect;
function Point(AX, AY: LongInt): TPoint;
function SmallPoint(AX, AY: SmallInt): TSmallPoint;
function PtInRect(const R: TRect; const p: TPoint): Boolean;
{ False, and an all-zero R, when the result is empty }
function IntersectRect(var R: TRect; const R1, R2: TRect): Boolean;
function UnionRect(var R: TRect; const R1, R2: TRect): Boolean;
function IsRectEmpty(const R: TRect): Boolean;
function OffsetRect(var R: TRect; DX: Integer; DY: Integer): Boolean;
function CenterPoint(const R: TRect): TPoint;
function InflateRect(var R: TRect; dx: Integer; dy: Integer): Boolean;
function Size(ACX, ACY: LongInt): TSize; overload;
function Size(const ARect: TRect): TSize; overload;
function RectWidth(const R: TRect): LongInt;
function RectHeight(const R: TRect): LongInt;

implementation

function FloorOf(v: Double): LongInt;
begin
  Result := Trunc(v);
  if v < Result then Dec(Result);
end;

function CeilOf(v: Double): LongInt;
begin
  Result := Trunc(v);
  if v > Result then Inc(Result);
end;

{ here, outside TPointF, where Round is still System's }
function RoundOf(v: Double): LongInt;
begin
  Result := Round(v);
end;

{ ---- TSize ---- }

constructor TSize.Create(ax, ay: LongInt);
begin
  cx := ax;
  cy := ay;
end;

constructor TSize.Create(asz: TSize);
begin
  cx := asz.cx;
  cy := asz.cy;
end;

function TSize.Add(const asz: TSize): TSize;
begin
  Result.cx := cx + asz.cx;
  Result.cy := cy + asz.cy;
end;

function TSize.Distance(const asz: TSize): Double;
var dx, dy: Double;
begin
  dx := cx - asz.cx;
  dy := cy - asz.cy;
  Result := Sqrt(dx * dx + dy * dy);
end;

function TSize.IsZero: Boolean;
begin
  Result := (cx = 0) and (cy = 0);
end;

function TSize.Subtract(const asz: TSize): TSize;
begin
  Result.cx := cx - asz.cx;
  Result.cy := cy - asz.cy;
end;

{ ---- TPoint ---- }

constructor TPoint.Create(ax, ay: LongInt);
begin
  X := ax;
  Y := ay;
end;

constructor TPoint.Create(apt: TPoint);
begin
  X := apt.X;
  Y := apt.Y;
end;

class function TPoint.Zero: TPoint;
begin
  Result.X := 0;
  Result.Y := 0;
end;

procedure TPoint.SetLocation(ax, ay: LongInt);
begin
  X := ax;
  Y := ay;
end;

procedure TPoint.SetLocation(const apt: TPoint);
begin
  X := apt.X;
  Y := apt.Y;
end;

procedure TPoint.Offset(dx, dy: LongInt);
begin
  X := X + dx;
  Y := Y + dy;
end;

procedure TPoint.Offset(const apt: TPoint);
begin
  X := X + apt.X;
  Y := Y + apt.Y;
end;

function TPoint.IsZero: Boolean;
begin
  Result := (X = 0) and (Y = 0);
end;

function TPoint.Add(const apt: TPoint): TPoint;
begin
  Result.X := X + apt.X;
  Result.Y := Y + apt.Y;
end;

function TPoint.Distance(const apt: TPoint): Double;
var dx, dy: Double;
begin
  dx := apt.X;
  dx := dx - X;
  dy := apt.Y;
  dy := dy - Y;
  Result := Sqrt(dx * dx + dy * dy);
end;

function TPoint.Subtract(const apt: TPoint): TPoint;
begin
  Result.X := X - apt.X;
  Result.Y := Y - apt.Y;
end;

class function TPoint.PointInCircle(const apt, acenter: TPoint; const aradius: Integer): Boolean;
begin
  Result := apt.Distance(acenter) <= aradius;
end;

{ ---- the functions ---- }

function EqualRect(const r1, r2: TRect): Boolean;
begin
  Result := (r1.Left = r2.Left) and (r1.Right = r2.Right) and
            (r1.Top = r2.Top) and (r1.Bottom = r2.Bottom);
end;

function Point(AX, AY: LongInt): TPoint;
begin
  Result.X := AX;
  Result.Y := AY;
end;

function SmallPoint(AX, AY: SmallInt): TSmallPoint;
begin
  Result.X := AX;
  Result.Y := AY;
end;

function Size(ACX, ACY: LongInt): TSize;
begin
  Result.cx := ACX;
  Result.cy := ACY;
end;

function Size(const ARect: TRect): TSize;
begin
  Result.cx := ARect.Right - ARect.Left;
  Result.cy := ARect.Bottom - ARect.Top;
end;

function Rect(ALeft, ATop, ARight, ABottom: LongInt): TRect;
begin
  Result.Left := ALeft;
  Result.Top := ATop;
  Result.Right := ARight;
  Result.Bottom := ABottom;
end;

function Bounds(ALeft, ATop, AWidth, AHeight: LongInt): TRect;
begin
  Result.Left := ALeft;
  Result.Top := ATop;
  Result.Right := ALeft + AWidth;
  Result.Bottom := ATop + AHeight;
end;

function RectWidth(const R: TRect): LongInt;
begin
  Result := R.Right - R.Left;
end;

function RectHeight(const R: TRect): LongInt;
begin
  Result := R.Bottom - R.Top;
end;

function PtInRect(const R: TRect; const p: TPoint): Boolean;
begin
  Result := (p.X >= R.Left) and (p.X < R.Right) and (p.Y >= R.Top) and (p.Y < R.Bottom);
end;

function IsRectEmpty(const R: TRect): Boolean;
begin
  Result := (R.Right <= R.Left) or (R.Bottom <= R.Top);
end;

{ R1 and R2 may be R itself: the edges are worked out first }
function EdgesToRect(var R: TRect; l, t, rr, b: LongInt): Boolean;
begin
  Result := (rr > l) and (b > t);
  if not Result then
  begin
    l := 0; t := 0; rr := 0; b := 0;
  end;
  R.Left := l;
  R.Top := t;
  R.Right := rr;
  R.Bottom := b;
end;

function IntersectRect(var R: TRect; const R1, R2: TRect): Boolean;
var l, t, rr, b: LongInt;
begin
  l := R1.Left;    if R2.Left > l then l := R2.Left;
  t := R1.Top;     if R2.Top > t then t := R2.Top;
  rr := R1.Right;  if R2.Right < rr then rr := R2.Right;
  b := R1.Bottom;  if R2.Bottom < b then b := R2.Bottom;
  Result := EdgesToRect(R, l, t, rr, b);
end;

function UnionRect(var R: TRect; const R1, R2: TRect): Boolean;
var l, t, rr, b: LongInt;
begin
  l := R1.Left;    if R2.Left < l then l := R2.Left;
  t := R1.Top;     if R2.Top < t then t := R2.Top;
  rr := R1.Right;  if R2.Right > rr then rr := R2.Right;
  b := R1.Bottom;  if R2.Bottom > b then b := R2.Bottom;
  Result := EdgesToRect(R, l, t, rr, b);
end;

function OffsetRect(var R: TRect; DX: Integer; DY: Integer): Boolean;
begin
  Result := Pointer(@R) <> nil;
  if not Result then Exit;
  R.Left := R.Left + DX;
  R.Top := R.Top + DY;
  R.Right := R.Right + DX;
  R.Bottom := R.Bottom + DY;
end;

function InflateRect(var R: TRect; dx: Integer; dy: Integer): Boolean;
begin
  Result := Pointer(@R) <> nil;
  if not Result then Exit;
  R.Left := R.Left - dx;
  R.Top := R.Top - dy;
  R.Right := R.Right + dx;
  R.Bottom := R.Bottom + dy;
end;

function CenterPoint(const R: TRect): TPoint;

  { from the smaller one, rounded down }
  function Mid(a, b: LongInt): LongInt;
  begin
    if a < b then Result := a + (b - a) div 2
    else Result := b + (a - b) div 2;
  end;

begin
  Result.X := Mid(R.Left, R.Right);
  Result.Y := Mid(R.Top, R.Bottom);
end;

{ ---- TRect ---- }

constructor TRect.Create(Origin: TPoint);
begin
  Left := Origin.X;
  Top := Origin.Y;
  Right := Origin.X;
  Bottom := Origin.Y;
end;

constructor TRect.Create(Origin: TPoint; AWidth, AHeight: LongInt);
begin
  Left := Origin.X;
  Top := Origin.Y;
  Right := Origin.X + AWidth;
  Bottom := Origin.Y + AHeight;
end;

constructor TRect.Create(ALeft, ATop, ARight, ABottom: LongInt);
begin
  Left := ALeft;
  Top := ATop;
  Right := ARight;
  Bottom := ABottom;
end;

constructor TRect.Create(P1, P2: TPoint; Normalize: Boolean);
begin
  Left := P1.X;
  Top := P1.Y;
  Right := P2.X;
  Bottom := P2.Y;
  if Normalize then NormalizeRect;
end;

constructor TRect.Create(R: TRect; Normalize: Boolean);
begin
  Left := R.Left;
  Top := R.Top;
  Right := R.Right;
  Bottom := R.Bottom;
  if Normalize then NormalizeRect;
end;

class function TRect.Empty: TRect;
begin
  Result := Rect(0, 0, 0, 0);
end;

procedure TRect.NormalizeRect;
var v: LongInt;
begin
  if Top > Bottom then
  begin
    v := Top;
    Top := Bottom;
    Bottom := v;
  end;
  if Left > Right then
  begin
    v := Left;
    Left := Right;
    Right := v;
  end;
end;

function TRect.IsEmpty: Boolean;
begin
  Result := (Right <= Left) or (Bottom <= Top);
end;

function TRect.Contains(Pt: TPoint): Boolean;
begin
  Result := (Pt.X >= Left) and (Pt.X < Right) and (Pt.Y >= Top) and (Pt.Y < Bottom);
end;

function TRect.Contains(R: TRect): Boolean;
begin
  Result := (Left <= R.Left) and (R.Right <= Right) and (Top <= R.Top) and (R.Bottom <= Bottom);
end;

function TRect.IntersectsWith(R: TRect): Boolean;
begin
  Result := (Left < R.Right) and (R.Left < Right) and (Top < R.Bottom) and (R.Top < Bottom);
end;

class function TRect.Intersect(R1: TRect; R2: TRect): TRect;
begin
  IntersectRect(Result, R1, R2);
end;

procedure TRect.Intersect(R: TRect);
begin
  IntersectRect(Self, Self, R);
end;

class function TRect.Union(R1, R2: TRect): TRect;
begin
  UnionRect(Result, R1, R2);
end;

procedure TRect.Union(R: TRect);
begin
  UnionRect(Self, Self, R);
end;

class function TRect.Union(const Points: array of TPoint): TRect;
var i: Integer;
begin
  Result := Rect(0, 0, 0, 0);
  for i := 0 to High(Points) do
  begin
    if (i = 0) or (Points[i].X < Result.Left) then Result.Left := Points[i].X;
    if (i = 0) or (Points[i].X > Result.Right) then Result.Right := Points[i].X;
    if (i = 0) or (Points[i].Y < Result.Top) then Result.Top := Points[i].Y;
    if (i = 0) or (Points[i].Y > Result.Bottom) then Result.Bottom := Points[i].Y;
  end;
end;

procedure TRect.Offset(DX, DY: LongInt);
begin
  OffsetRect(Self, DX, DY);
end;

procedure TRect.Offset(DP: TPoint);
begin
  OffsetRect(Self, DP.X, DP.Y);
end;

procedure TRect.SetLocation(X, Y: LongInt);
begin
  OffsetRect(Self, X - Left, Y - Top);
end;

procedure TRect.SetLocation(P: TPoint);
begin
  OffsetRect(Self, P.X - Left, P.Y - Top);
end;

procedure TRect.Inflate(DX, DY: LongInt);
begin
  InflateRect(Self, DX, DY);
end;

procedure TRect.Inflate(DL, DT, DR, DB: LongInt);
begin
  Left := Left - DL;
  Top := Top - DT;
  Right := Right + DR;
  Bottom := Bottom + DB;
end;

function TRect.CenterPoint: TPoint;
begin
  Result.X := (Right - Left) div 2 + Left;
  Result.Y := (Bottom - Top) div 2 + Top;
end;

function TRect.SplitRect(SplitType: TSplitRectType; ASize: LongInt): TRect;
begin
  Result := Rect(Left, Top, Right, Bottom);
  case SplitType of
    srLeft: Result.Right := Left + ASize;
    srRight: Result.Left := Right - ASize;
    srTop: Result.Bottom := Top + ASize;
    srBottom: Result.Top := Bottom - ASize;
  end;
end;

function TRect.SplitRect(SplitType: TSplitRectType; Percent: Double): TRect;
var n: LongInt;
begin
  if SplitType in [srLeft, srRight] then n := Trunc(Percent * (Right - Left))
  else n := Trunc(Percent * (Bottom - Top));
  Result := SplitRect(SplitType, n);
end;

function TRect.GetWidth: LongInt;
begin
  Result := Right - Left;
end;

function TRect.GetHeight: LongInt;
begin
  Result := Bottom - Top;
end;

function TRect.GetLocation: TPoint;
begin
  Result.X := Left;
  Result.Y := Top;
end;

function TRect.GetSize: TSize;
begin
  Result.cx := Right - Left;
  Result.cy := Bottom - Top;
end;

procedure TRect.SetWidth(AValue: LongInt);
begin
  Right := Left + AValue;
end;

procedure TRect.SetHeight(AValue: LongInt);
begin
  Bottom := Top + AValue;
end;

procedure TRect.SetSize(AValue: TSize);
begin
  Right := Left + AValue.cx;
  Bottom := Top + AValue.cy;
end;

{ ---- TPointF ---- }

function PtF(ax, ay: Single): TPointF;
begin
  Result.x := ax;
  Result.y := ay;
end;

class function TPointF.Create(const ax, ay: Single): TPointF;
begin
  Result.x := ax;
  Result.y := ay;
end;

class function TPointF.Create(const apt: TPoint): TPointF;
begin
  Result.x := apt.X;
  Result.y := apt.Y;
end;

function TPointF.Add(const apt: TPoint): TPointF;
begin
  Result := PtF(x + apt.X, y + apt.Y);
end;

function TPointF.Add(const apt: TPointF): TPointF;
begin
  Result := PtF(x + apt.x, y + apt.y);
end;

function TPointF.Subtract(const apt: TPointF): TPointF;
begin
  Result := PtF(x - apt.x, y - apt.y);
end;

function TPointF.Subtract(const apt: TPoint): TPointF;
begin
  Result := PtF(x - apt.X, y - apt.Y);
end;

function TPointF.Distance(const apt: TPointF): Single;
begin
  Result := Subtract(apt).Length;
end;

function TPointF.DotProduct(const apt: TPointF): Single;
begin
  Result := x * apt.x + y * apt.y;
end;

function TPointF.IsZero: Boolean;
begin
  Result := (Abs(x) <= 1E-4) and (Abs(y) <= 1E-4);
end;

procedure TPointF.SetLocation(const apt: TPointF);
begin
  x := apt.x;
  y := apt.y;
end;

procedure TPointF.SetLocation(const apt: TPoint);
begin
  x := apt.X;
  y := apt.Y;
end;

procedure TPointF.SetLocation(ax, ay: LongInt);
begin
  x := ax;
  y := ay;
end;

procedure TPointF.Offset(const apt: TPointF);
begin
  x := x + apt.x;
  y := y + apt.y;
end;

procedure TPointF.Offset(const apt: TPoint);
begin
  x := x + apt.X;
  y := y + apt.Y;
end;

procedure TPointF.Offset(dx, dy: LongInt);
begin
  x := x + dx;
  y := y + dy;
end;

function TPointF.Scale(afactor: Single): TPointF;
begin
  Result := PtF(x * afactor, y * afactor);
end;

function TPointF.Ceiling: TPoint;
begin
  Result.X := CeilOf(x);
  Result.Y := CeilOf(y);
end;

function TPointF.Truncate: TPoint;
begin
  Result.X := Trunc(x);
  Result.Y := Trunc(y);
end;

function TPointF.Floor: TPoint;
begin
  Result.X := FloorOf(x);
  Result.Y := FloorOf(y);
end;

function TPointF.Round: TPoint;
begin
  Result.X := RoundOf(x);
  Result.Y := RoundOf(y);
end;

function TPointF.Length: Single;
begin
  Result := Sqrt(x * x + y * y);
end;

{ ---- TRectF ---- }

function TRectF.GetHeight: Single;
begin
  Result := Bottom - Top;
end;

function TRectF.GetWidth: Single;
begin
  Result := Right - Left;
end;

procedure TRectF.SetHeight(AValue: Single);
begin
  Bottom := Top + AValue;
end;

procedure TRectF.SetWidth(AValue: Single);
begin
  Right := Left + AValue;
end;

function TRectF.Union(const r: TRectF): TRectF;
begin
  Result.Left := Left;      if r.Left < Left then Result.Left := r.Left;
  Result.Top := Top;        if r.Top < Top then Result.Top := r.Top;
  Result.Right := Right;    if r.Right > Right then Result.Right := r.Right;
  Result.Bottom := Bottom;  if r.Bottom > Bottom then Result.Bottom := r.Bottom;
end;

procedure TRectF.Offset(const dx, dy: Single);
begin
  Left := Left + dx;
  Right := Right + dx;
  Top := Top + dy;
  Bottom := Bottom + dy;
end;

{$ifdef PXX_UNIT_CLASS_OPERATOR}   { the pinned compiler refuses these in a unit }
class operator TSize.= (const asz1, asz2: TSize): Boolean;
begin
  Result := (asz1.cx = asz2.cx) and (asz1.cy = asz2.cy);
end;

class operator TSize.<> (const asz1, asz2: TSize): Boolean;
begin
  Result := (asz1.cx <> asz2.cx) or (asz1.cy <> asz2.cy);
end;

class operator TSize.+ (const asz1, asz2: TSize): TSize;
begin
  Result := asz1.Add(asz2);
end;

class operator TSize.- (const asz1, asz2: TSize): TSize;
begin
  Result := asz1.Subtract(asz2);
end;

class operator TPoint.= (const apt1, apt2: TPoint): Boolean;
begin
  Result := (apt1.X = apt2.X) and (apt1.Y = apt2.Y);
end;

class operator TPoint.<> (const apt1, apt2: TPoint): Boolean;
begin
  Result := (apt1.X <> apt2.X) or (apt1.Y <> apt2.Y);
end;

class operator TPoint.+ (const apt1, apt2: TPoint): TPoint;
begin
  Result := apt1.Add(apt2);
end;

class operator TPoint.- (const apt1, apt2: TPoint): TPoint;
begin
  Result := apt1.Subtract(apt2);
end;

class operator TPoint.Implicit (const aspt: TSmallPoint): TPoint;
begin
  Result.X := aspt.X;
  Result.Y := aspt.Y;
end;

class operator TPoint.Explicit (const apt: TPoint): TSmallPoint;
begin
  Result.X := SmallInt(apt.X);
  Result.Y := SmallInt(apt.Y);
end;

class operator TRect.= (L, R: TRect): Boolean;
begin
  Result := EqualRect(L, R);
end;

class operator TRect.<> (L, R: TRect): Boolean;
begin
  Result := not EqualRect(L, R);
end;

class operator TRect.+ (L, R: TRect): TRect;
begin
  UnionRect(Result, L, R);
end;

class operator TRect.* (L, R: TRect): TRect;
begin
  IntersectRect(Result, L, R);
end;

class operator TPointF.= (const apt1, apt2: TPointF): Boolean;
begin
  Result := apt1.Subtract(apt2).IsZero;
end;

class operator TPointF.<> (const apt1, apt2: TPointF): Boolean;
begin
  Result := not apt1.Subtract(apt2).IsZero;
end;

class operator TPointF.+ (const apt1, apt2: TPointF): TPointF;
begin
  Result := PtF(apt1.x + apt2.x, apt1.y + apt2.y);
end;

class operator TPointF.- (const apt1, apt2: TPointF): TPointF;
begin
  Result := PtF(apt1.x - apt2.x, apt1.y - apt2.y);
end;

class operator TPointF.- (const apt1: TPointF): TPointF;
begin
  Result := PtF(-apt1.x, -apt1.y);
end;

class operator TPointF.* (const apt1, apt2: TPointF): Single;
begin
  Result := apt1.x * apt2.x + apt1.y * apt2.y;
end;

class operator TPointF.* (const apt1: TPointF; afactor: Single): TPointF;
begin
  Result := PtF(apt1.x * afactor, apt1.y * afactor);
end;

class operator TPointF.* (afactor: Single; const apt1: TPointF): TPointF;
begin
  Result := PtF(apt1.x * afactor, apt1.y * afactor);
end;

{$endif}

end.
