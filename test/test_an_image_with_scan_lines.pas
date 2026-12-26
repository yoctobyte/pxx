{ Mode delphi: ScanLine[y][x], @im.ScanLine[2][0]. }
{$mode delphi}{$H+}
uses SysUtils, Classes, Math;
type
  PByteArr = ^TByteArr; TByteArr = array[0..MaxInt div 2] of Byte; PRGB = ^TRGB; TRGB = packed record B, G, R: Byte; end; PRGBRow = ^TRGBRow; TRGBRow = array[0..32767] of TRGB;
  TImage = class private FData: PByteArr; FW, FH, FStride: Integer; function GetRow(y: Integer): PRGBRow; function GetPix(x, y: Integer): TRGB; procedure SetPix(x, y: Integer; const c: TRGB); public constructor Create(w, h: Integer); destructor Destroy; override; property ScanLine[y: Integer]: PRGBRow read GetRow; property Pixels[x, y: Integer]: TRGB read GetPix write SetPix; default; property Data: PByteArr read FData; procedure Flip; function Hist: TArray<Integer>; end;
constructor TImage.Create(w, h: Integer); begin FW := w; FH := h; FStride := (w * 3 + 3) and not 3; GetMem(FData, FStride * h); FillChar(FData^, FStride * h, 0); end; destructor TImage.Destroy; begin FreeMem(FData); inherited; end;
function TImage.GetRow(y: Integer): PRGBRow; begin Result := PRGBRow(@FData[y * FStride]); end;
function TImage.GetPix(x, y: Integer): TRGB; begin Result := ScanLine[y][x]; end; procedure TImage.SetPix(x, y: Integer; const c: TRGB); begin ScanLine[y][x] := c; end;
procedure TImage.Flip; var y, x: Integer; a, b: PRGBRow; t: TRGB; begin for y := 0 to FH div 2 - 1 do begin a := ScanLine[y]; b := ScanLine[FH - 1 - y]; for x := 0 to FW - 1 do begin t := a[x]; a[x] := b[x]; b[x] := t; end; end; end;
function TImage.Hist: TArray<Integer>; var i: Integer; begin SetLength(Result, 4); for i := 0 to FStride * FH - 1 do Inc(Result[FData[i] shr 6]); end;
var im: TImage; c: TRGB; h: TArray<Integer>; i: Integer; p: PRGB;
begin
  im := TImage.Create(5, 3); c.R := 200; c.G := 100; c.B := 50; im[1, 0] := c; im.ScanLine[2][4].G := 77; WriteLn(im[1, 0].R, ' ', im.ScanLine[0][1].G, ' ', im.Data[3], ' ', im.Pixels[4, 2].G); im.Flip; WriteLn(im[1, 2].R, im[4, 0].G, im[1, 0].R);
  for i in im.Hist do Write(i, ' '); WriteLn; p := @im.ScanLine[2][0]; Inc(p); WriteLn(p.R, p^.G); with im.ScanLine[2][1] do begin R := 1; WriteLn(R + G + B); end; im.Free;
end.
