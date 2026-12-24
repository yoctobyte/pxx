{$mode delphi}
type ICmp<T> = interface function Compare(const a, b: T): Integer; end; TFunc<T> = function(const a, b: T): Integer;
 TCmp<T> = class(TInterfacedObject, ICmp<T>) function Compare(const a, b: T): Integer; virtual; abstract; class function Default: ICmp<T>; class function Construct(f: TFunc<T>): ICmp<T>; end;
 TDef<T> = class(TCmp<T>) function Compare(const a, b: T): Integer; override; end;
 TFn<T> = class(TCmp<T>) F: TFunc<T>; constructor Create(g: TFunc<T>); function Compare(const a, b: T): Integer; override; end;
 TL<T> = class C: ICmp<T>; constructor Create; overload; constructor Create(const q: ICmp<T>); overload; function Lt(const a, b: T): Integer; end;
class function TCmp<T>.Default: ICmp<T>; begin Result := TDef<T>.Create; end;
class function TCmp<T>.Construct(f: TFunc<T>): ICmp<T>; begin Result := TFn<T>.Create(f); end;
function TDef<T>.Compare(const a, b: T): Integer; begin Result := SizeOf(a); end;
constructor TFn<T>.Create(g: TFunc<T>); begin F := g; end; function TFn<T>.Compare(const a, b: T): Integer; begin Result := F(a, b); end;
constructor TL<T>.Create; begin Create(TCmp<T>.Default); end; constructor TL<T>.Create(const q: ICmp<T>); begin C := q; end; function TL<T>.Lt(const a, b: T): Integer; begin Result := C.Compare(a, b); end;
function Rev(const a, b: Integer): Integer; begin Result := b - a; end;
var l: TL<Integer>; s: TL<string>;
begin l := TL<Integer>.Create; WriteLn(l.Lt(1, 5)); l := TL<Integer>.Create(TCmp<Integer>.Construct(Rev)); WriteLn(l.Lt(1, 5)); s := TL<string>.Create; WriteLn(s.Lt('a', 'b')); end.
