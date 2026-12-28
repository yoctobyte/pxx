{ SPDX-License-Identifier: Zlib }
unit gutil;
{ The two orders the containers of fcl-stl take. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

type
  generic TLess<T> = class
    class function c(a, b: T): Boolean; inline;
  end;

  generic TGreater<T> = class
    class function c(a, b: T): Boolean; inline;
  end;

implementation

class function TLess.c(a, b: T): Boolean;
begin
  Result := a < b;
end;

class function TGreater.c(a, b: T): Boolean;
begin
  Result := b < a;
end;

end.
