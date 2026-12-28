{$mode objfpc}{$H+}
unit ugenconsts;
interface
type
  generic TVec<T> = class
  private
  type TArr = array of T; TE = (eA, eB); TES = set of TE;
  var FD: TArr; N: Integer;
  const SMsg = 'empty vector'; Num = 17; Pi2 = 6.5; St = [eB]; Ty: Integer = 9; Tab: array[0..1] of string = ('t0', 't1');
  class var Shared: Integer;
  public
    function Back: T;
    procedure Add(const v: T);
  end;
implementation
function TVec.Back: T; begin if N = 1 then WriteLn(SMsg, Num, Pi2:0:1, eB in St, Ty, Tab[1], Shared); Inc(Ty); Result := FD[N - 1]; end;
procedure TVec.Add(const v: T); begin Inc(N); Inc(Shared); SetLength(FD, N); FD[N - 1] := v; end;
end.
