{ SPDX-License-Identifier: Zlib }
unit Zipper;
{ Zip archives: TZipper writes one, TUnZipper reads one. FPC's unit by its
  interface, over our own zlib. An entry is held in memory while it is packed or
  unpacked. No Zip64, no encryption. An entry whose name leads out of OutputPath
  is refused. feature-p-zipper-unit }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes, zstream;

const
  LOCAL_FILE_HEADER_SIGNATURE   = $04034B50;
  CENTRAL_FILE_HEADER_SIGNATURE = $02014B50;
  END_OF_CENTRAL_DIR_SIGNATURE  = $06054B50;
  OS_FAT = 0; OS_UNIX = 3; OS_OS2 = 6; OS_NTFS = 10; OS_VFAT = 14; OS_OSX = 19;
  UNIX_MASK = $F000; UNIX_FIFO = $1000; UNIX_DIR = $4000; UNIX_FILE = $8000;
  UNIX_LINK = $A000; UNIX_DEFAULT = $01A4;

type
  EZipError = class(Exception);

  TProgressEvent = procedure(Sender: TObject; const Pct: Double) of object;
  TProgressEventEx = procedure(Sender: TObject; const ATotPos, ATotSize: Int64) of object;
  TOnEndOfFileEvent = procedure(Sender: TObject; const Ratio: Double) of object;
  TOnStartFileEvent = procedure(Sender: TObject; const AFileName: string) of object;

  TZipFileEntry = class(TCollectionItem)
  private
    FArchiveFileName, FDiskFileName: string;
    FAttributes: LongWord;
    FDateTime: TDateTime;
    FOS: Byte;
    FSize: Int64;
    FStream: TStream;
    FLevel: TCompressionLevel;
    function GetArchiveFileName: string;
    procedure SetArchiveFileName(const v: string);
    procedure SetDiskFileName(const v: string);
  public
    constructor Create(ACollection: TCollection); override;
    function IsDirectory: Boolean;
    function IsLink: Boolean;
    procedure Assign(Source: TPersistent); override;
    property Stream: TStream read FStream write FStream;
  published
    property ArchiveFileName: string read GetArchiveFileName write SetArchiveFileName;
    property DiskFileName: string read FDiskFileName write SetDiskFileName;
    property Size: Int64 read FSize write FSize;
    property DateTime: TDateTime read FDateTime write FDateTime;
    property OS: Byte read FOS write FOS;
    property Attributes: LongWord read FAttributes write FAttributes;
    property CompressionLevel: TCompressionLevel read FLevel write FLevel;
  end;

  TZipFileEntries = class(TCollection)
  private
    function GetZ(AIndex: Integer): TZipFileEntry;
    procedure SetZ(AIndex: Integer; const v: TZipFileEntry);
  public
    function AddFileEntry(const ADiskFileName: string): TZipFileEntry; overload;
    function AddFileEntry(const ADiskFileName, AArchiveFileName: string): TZipFileEntry; overload;
    function AddFileEntry(const AStream: TStream; const AArchiveFileName: string): TZipFileEntry; overload;
    procedure AddFileEntries(const List: TStrings);
    property Entries[AIndex: Integer]: TZipFileEntry read GetZ write SetZ; default;
  end;

  TFullZipFileEntry = class(TZipFileEntry)
  private
    FMethod, FBitFlags: Word;
    FPacked: Int64;
    FCRC32: LongWord;
    FHdrPos: Int64;
  public
    property BitFlags: Word read FBitFlags;
    property CompressMethod: Word read FMethod;
    property CompressedSize: Int64 read FPacked;
    property CRC32: LongWord read FCRC32 write FCRC32;
  end;

  TOnCustomStreamEvent = procedure(Sender: TObject; var AStream: TStream;
                                   AItem: TFullZipFileEntry) of object;
  TCustomInputStreamEvent = procedure(Sender: TObject; var AStream: TStream) of object;

  TFullZipFileEntries = class(TZipFileEntries)
  private
    function GetFZ(AIndex: Integer): TFullZipFileEntry;
    procedure SetFZ(AIndex: Integer; const v: TFullZipFileEntry);
  public
    property FullEntries[AIndex: Integer]: TFullZipFileEntry read GetFZ write SetFZ; default;
  end;

  TZipper = class(TObject)
  private
    FEntries: TZipFileEntries;
    FFiles: TStrings;
    FFileName, FFileComment: string;
    FBufSize: LongWord;
    FTerminated, FUTF8, FInMem: Boolean;
    FOnPercent: LongInt;
    FOnProgress: TProgressEvent;
    FOnProgressEx: TProgressEventEx;
    FOnStartFile: TOnStartFileEvent;
    FOnEndOfFile: TOnEndOfFileEvent;
    procedure SetEntries(const v: TZipFileEntries);
  public
    constructor Create;
    destructor Destroy; override;
    procedure ZipAllFiles; virtual;
    procedure SaveToFile(const AFileName: string);
    procedure SaveToStream(AStream: TStream);
    procedure ZipFile(const AFileToBeZipped: string);
    procedure ZipFile(const AZipFileName, AFileToBeZipped: string);
    procedure ZipFiles(const AZipFileName: string; FileList: TStrings);
    procedure ZipFiles(FileList: TStrings);
    procedure ZipFiles(const AZipFileName: string; AEntries: TZipFileEntries);
    procedure ZipFiles(AEntries: TZipFileEntries);
    procedure Clear;
    procedure Terminate;
    property BufferSize: LongWord read FBufSize write FBufSize;
    property OnPercent: LongInt read FOnPercent write FOnPercent;
    property OnProgress: TProgressEvent read FOnProgress write FOnProgress;
    property OnProgressEx: TProgressEventEx read FOnProgressEx write FOnProgressEx;
    property OnStartFile: TOnStartFileEvent read FOnStartFile write FOnStartFile;
    property OnEndFile: TOnEndOfFileEvent read FOnEndOfFile write FOnEndOfFile;
    property FileName: string read FFileName write FFileName;
    property FileComment: string read FFileComment write FFileComment;
    property Files: TStrings read FFiles;
    property Entries: TZipFileEntries read FEntries write SetEntries;
    property Terminated: Boolean read FTerminated;
    property InMemSize: Boolean read FInMem write FInMem;
    property UseLanguageEncoding: Boolean read FUTF8 write FUTF8;
  end;

  TUnZipper = class(TObject)
  private
    FEntries: TFullZipFileEntries;
    FFiles: TStrings;
    FFileName, FFileComment, FOutputPath: string;
    FBufSize: LongWord;
    FFlat, FTerminated, FUTF8, FOwnsInput: Boolean;
    FInput: TStream;
    FOnPercent: LongInt;
    FOnProgress: TProgressEvent;
    FOnProgressEx: TProgressEventEx;
    FOnStartFile: TOnStartFileEvent;
    FOnEndOfFile: TOnEndOfFileEvent;
    FOnCreateStream, FOnDoneStream: TOnCustomStreamEvent;
    FOnOpenInput, FOnCloseInput: TCustomInputStreamEvent;
    procedure OpenInput;
    procedure CloseInput;
    procedure ReadDirectory;
    procedure UnZipOneFile(Item: TFullZipFileEntry);
  public
    constructor Create;
    destructor Destroy; override;
    procedure UnZipAllFiles; virtual;
    procedure UnZipAllFiles(const AFileName: string);
    procedure UnZipFile(const AArchiveFileName: string);
    procedure UnZipFile(const AZipFileName, AArchiveFileName: string);
    procedure UnZipFiles(const AZipFileName: string; FileList: TStrings);
    procedure UnZipFiles(FileList: TStrings);
    procedure Clear;
    procedure Examine;
    procedure Terminate;
    property BufferSize: LongWord read FBufSize write FBufSize;
    property OnOpenInputStream: TCustomInputStreamEvent read FOnOpenInput write FOnOpenInput;
    property OnCloseInputStream: TCustomInputStreamEvent read FOnCloseInput write FOnCloseInput;
    property OnCreateStream: TOnCustomStreamEvent read FOnCreateStream write FOnCreateStream;
    property OnDoneStream: TOnCustomStreamEvent read FOnDoneStream write FOnDoneStream;
    property OnPercent: LongInt read FOnPercent write FOnPercent;
    property OnProgress: TProgressEvent read FOnProgress write FOnProgress;
    property OnProgressEx: TProgressEventEx read FOnProgressEx write FOnProgressEx;
    property OnStartFile: TOnStartFileEvent read FOnStartFile write FOnStartFile;
    property OnEndFile: TOnEndOfFileEvent read FOnEndOfFile write FOnEndOfFile;
    property FileName: string read FFileName write FFileName;
    property OutputPath: string read FOutputPath write FOutputPath;
    property FileComment: string read FFileComment;
    property Files: TStrings read FFiles;
    property Entries: TFullZipFileEntries read FEntries;
    property UseUTF8: Boolean read FUTF8 write FUTF8;
    property Flat: Boolean read FFlat write FFlat;
    property Terminated: Boolean read FTerminated;
  end;

implementation

uses hashing, zlib{$ifdef PXX_PLATFORM_POSIX}, BaseUnix{$endif};

const
  SErrFileDoesNotExist = 'File "%s" does not exist.';
  SErrNoFileName = 'No archive filename for examine operation.';
  SErrCorruptZip = 'Corrupt ZIP file %s.';
  SErrInvalidCRC = 'Invalid CRC checksum while unzipping %s.';
  SErrUnsupported = 'Unsupported compression format: %d';
  SErrEncrypted = 'Entry "%s" is encrypted.';
  SErrBadPath = 'Entry "%s" leads out of the output directory.';
  SErrTooLarge = 'Entry "%s" is too large for a zip file without Zip64.';

{ ---------------------------------------------------------------- numbers --- }

procedure PutW(s: TStream; v: Word);
var b: array[0..1] of Byte;
begin
  b[0] := v and $FF; b[1] := v shr 8;
  s.WriteBuffer(b, 2);
end;

procedure PutD(s: TStream; v: LongWord);
begin
  PutW(s, v and $FFFF); PutW(s, v shr 16);
end;

procedure PutS(s: TStream; const t: string);
begin
  if t <> '' then s.WriteBuffer(t[1], Length(t));
end;

function GetW(const b: TByteArray; at: Integer): Word;
begin
  Result := b[at] or (Word(b[at + 1]) shl 8);
end;

function GetD(const b: TByteArray; at: Integer): LongWord;
begin
  Result := LongWord(GetW(b, at)) or (LongWord(GetW(b, at + 2)) shl 16);
end;

function GetS(const b: TByteArray; at, len: Integer): string;
begin
  SetLength(Result, len);
  if len > 0 then Move(b[at], Result[1], len);
end;

procedure ToDos(d: TDateTime; out dt, tm: Word);
var y, m, dd, h, n, s, z: Word;
begin
  DecodeDate(d, y, m, dd); DecodeTime(d, h, n, s, z);
  if y < 1980 then begin y := 1980; m := 1; dd := 1; h := 0; n := 0; s := 0; end;
  dt := ((y - 1980) shl 9) or (m shl 5) or dd;
  tm := (h shl 11) or (n shl 5) or (s shr 1);
end;

function FromDos(dt, tm: Word): TDateTime;
var d, t: TDateTime;
begin
  if not TryEncodeDate(1980 + (dt shr 9), (dt shr 5) and 15, dt and 31, d) then d := EncodeDate(1980, 1, 1);
  if not TryEncodeTime(tm shr 11, (tm shr 5) and 63, (tm and 31) * 2, 0, t) then t := 0;
  Result := d + t;
end;

{ ---------------------------------------------------------------- entries --- }

constructor TZipFileEntry.Create(ACollection: TCollection);
begin
  FOS := OS_UNIX;
  FLevel := cldefault;
  FDateTime := Now;
  FAttributes := UNIX_FILE or UNIX_DEFAULT;
  inherited Create(ACollection);
end;

function TZipFileEntry.GetArchiveFileName: string;
begin
  Result := FArchiveFileName;
  if Result = '' then Result := FDiskFileName;
end;

procedure TZipFileEntry.SetArchiveFileName(const v: string);
begin
  FArchiveFileName := StringReplace(v, '\', '/', [rfReplaceAll]);
end;

procedure TZipFileEntry.SetDiskFileName(const v: string);
begin
  FDiskFileName := v;
end;

function TZipFileEntry.IsDirectory: Boolean;
var n: string;
begin
  n := ArchiveFileName;
  Result := (n <> '') and (n[Length(n)] = '/');
  if (not Result) and (FOS = OS_UNIX) then Result := (FAttributes and UNIX_MASK) = UNIX_DIR;
end;

function TZipFileEntry.IsLink: Boolean;
begin
  Result := (FOS = OS_UNIX) and ((FAttributes and UNIX_MASK) = UNIX_LINK);
end;

procedure TZipFileEntry.Assign(Source: TPersistent);
var z: TZipFileEntry;
begin
  if Source is TZipFileEntry then
  begin
    z := TZipFileEntry(Source);
    FArchiveFileName := z.FArchiveFileName; FDiskFileName := z.FDiskFileName;
    FSize := z.FSize; FDateTime := z.FDateTime; FStream := z.FStream;
    FOS := z.FOS; FAttributes := z.FAttributes; FLevel := z.FLevel;
  end
  else
    inherited Assign(Source);
end;

function TZipFileEntries.GetZ(AIndex: Integer): TZipFileEntry;
begin
  Result := TZipFileEntry(Items[AIndex]);
end;

procedure TZipFileEntries.SetZ(AIndex: Integer; const v: TZipFileEntry);
begin
  Items[AIndex] := v;
end;

function TZipFileEntries.AddFileEntry(const ADiskFileName: string): TZipFileEntry;
begin
  Result := TZipFileEntry(Add);
  Result.DiskFileName := ADiskFileName;
end;

function TZipFileEntries.AddFileEntry(const ADiskFileName, AArchiveFileName: string): TZipFileEntry;
begin
  Result := AddFileEntry(ADiskFileName);
  Result.ArchiveFileName := AArchiveFileName;
end;

function TZipFileEntries.AddFileEntry(const AStream: TStream; const AArchiveFileName: string): TZipFileEntry;
begin
  Result := TZipFileEntry(Add);
  Result.Stream := AStream;
  Result.ArchiveFileName := AArchiveFileName;
end;

procedure TZipFileEntries.AddFileEntries(const List: TStrings);
var i: Integer;
begin
  for i := 0 to List.Count - 1 do AddFileEntry(List[i]);
end;

function TFullZipFileEntries.GetFZ(AIndex: Integer): TFullZipFileEntry;
begin
  Result := TFullZipFileEntry(Items[AIndex]);
end;

procedure TFullZipFileEntries.SetFZ(AIndex: Integer; const v: TFullZipFileEntry);
begin
  Items[AIndex] := v;
end;

{ ---------------------------------------------------------------- TZipper --- }

constructor TZipper.Create;
begin
  FEntries := TZipFileEntries.Create(TZipFileEntry);
  FFiles := TStringList.Create;
  FBufSize := 65536;
  FOnPercent := 1;
end;

destructor TZipper.Destroy;
begin
  FFiles.Free;
  FEntries.Free;
  inherited Destroy;
end;

procedure TZipper.SetEntries(const v: TZipFileEntries);
begin
  if v <> FEntries then FEntries.Assign(v);
end;

procedure TZipper.Clear;
begin
  FEntries.Clear;
  FFiles.Clear;
end;

procedure TZipper.Terminate;
begin
  FTerminated := True;
end;

procedure DiskInfo(e: TZipFileEntry; out link: string);
{ date, mode and the target of a link, from the file system }
var age: Int64;
{$ifdef PXX_PLATFORM_POSIX}
    st: stat;
{$endif}
begin
  link := '';
{$ifdef PXX_PLATFORM_POSIX}
  if fpLstat(e.DiskFileName, st) <> 0 then
    raise EZipError.CreateFmt(SErrFileDoesNotExist, [e.DiskFileName]);
  e.Attributes := st.st_mode;
  e.OS := OS_UNIX;
  if (st.st_mode and UNIX_MASK) = UNIX_LINK then
  begin
    link := fpReadLink(e.DiskFileName);
    Exit;
  end;
{$else}
  if not (FileExists(e.DiskFileName) or DirectoryExists(e.DiskFileName)) then
    raise EZipError.CreateFmt(SErrFileDoesNotExist, [e.DiskFileName]);
  if DirectoryExists(e.DiskFileName) then e.Attributes := UNIX_DIR or $1ED;
{$endif}
  age := FileAge(e.DiskFileName);
  if age > 0 then e.DateTime := FileDateToDateTime(age);
end;

procedure TZipper.SaveToStream(AStream: TStream);
type
  TRow = record crc, plain, comp, at: LongWord; meth, dt, tm: Word; name: string; end;
var
  rows: array of TRow; i, n, level, flags: Integer; e: TZipFileEntry;
  src, z, body: TByteArray; link: string; f: TFileStream; base, dirAt: Int64;
  total, done: Int64; ratio: Double;
begin
  FTerminated := False;
  for i := 0 to FFiles.Count - 1 do FEntries.AddFileEntry(FFiles[i]);
  base := AStream.Position;
  flags := 0;
  if FUTF8 then flags := $800;
  SetLength(rows, FEntries.Count);
  total := 0; done := 0;
  for i := 0 to FEntries.Count - 1 do
  begin
    if FTerminated then Break;
    e := FEntries[i];
    link := '';
    src := nil;
    if e.Stream = nil then DiskInfo(e, link);
    rows[i].name := StringReplace(e.ArchiveFileName, '\', '/', [rfReplaceAll]);
    if e.IsDirectory then
    begin
      if rows[i].name[Length(rows[i].name)] <> '/' then rows[i].name := rows[i].name + '/';
    end
    else if link <> '' then
    begin
      SetLength(src, Length(link));
      Move(link[1], src[0], Length(link));
    end
    else if e.Stream <> nil then
    begin
      SetLength(src, e.Stream.Size - e.Stream.Position);
      if Length(src) > 0 then e.Stream.ReadBuffer(src[0], Length(src));
    end
    else
    begin
      f := TFileStream.Create(e.DiskFileName, fmOpenRead or fmShareDenyNone);
      try
        SetLength(src, f.Size);
        if Length(src) > 0 then f.ReadBuffer(src[0], Length(src));
      finally
        f.Free;
      end;
    end;
    if Assigned(FOnStartFile) then FOnStartFile(Self, e.ArchiveFileName);
    e.Size := Length(src);
    rows[i].plain := Length(src);
    rows[i].crc := CRC32Bytes(src);
    ToDos(e.DateTime, rows[i].dt, rows[i].tm);
    rows[i].meth := 0;
    body := src;
    if (Length(src) > 0) and (e.CompressionLevel <> clNone) then
    begin
      case e.CompressionLevel of
        clFastest: level := 1;
        clMax: level := 9;
      else level := 6;
      end;
      DeflateZlib(src, z, level);
      n := Length(z) - 6;      { without the zlib header and checksum }
      if n < Length(src) then
      begin
        SetLength(body, 0);
        SetLength(body, n);
        Move(z[2], body[0], n);
        rows[i].meth := 8;
      end;
    end;
    rows[i].comp := Length(body);
    if (AStream.Position - base) + Length(body) > Int64($FFFFFFFE) then
      raise EZipError.CreateFmt(SErrTooLarge, [e.ArchiveFileName]);
    rows[i].at := AStream.Position - base;
    PutD(AStream, LOCAL_FILE_HEADER_SIGNATURE);
    PutW(AStream, 20); PutW(AStream, flags); PutW(AStream, rows[i].meth);
    PutW(AStream, rows[i].tm); PutW(AStream, rows[i].dt);
    PutD(AStream, rows[i].crc); PutD(AStream, rows[i].comp); PutD(AStream, rows[i].plain);
    PutW(AStream, Length(rows[i].name)); PutW(AStream, 0);
    PutS(AStream, rows[i].name);
    if Length(body) > 0 then AStream.WriteBuffer(body[0], Length(body));
    total := total + rows[i].plain; done := done + rows[i].plain;
    if Assigned(FOnProgress) then FOnProgress(Self, 100);
    if Assigned(FOnProgressEx) then FOnProgressEx(Self, done, total);
    if Assigned(FOnEndOfFile) then
    begin
      ratio := 0;
      if rows[i].plain > 0 then ratio := 100 * (1 - rows[i].comp / rows[i].plain);
      FOnEndOfFile(Self, ratio);
    end;
  end;
  if FTerminated then Exit;
  dirAt := AStream.Position - base;
  for i := 0 to High(rows) do
  begin
    e := FEntries[i];
    PutD(AStream, CENTRAL_FILE_HEADER_SIGNATURE);
    PutW(AStream, 20 or (Word(e.OS) shl 8)); PutW(AStream, 20);
    PutW(AStream, flags); PutW(AStream, rows[i].meth);
    PutW(AStream, rows[i].tm); PutW(AStream, rows[i].dt);
    PutD(AStream, rows[i].crc); PutD(AStream, rows[i].comp); PutD(AStream, rows[i].plain);
    PutW(AStream, Length(rows[i].name)); PutW(AStream, 0); PutW(AStream, 0);
    PutW(AStream, 0); PutW(AStream, 0);
    if e.OS = OS_UNIX then PutD(AStream, e.Attributes shl 16) else PutD(AStream, e.Attributes);
    PutD(AStream, rows[i].at);
    PutS(AStream, rows[i].name);
  end;
  n := AStream.Position - base - dirAt;
  PutD(AStream, END_OF_CENTRAL_DIR_SIGNATURE);
  PutW(AStream, 0); PutW(AStream, 0);
  PutW(AStream, Length(rows)); PutW(AStream, Length(rows));
  PutD(AStream, n); PutD(AStream, dirAt);
  PutW(AStream, Length(FFileComment));
  PutS(AStream, FFileComment);
end;

procedure TZipper.SaveToFile(const AFileName: string);
var f: TFileStream;
begin
  FFileName := AFileName;
  f := TFileStream.Create(AFileName, fmCreate);
  try
    SaveToStream(f);
  finally
    f.Free;
  end;
end;

procedure TZipper.ZipAllFiles;
begin
  SaveToFile(FFileName);
end;

procedure TZipper.ZipFile(const AFileToBeZipped: string);
begin
  FFiles.Clear;
  FFiles.Add(AFileToBeZipped);
  ZipAllFiles;
end;

procedure TZipper.ZipFile(const AZipFileName, AFileToBeZipped: string);
begin
  FFileName := AZipFileName;
  ZipFile(AFileToBeZipped);
end;

procedure TZipper.ZipFiles(const AZipFileName: string; FileList: TStrings);
begin
  FFileName := AZipFileName;
  ZipFiles(FileList);
end;

procedure TZipper.ZipFiles(FileList: TStrings);
begin
  FFiles.Assign(FileList);
  ZipAllFiles;
end;

procedure TZipper.ZipFiles(const AZipFileName: string; AEntries: TZipFileEntries);
begin
  FFileName := AZipFileName;
  ZipFiles(AEntries);
end;

procedure TZipper.ZipFiles(AEntries: TZipFileEntries);
begin
  SetEntries(AEntries);
  ZipAllFiles;
end;

{ -------------------------------------------------------------- TUnZipper --- }

constructor TUnZipper.Create;
begin
  FEntries := TFullZipFileEntries.Create(TFullZipFileEntry);
  FFiles := TStringList.Create;
  FBufSize := 65536;
  FOnPercent := 1;
end;

destructor TUnZipper.Destroy;
begin
  FFiles.Free;
  FEntries.Free;
  inherited Destroy;
end;

procedure TUnZipper.Clear;
begin
  FFiles.Clear;
  FEntries.Clear;
end;

procedure TUnZipper.Terminate;
begin
  FTerminated := True;
end;

procedure TUnZipper.OpenInput;
begin
  FInput := nil;
  FOwnsInput := False;
  if Assigned(FOnOpenInput) then FOnOpenInput(Self, FInput);
  if FInput = nil then
  begin
    FInput := TFileStream.Create(FFileName, fmOpenRead or fmShareDenyNone);
    FOwnsInput := True;
  end;
end;

procedure TUnZipper.CloseInput;
begin
  if Assigned(FOnCloseInput) then FOnCloseInput(Self, FInput);
  if FOwnsInput then FInput.Free;
  FInput := nil;
end;

procedure TUnZipper.ReadDirectory;
var
  tail, dir: TByteArray; size, from, dirAt, dirLen: Int64; at, i, n, nl, xl, cl: Integer;
  e: TFullZipFileEntry; made: Word; attr: LongWord;
begin
  FEntries.Clear;
  FFileComment := '';
  size := FInput.Size;
  if size < 22 then raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
  { the end record is the last thing in the file but for a comment }
  from := size - 22 - 65535;
  if from < 0 then from := 0;
  SetLength(tail, size - from);
  FInput.Position := from;
  FInput.ReadBuffer(tail[0], Length(tail));
  at := Length(tail) - 22;
  while (at >= 0) and not ((GetD(tail, at) = END_OF_CENTRAL_DIR_SIGNATURE) and
                           (at + 22 + GetW(tail, at + 20) <= Length(tail))) do Dec(at);
  if at < 0 then raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
  n := GetW(tail, at + 10);
  dirLen := GetD(tail, at + 12);
  dirAt := GetD(tail, at + 16);
  FFileComment := GetS(tail, at + 22, GetW(tail, at + 20));
  if dirAt + dirLen > from + at then raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
  SetLength(dir, dirLen);
  FInput.Position := dirAt;
  if dirLen > 0 then FInput.ReadBuffer(dir[0], dirLen);
  at := 0;
  for i := 1 to n do
  begin
    if (at + 46 > dirLen) or (GetD(dir, at) <> CENTRAL_FILE_HEADER_SIGNATURE) then
      raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
    nl := GetW(dir, at + 28); xl := GetW(dir, at + 30); cl := GetW(dir, at + 32);
    if at + 46 + nl + xl + cl > dirLen then
      raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
    e := TFullZipFileEntry(FEntries.Add);
    made := GetW(dir, at + 4);
    attr := GetD(dir, at + 38);
    e.OS := made shr 8;
    if e.OS = OS_UNIX then e.Attributes := attr shr 16 else e.Attributes := attr;
    e.FBitFlags := GetW(dir, at + 8);
    e.FMethod := GetW(dir, at + 10);
    e.DateTime := FromDos(GetW(dir, at + 14), GetW(dir, at + 12));
    e.FCRC32 := GetD(dir, at + 16);
    e.FPacked := GetD(dir, at + 20);
    e.Size := GetD(dir, at + 24);
    e.FHdrPos := GetD(dir, at + 42);
    e.ArchiveFileName := GetS(dir, at + 46, nl);
    at := at + 46 + nl + xl + cl;
  end;
end;

function SafeName(const name: string): Boolean;
{ no part of it is `..`, and it does not start at the root }
var i, start: Integer;
begin
  Result := (name = '') or (name[1] <> '/');
  start := 1;
  for i := 1 to Length(name) + 1 do
    if (i > Length(name)) or (name[i] = '/') then
    begin
      if Copy(name, start, i - start) = '..' then Result := False;
      start := i + 1;
    end;
end;

procedure TUnZipper.UnZipOneFile(Item: TFullZipFileEntry);
var
  hdr, comp, plain: TByteArray; err, name, path: string; dst: TStream; custom: Boolean;
  used: Integer; ratio: Double;
begin
  if (Item.FBitFlags and 1) <> 0 then raise EZipError.CreateFmt(SErrEncrypted, [Item.ArchiveFileName]);
  if not (Item.FMethod in [0, 8]) then raise EZipError.CreateFmt(SErrUnsupported, [Item.FMethod]);
  SetLength(hdr, 30);
  if (Item.FHdrPos + 30 > FInput.Size) then raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
  FInput.Position := Item.FHdrPos;
  FInput.ReadBuffer(hdr[0], 30);
  if GetD(hdr, 0) <> LOCAL_FILE_HEADER_SIGNATURE then raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
  FInput.Position := Item.FHdrPos + 30 + GetW(hdr, 26) + GetW(hdr, 28);
  if FInput.Position + Item.FPacked > FInput.Size then raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
  if Assigned(FOnStartFile) then FOnStartFile(Self, Item.ArchiveFileName);

  name := Item.ArchiveFileName;
  if FFlat then name := ExtractFileName(name);
  custom := Assigned(FOnCreateStream);
  if (not custom) and not SafeName(name) then raise EZipError.CreateFmt(SErrBadPath, [name]);
  path := name;
  if FOutputPath <> '' then path := IncludeTrailingPathDelimiter(FOutputPath) + name;
  Item.DiskFileName := path;

  if Item.IsDirectory and not custom then
  begin
    if not FFlat then ForceDirectories(ExcludeTrailingPathDelimiter(path));
    Exit;
  end;

  SetLength(comp, Item.FPacked);
  if Length(comp) > 0 then FInput.ReadBuffer(comp[0], Length(comp));
  if Item.FMethod = 0 then plain := comp
  else
  begin
    used := 0; err := '';
    if not InflateFrom(comp, 0, plain, used, err) then
      raise EZipError.CreateFmt(SErrCorruptZip, [FFileName]);
  end;
  if (CRC32Bytes(plain) <> Item.FCRC32) or (Length(plain) <> Item.Size) then
    raise EZipError.CreateFmt(SErrInvalidCRC, [Item.ArchiveFileName]);

  dst := nil;
  if custom then FOnCreateStream(Self, dst, Item)
  else
  begin
    if ExtractFilePath(path) <> '' then ForceDirectories(ExcludeTrailingPathDelimiter(ExtractFilePath(path)));
{$ifdef PXX_PLATFORM_POSIX}
    if Item.IsLink then
    begin
      err := GetS(plain, 0, Length(plain));
      if not SafeName(err) then raise EZipError.CreateFmt(SErrBadPath, [name]);
      fpUnlink(path);
      fpSymlink(PChar(err), PChar(path));
      Exit;
    end;
{$endif}
    dst := TFileStream.Create(path, fmCreate);
  end;
  if dst <> nil then
  begin
    try
      if Length(plain) > 0 then dst.WriteBuffer(plain[0], Length(plain));
    finally
      if custom then
      begin
        if Assigned(FOnDoneStream) then FOnDoneStream(Self, dst, Item);
      end
      else
        dst.Free;
    end;
    if not custom then FileSetDate(path, DateTimeToFileDate(Item.DateTime));
  end;
  if Assigned(FOnProgress) then FOnProgress(Self, 100);
  if Assigned(FOnEndOfFile) then
  begin
    ratio := 0;
    if Item.Size > 0 then ratio := 100 * (1 - Item.FPacked / Item.Size);
    FOnEndOfFile(Self, ratio);
  end;
end;

procedure TUnZipper.Examine;
begin
  if (FFileName = '') and not Assigned(FOnOpenInput) then raise EZipError.Create(SErrNoFileName);
  OpenInput;
  try
    ReadDirectory;
  finally
    CloseInput;
  end;
end;

procedure TUnZipper.UnZipAllFiles;
var i: Integer; done, total: Int64;
begin
  FTerminated := False;
  OpenInput;
  try
    ReadDirectory;
    total := 0; done := 0;
    for i := 0 to FEntries.Count - 1 do total := total + FEntries[i].Size;
    for i := 0 to FEntries.Count - 1 do
    begin
      if FTerminated then Break;
      if (FFiles.Count = 0) or (FFiles.IndexOf(FEntries[i].ArchiveFileName) >= 0) then
      begin
        UnZipOneFile(FEntries[i]);
        done := done + FEntries[i].Size;
        if Assigned(FOnProgressEx) then FOnProgressEx(Self, done, total);
      end;
    end;
  finally
    CloseInput;
  end;
end;

procedure TUnZipper.UnZipAllFiles(const AFileName: string);
begin
  FFileName := AFileName;
  UnZipAllFiles;
end;

procedure TUnZipper.UnZipFile(const AArchiveFileName: string);
begin
  FFiles.Clear;
  FFiles.Add(AArchiveFileName);
  UnZipAllFiles;
end;

procedure TUnZipper.UnZipFile(const AZipFileName, AArchiveFileName: string);
begin
  FFileName := AZipFileName;
  UnZipFile(AArchiveFileName);
end;

procedure TUnZipper.UnZipFiles(const AZipFileName: string; FileList: TStrings);
begin
  FFileName := AZipFileName;
  UnZipFiles(FileList);
end;

procedure TUnZipper.UnZipFiles(FileList: TStrings);
begin
  FFiles.Assign(FileList);
  UnZipAllFiles;
end;

end.
