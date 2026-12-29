{ SPDX-License-Identifier: Zlib }
unit classes;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Classic FPC-compatible Classes — the traditional, non-generic surface every
  FPC/Delphi program (and Synapse) expects: TList (a list of Pointer),
  TStrings (abstract) + TStringList (concrete). Standard inheritance on purpose
  (TStringList descends from TStrings); a type-safe TList<T> lives separately in
  a future Generics.Collections, not here. The streaming runtime (TComponent,
  TReader) is in classes_lite.

  Surface: TList, TStrings, TStringList, TStream + TMemoryStream — all working and
  smoked (the Read/Write-method-name and untyped-method-param gaps that blocked
  the stream surface were fixed Track A, v54). TStringList.Sort uses CompareStr.

  STATUS: TList, TStrings and TStringList all work and are smoked, Sort included.
  Sort compares via sysutils.CompareStr (char-code based) — which is what FPC's
  TStringList.Sort uses anyway, and it correctly sidesteps the broken AnsiString
  `<`/`>` operators (bug-string-ordering-comparison-constant, Track A — still open
  for user code that uses those operators directly). }

interface

uses sysutils, types, platform{$ifdef PXX_THREADSAFE}, palthreadobj, palsync, critsect{$endif};
  { CompareStr for Sort; PAL file API for TFileStream. palthreadobj ONLY under
    PXX_THREADSAFE — see the TThread note below. }

{$ifdef PXX_THREADSAFE}
type
  { TThread where FPC and Delphi code looks for it: `uses Classes`, not
    `uses palthreadobj` (compat-pascal-thread-api-surface-differs-from-fpc).

    CONDITIONAL, and it has to be. palthreadobj reaches palthread, which
    contains __pxxclone, and the parser errors on that identifier unless the
    thread-safe runtime is selected — so an unconditional `uses palthreadobj`
    here would break EVERY `uses classes` program that never spawns a thread.
    Measured before it was written: a TStringList-only program failed to
    compile. Gating on PXX_THREADSAFE means a threaded build gets TThread from
    Classes exactly as on FPC, and a non-threaded build never parses palthread.

    An ALIAS, not a redeclaration: pxx's `uses` is not transitive, so the name
    has to be re-exported here for a program that names only Classes. Verified
    that an alias carries full class semantics across units — a program using
    only the aliasing unit can subclass through it and override a virtual. }
  TThread = palthreadobj.TThread;
  TThreadMethod = palthreadobj.TThreadMethod;
  TThreadID = palthreadobj.TThreadID;
  TThreadFunc = palthreadobj.TThreadFunc;
{$endif}

type
  { the names of Types that Classes has too }
  THelpContext = -MaxLongInt..MaxLongInt;
  PPoint = ^TPoint;
  TPoint = Types.TPoint;
  PSmallPoint = ^TSmallPoint;
  TSmallPoint = Types.TSmallPoint;
  PRect = ^TRect;
  TRect = Types.TRect;

const
  SGUIDObserved = '{663C603C-3F3C-4CC5-823C-AC8079F979E5}';
  SGUIDObserver = '{BC7376EA-199C-4C2A-8684-F4805F0691CA}';

type
  { who is told of a change, and by whom }
  TFPObservedOperation = (ooChange, ooFree, ooAddItem, ooDeleteItem, ooCustom);
  {$interfaces corba}
  IFPObserved = interface ['{663C603C-3F3C-4CC5-823C-AC8079F979E5}']
    procedure FPOAttachObserver(AObserver: TObject);
    procedure FPODetachObserver(AObserver: TObject);
    procedure FPONotifyObservers(ASender: TObject; AOperation: TFPObservedOperation; Data: Pointer);
  end;
  IFPObserver = interface ['{BC7376EA-199C-4C2A-8684-F4805F0691CA}']
    procedure FPOObservedChanged(ASender: TObject; Operation: TFPObservedOperation; Data: Pointer);
  end;
  {$interfaces com}

  { FPC declares these in Classes. Real classes, not aliases: code catches them by type and
    `is`/`as` must distinguish them. fcl-json's scanner derives EScannerError from EParserError. }
  EParserError    = class(Exception) end;
  EStreamError    = class(Exception) end;
  EObserver       = class(Exception) end;
  EComponentError = class(Exception) end;
  EFilerError     = class(EStreamError) end;
  EReadError      = class(EFilerError) end;
  EWriteError     = class(EFilerError) end;
  EStringListError = class(Exception) end;
  EFOpenError     = class(EStreamError) end;
  EFCreateError   = class(EStreamError) end;
  EBitsError      = class(Exception) end;
  EInvalidOperation = class(Exception) end;
  EClassNotFound  = class(EFilerError) end;

  TNotifyEvent = procedure(Sender: TObject) of object;
  THelpEvent = function(Command: Word; Data: LongInt; var CallHelp: Boolean): Boolean of object;
  TGetStrProc = procedure(const S: string) of object;
  TAlignment = (taLeftJustify, taRightJustify, taCenter);
  TVerticalAlignment = (taAlignTop, taAlignBottom, taVerticalCenter);
  TBiDiMode = (bdLeftToRight, bdRightToLeft, bdRightToLeftNoAlign, bdRightToLeftReadingOnly);
  TShiftStateEnum = (ssShift, ssAlt, ssCtrl, ssLeft, ssRight, ssMiddle, ssDouble, ssMeta, ssSuper,
                     ssHyper, ssAltGr, ssCaps, ssNum, ssScroll, ssTriple, ssQuad, ssExtra1, ssExtra2);
  TShiftState = set of TShiftStateEnum;

  { ---- IInterface: the root interface (FPC declares it in System) ----
    FPC hands every unit IInterface/IUnknown and HResult from System. pxx has no
    auto-injected System unit, so any FPC source that names them — fcl-fpcunit's
    testutils (`TNoRefCountObject = class(TObject, IInterface)`) is the first —
    finds nothing. Declared here because Classes is what such units already use.
    pxx interfaces default to COM (reference-counted), as FPC's do: without
    an {$interfaces corba} directive, the last interface reference going out
    of scope frees the object (measured 2026-09-28). The default is set in
    paslexer.inc. This declares the NAME and the three reserved method slots
    that the COM lifetime calls through. }
  HResult = LongInt;

{$ifdef PXX_ESP}
  { Everywhere else the built-in runtime declares it, and TInterfacedObject with
    it: a second one here hid that, and `var i: IInterface; i :=
    TInterfacedObject.Create` was refused.
    bug-p-iinterface-of-classes-is-not-the-one-tinterfacedobject-implements }
  IInterface = interface
    ['{00000000-0000-0000-C000-000000000046}']   { the canonical IUnknown GUID }
    function QueryInterface(constref IID: TGuid; out Obj): HResult;
    function _AddRef: Integer;
    function _Release: Integer;
  end;
  IUnknown = IInterface;
{$endif}

const
  { The COM HRESULT codes, for the same reason IInterface and HResult are here:
    FPC hands them to every unit from System, and pxx has no auto-injected
    System unit. A QueryInterface body that refuses an interface returns
    E_NOINTERFACE, which is the first one any FPC source implementing
    IInterface reaches for (rtl-generics' Generics.Defaults does, at
    generics.defaults.pas:1088). Written as signed LongInt values because
    that is what HResult is; $80004002 does not fit a positive LongInt. }
  S_OK          = LongInt(0);
  S_FALSE       = LongInt(1);
  E_NOTIMPL     = LongInt(-2147467263);   { $80004001 }
  E_NOINTERFACE = LongInt(-2147467262);   { $80004002 }
  E_FAIL        = LongInt(-2147467259);   { $80004005 }
  E_UNEXPECTED  = LongInt(-2147418113);   { $8000FFFF }

type

  { ---- IEnumerator<T> / IEnumerable<T>: the for-in / AddRange interface pair ----

    FPC declares these in the *implicit* ObjPas unit (rtl/objpas/objpas.pp:79 and
    :86), so FPC code sees them with no `uses` at all. We have no implicit-unit
    slot for a library declaration, and they are HERE rather than in a new unit
    for a measured reason: the code that wants them — rtl-generics'
    `TList<T>.AddRange(const AEnumerable: IEnumerable<T>)` and its five siblings
    — already does `uses RtlConsts, Classes, SysUtils`, so `Classes` is the
    narrowest place that actually reaches it. A separate unit would be more
    faithful to FPC's file layout and would NOT fix the caller, because the
    caller does not use it.

    The limit that buys, stated plainly: a program that uses these WITHOUT
    `uses Classes` still fails, where FPC would succeed. That residue is
    bug-b-rtl-provides-no-ienumerable-generic-interface's follow-on, not a
    silent gap.

    `property Current: T read GetCurrent;` IS PRESENT as of pin v404 (2026-09-05),
    which is what the note that stood here was waiting for. The parser bug
    (bug-p-a-property-in-an-interface-declaration-is-rejected) had been fixed for
    days; the blocker was that Track B builds lib/rtl with the PINNED compiler --
    `gate.sh quick`'s first step is exactly that -- so adding the property before
    a pin postdating ba99a4e81 would have turned that step red for every lane.
    Verified both halves before adding it: `merge-base --is-ancestor ba99a4e81
    <pin tree>`, and the property compiling under `stable_linux_amd64/default/
    pinned` rather than only under HEAD.

    THE FALSE-GREEN WARNING THE OLD NOTE LEFT, KEPT BECAUSE IT ALMOST WORKED ON
    ME: an UNINSTANTIATED generic interface carrying a property compiles fine on
    a compiler that cannot do it, because its body is never parsed. The obvious
    probe -- a plain non-generic interface with a property -- passes for the same
    reason and is not the question either. INSTANTIATE, and run it. My first
    probe was the non-generic one and it was worthless; the note said so before
    I wrote it. Generalised in debugging-playbook.md, "A PROBE CAN BE DRAWN FROM
    A POPULATION WHERE THE MACHINERY NEVER RUNS".

    DO NOT REMOVE THE PROPERTY AS UNUSED. It is what cleared Track P's corpus
    rung 6b -- generics.collections compiles end to end only with it -- and that
    is attributed by ablation, not by plausibility: same binary, same source,
    this one line removed gives `for-in: enumerator has no readable Current` at
    generics.collections.pas:1481. See feature-pascal-corpus-expansion.

    The non-generic TObject-based pair FPC keeps in objpash.inc:273/280 is not
    here either; nothing in the corpus references it. Add it when something
    does. }
  IEnumerator<T> = interface
    function GetCurrent: T;
    function MoveNext: Boolean;
    procedure Reset;
    property Current: T read GetCurrent;
  end;

  IEnumerable<T> = interface
    function GetEnumerator: IEnumerator<T>;
  end;

  { ---- TPersistent: assignable base (FPC Classes surface) ---- }
  {$M+}
  TPersistent = class(TObject)
  protected
    procedure AssignTo(Dest: TPersistent); virtual;
    function GetOwner: TPersistent; virtual;
  public
    procedure Assign(Source: TPersistent); virtual;
    function GetNamePath: string; virtual;
  end;
  {$M-}

  TPersistentClass = class of TPersistent;

  { counts references through its owner; without one it is never freed by them }
  TInterfacedPersistent = class(TPersistent, IInterface)
  private
    FOwnerInterface: IInterface;
    procedure FindOwner;
  protected
    function _AddRef: Integer; cdecl;
    function _Release: Integer; cdecl;
  public
    function QueryInterface(constref IID: TGuid; out Obj): HResult; virtual; cdecl;
  end;

  { ---- TComponent: owner/child component model (FPC Classes surface) ----
    A component owns the components created with it as AOwner; freeing the owner
    frees them. This is the base FCL/LCL units build on. Streaming (TReader) is
    the separate classes_lite.TComponent for pxx's own PCL widget stack; this is
    the FPC-facing `uses Classes` surface. }
  TOperation = (opInsert, opRemove);
  TComponentState = set of (csLoading, csReading, csWriting, csDestroying, csDesigning, csAncestor,
    csUpdating, csFixups, csFreeNotification, csInline, csDesignInstance);

  TComponent = class;
  TComponentClass = class of TComponent;

  { ---- TComponentEnumerator: `for C in AComponent` over its owned children ----
    FPC's classesh.inc:1874. Declared with the two above and for the same
    reason -- tenumerators1.pp names the type and drives it by hand.
    THAT ROW STILL DOES NOT PASS and this does not make it: it also wants
    TCollection / TCollectionItem / TCollectionEnumerator, which this RTL does
    not have at all. Verified by probe rather than by that row -- see
    test/lib_classes_enumerators.pas, whose
    component section matches fpc 3.2.2. }
  TComponentEnumerator = class
  private
    FComponent: TComponent;
    FPosition: Integer;
  public
    constructor Create(AComponent: TComponent);
    function GetCurrent: TComponent;
    function MoveNext: Boolean;
    property Current: TComponent read GetCurrent;
  end;

  TComponent = class(TPersistent, IInterface)
  private
    FOwner: TComponent;
    FComponents: array of TComponent;
    FComponentCount: Integer;
    FName: string;
    FTag: NativeInt;
    FState: TComponentState;
    FNotify: array of TComponent;   { told when this one is destroyed }
    function GetComponent(Index: Integer): TComponent;
    function GetComponentIndex: Integer;
    procedure SetComponentIndex(Value: Integer);
    procedure DropNotify(c: TComponent);
  protected
    function GetOwner: TPersistent; override;
    procedure SetName(const NewName: string); virtual;
    procedure ValidateRename(AComponent: TComponent; const CurName, NewName: string); virtual;
    procedure Notification(AComponent: TComponent; Operation: TOperation); virtual;
    procedure Loaded; virtual;
    procedure Updating; virtual;
    procedure Updated; virtual;
    { no reference counting: a component belongs to its owner }
    function QueryInterface(constref IID: TGuid; out Obj): HResult; virtual; cdecl;
    function _AddRef: Integer; cdecl;
    function _Release: Integer; cdecl;
  public
    constructor Create(AOwner: TComponent); virtual;
    destructor Destroy; override;
    procedure InsertComponent(AComponent: TComponent);
    procedure RemoveComponent(AComponent: TComponent);
    function FindComponent(const AName: string): TComponent;
    procedure DestroyComponents;
    procedure Destroying;
    procedure FreeNotification(AComponent: TComponent);
    procedure RemoveFreeNotification(AComponent: TComponent);
    function GetNamePath: string; override;
    function GetParentComponent: TComponent; virtual;
    function HasParent: Boolean; virtual;
    property ComponentState: TComponentState read FState;
    property ComponentIndex: Integer read GetComponentIndex write SetComponentIndex;
    property Owner: TComponent read FOwner;
    property Components[Index: Integer]: TComponent read GetComponent;
    property ComponentCount: Integer read FComponentCount;
    property Name: string read FName write SetName;
    property Tag: NativeInt read FTag write FTag;
    { `for C in AComponent` -- iterates the components this one OWNS. }
    function GetEnumerator: TComponentEnumerator;
  end;

  { ---- TStream: abstract byte stream + TMemoryStream concrete ---- }
  TSeekOrigin = (soBeginning, soCurrent, soEnd);

const
  { Delphi's older names for the same three values, which is what most existing
    code writes (FPC accepts both, and Ord() agrees: 0, 1, 2). Aliases rather
    than a second enum, so a Seek written either way is the same call. }
  soFromBeginning = 0;
  soFromCurrent = 1;
  soFromEnd = 2;

type

  TStream = class
  private
    FSeeking: Boolean;   { in one Seek on behalf of the other }
  protected
    function GetSize: Int64; virtual;
    function GetPosition: Int64; virtual;
    procedure SetPosition(const Pos: Int64); virtual;
    procedure SetSize64(const NewSize: Int64); virtual;
    { a descendant overrides either SetSize and either Seek, as in FPC }
    procedure SetSize(NewSize: Longint); overload; virtual;
    procedure SetSize(const NewSize: Int64); overload; virtual;
    procedure InvalidSeek; virtual;
    procedure ReadNotImplemented;
    procedure WriteNotImplemented;
    procedure Discard(const Count: Int64);
    { for a stream that cannot seek: reads on to a place ahead of Pos }
    procedure FakeSeekForward(Offset: Int64; const Origin: TSeekOrigin; const Pos: Int64);
  public
    function Read(var Buffer; Count: Longint): Longint; virtual; abstract;
    function Write(const Buffer; Count: Longint): Longint; virtual; abstract;
    function Seek(Offset: Longint; Origin: Word): Longint; overload; virtual;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; overload; virtual;
    procedure ReadBuffer(var Buffer; Count: Longint);
    procedure WriteBuffer(const Buffer; Count: Longint);
    { Count = 0: the whole Source from its start, as in FPC }
    function CopyFrom(Source: TStream; Count: Int64): Int64;
    function ReadByte: Byte;
    function ReadWord: Word;
    function ReadDWord: Cardinal;
    function ReadQWord: QWord;
    function ReadAnsiString: string;
    procedure WriteByte(b: Byte);
    procedure WriteWord(w: Word);
    procedure WriteDWord(d: Cardinal);
    procedure WriteQWord(q: QWord);
    procedure WriteAnsiString(const S: string); virtual;
    property Position: Int64 read GetPosition write SetPosition;
    property Size: Int64 read GetSize write SetSize64;
  end;

  { a stream over memory that somebody else may own: Read, Seek and Save }
  TCustomMemoryStream = class(TStream)
  private
    FMemory: Pointer;
    FSize: Int64;
    FPosition: Int64;
  protected
    function GetSize: Int64; override;
    function GetPosition: Int64; override;
    procedure SetPointer(Ptr: Pointer; ASize: PtrInt);
  public
    function Read(var Buffer; Count: Longint): Longint; override;
    function Write(const Buffer; Count: Longint): Longint; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    procedure SaveToStream(Stream: TStream);
    procedure SaveToFile(const FileName: string);
    property Memory: Pointer read FMemory;
  end;

  TMemoryStream = class(TCustomMemoryStream)
  private
    FCapacity: PtrInt;
    procedure SetCapacity(NewCapacity: PtrInt);
  protected
    { the block for NewCapacity bytes, which it may round up }
    function Realloc(var NewCapacity: PtrInt): Pointer; virtual;
    property Capacity: PtrInt read FCapacity write SetCapacity;
  public
    destructor Destroy; override;
    procedure SetSize(NewSize: Longint); overload; override;
    procedure SetSize(const NewSize: Int64); overload; override;
    function Write(const Buffer; Count: Longint): Longint; override;
    procedure Clear;
    procedure LoadFromStream(Stream: TStream);
    procedure LoadFromFile(const FileName: string);
  end;

const
  { TFileStream open modes (FPC/Delphi). Share modes are accepted and ignored
    — this RTL has no locking; the or-composition still type-checks. }
  fmCreate        = $FF00;
  fmOpenRead      = 0;
  fmOpenWrite     = 1;
  fmOpenReadWrite = 2;
  fmShareCompat    = 0;
  fmShareExclusive = $10;
  fmShareDenyWrite = $20;
  fmShareDenyRead  = $30;
  fmShareDenyNone  = $40;

  { FPC's bound for TPointerList. A TYPE bound only -- the array type is never
    instantiated, only pointed at, so this costs nothing at runtime. Spelled as
    FPC spells it so that vendored sources comparing against it agree. }
  MaxListSize = MaxInt div 16;

type
  TBytesStream = class(TMemoryStream)
  private
    FBytes: TBytes;
  protected
    function Realloc(var NewCapacity: PtrInt): Pointer; override;
  public
    constructor Create(const ABytes: TBytes); virtual;
    { may be longer than Size }
    property Bytes: TBytes read FBytes;
  end;

  { ---- TStringStream: a stream over a string ----
    FPC's TStringStream is a TStream whose contents ARE a string: construct it with the text
    to read, or write into it and read the accumulated text back out of DataString. fpjson's
    TJSONData.AsJSON formats through one.

    Built on TBytesStream, which already has the buffer, the growth and the seek discipline
    -- this only adds the string <-> bytes ends. }
  TStringStream = class(TBytesStream)
  private
    function GetDataString: string;
  public
    constructor Create; overload;
    constructor Create(const AString: string); overload;
    { strings are bytes here: the page is taken as given }
    constructor Create(const AString: string; ACodePage: Integer); overload;
    { The stream's bytes, as a string. Reading it does not move Position. }
    property DataString: string read GetDataString;
    { FPC convenience: append text at the current position. }
    procedure WriteString(const AString: string);
    { FPC convenience: read Count bytes from the current position as a string. }
    function ReadString(Count: Longint): string;
  end;

  { a stream over another one, which it can own }
  TOwnerStream = class(TStream)
  protected
    FOwner: Boolean;
    FSource: TStream;
  public
    constructor Create(ASource: TStream);
    destructor Destroy; override;
    property Source: TStream read FSource;
    property SourceOwner: Boolean read FOwner write FOwner;
  end;

  { a stream over an open file; the caller closes it }
  THandleStream = class(TStream)
  private
    FHandle: Integer;
  protected
    function GetSize: Int64; override;
    function GetPosition: Int64; override;
    procedure SetPosition(const Pos: Int64); override;
    procedure SetSize(NewSize: Longint); overload; override;
    procedure SetSize(const NewSize: Int64); overload; override;
  public
    constructor Create(AHandle: Integer);
    function Read(var Buffer; Count: Longint): Longint; override;
    function Write(const Buffer; Count: Longint): Longint; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
    property Handle: Integer read FHandle;
  end;

  TFileStream = class(THandleStream)
  private
    FFileName: string;
  public
    constructor Create(const AFileName: string; Mode: Word); overload;
    { Rights: the access bits of a file that is made here }
    constructor Create(const AFileName: string; Mode: Word; Rights: Cardinal); overload;
    destructor Destroy; override;
    property FileName: string read FFileName;
  end;

  { FPC TList mutation-notification hook. A descendant (e.g. TObjectList)
    overrides Notify to react to element add/remove — the mechanism that lets
    an owning list free its objects on Delete/Clear. Base Notify does nothing. }
  TListNotification = (lnAdded, lnExtracted, lnDeleted);

  { FPC's view of a TList's internal storage, so real code can walk the list
    without paying GetItem per element. The array bound is a TYPE bound only --
    the type is never instantiated, it is only ever reached through
    PPointerList, exactly as in FPC. }
  TPointerList = array[0..MaxListSize - 1] of Pointer;
  PPointerList = ^TPointerList;

  { ---- TList: a growable list of untyped pointers ---- }
  TList = class;
  TFPList = class;

  { ---- TListEnumerator / TFPListEnumerator ----
    Same shape and same reason as TStringsEnumerator above: FPC's classesh.inc
    (:287 and :206) declares them as plain classes with GetCurrent / MoveNext /
    Current, and tenumerators1.pp names both types and drives them BY HAND
    (`Enumerator := List.GetEnumerator; while Enumerator.MoveNext do`), so the
    type name and the manual protocol are surface rather than an internal
    choice. Both yield Pointer, as FPC's do.

    NOTE OUR HIERARCHY IS INVERTED RELATIVE TO FPC'S and that is deliberate and
    pre-existing: here TFPList descends from TList, where FPC keeps them
    separate. The two enumerators are still declared separately, because the
    corpus names TFPListEnumerator as its own type. }
  { <0, 0, >0 }
  TListSortCompare = function(Item1, Item2: Pointer): Integer;

  { how TList.Assign puts two lists together }
  TListAssignOp = (laCopy, laAnd, laOr, laXor, laSrcUnique, laDestUnique);

  TListCallback = procedure(data, arg: Pointer) of object;
  TListStaticCallback = procedure(data, arg: Pointer);

  TListEnumerator = class
  private
    FList: TList;
    FPosition: Integer;
  public
    constructor Create(AList: TList);
    function GetCurrent: Pointer;
    function MoveNext: Boolean;
    property Current: Pointer read GetCurrent;
  end;

  TFPListEnumerator = class
  private
    FList: TFPList;
    FPosition: Integer;
  public
    constructor Create(AList: TFPList);
    function GetCurrent: Pointer;
    function MoveNext: Boolean;
    property Current: Pointer read GetCurrent;
  end;

  TList = class
  private
    FItems: array of Pointer;
    FCount: Integer;
    function GetList: PPointerList;
  protected
    function Get(Index: Integer): Pointer;
    procedure Put(Index: Integer; Item: Pointer);
    procedure Notify(Ptr: Pointer; Action: TListNotification); virtual;
  public
    destructor Destroy; override;   { Clear: a descendant hears of every item }
    function Add(Item: Pointer): Integer;
    procedure AddList(AList: TList);
    function Expand: TList;
    procedure Clear; virtual;
    procedure Delete(Index: Integer);
    procedure Insert(Index: Integer; Item: Pointer);
    function IndexOf(Item: Pointer): Integer;
    function Remove(Item: Pointer): Integer;
    function First: Pointer;
    function Last: Pointer;
    procedure Exchange(Index1, Index2: Integer);
    procedure Move(CurIndex, NewIndex: Integer);
    function Extract(Item: Pointer): Pointer;
    procedure Pack;
    procedure Sort(Compare: TListSortCompare);
    function GetCapacity: Integer;
    procedure SetCapacity(NewCapacity: Integer);
    property Capacity: Integer read GetCapacity write SetCapacity;
    { Count IS WRITABLE, as in FPC: `property Count: Integer read FCount write
      SetCount`. It was read-only here, so the FPC idiom for truncating a list
      back to a mark -- `for i:=Old to L.Count-1 do TFoo(L[i]).Release;
      L.Count:=Old;` -- was refused with `property is read-only`, a diagnostic
      about the DECLARATION for what is really a missing accessor. fcl-passrc
      pparser.pp:4768 does exactly that in ParseVarList's error path, and it is
      the ordinary way to unwind a partially built list.
      feature-b-tlist-count-is-writable }
    procedure SetCount(NewCount: Integer);
    property Count: Integer read FCount write SetCount;
    property Items[Index: Integer]: Pointer read Get write Put; default;
    { The FPC idiom `L.List^[i]`. A dynamic array's handle IS the address of
      element 0 with an 8-byte stride, which is the layout PPointerList
      expects, so this is a cast and not a reshaping. nil on an empty list,
      as in FPC -- `Count` is what says whether it may be indexed. }
    property List: PPointerList read GetList;
    { `for P in AList` and tenumerators1's hand-driven form. }
    function GetEnumerator: TListEnumerator;
    { This list (or ListA, with ListB given) combined with ListA (ListB):
      laAnd the items in both, laOr in either, laXor in one only, laSrcUnique
      those of the first only, laDestUnique those of the second only. }
    procedure Assign(ListA: TList; AOperator: TListAssignOp = laCopy; ListB: TList = nil);
  end;

  { ---- TFPList: FPC's plain pointer list ----
    In FPC, TFPList is the non-notifying pointer list and TList adds the Notify hook
    on top. Our TList already carries exactly TFPList's surface (Add / Clear / Delete
    / Insert / IndexOf / Remove / Count / Items), so TFPList is that list under the
    name FPC sources actually write — fcl-fpcunit's suites are full of it. A
    descendant rather than an alias, so it is a distinct class for `is`/`as` and for
    a parameter typed TFPList. }
  TFPList = class(TList)
  public
    { Reintroduced rather than inherited: tenumerators1.pp declares
      `Enumerator: TFPListEnumerator` and assigns `List.GetEnumerator` to it, so
      the STATIC result type has to be the TFPList one. Inheriting TList's would
      return a TListEnumerator and the assignment would be refused -- FPC keeps
      the two separate for the same reason. }
    function GetEnumerator: TFPListEnumerator;
    procedure ForEachCall(proc2call: TListCallback; arg: Pointer); overload;
    procedure ForEachCall(proc2call: TListStaticCallback; arg: Pointer); overload;
  end;

  TStrings = class;

  { ---- TStringsEnumerator: what `for S in AStringList` binds to ----
    Shape copied from FPC's classesh.inc:592 -- a plain class with GetCurrent /
    MoveNext / Current, NOT one of the interface pairs, because that is what the
    corpus writes: tenumerators1.pp declares `Enumerator: TStringsEnumerator`
    and drives it by hand, so the NAME and the manual protocol are both part of
    the surface, not an implementation detail we may choose differently.

    WHY IT WAS MISSING AND WHY THAT LOOKED LIKE A FRONTEND BUG: for-in over a
    TStrings was recorded for months as an enumerator-SELECTION gap. The
    selection mechanism was fixed 2026-09-07 (a container carrying both a
    GetEnumerator and an `operator enumerator` now chooses by the loop
    variable's type) and tforin24 still failed -- because TStrings declared no
    GetEnumerator at all, so there was nothing for the selection to select and
    the object-yielding `operator enumerator` in the test file took BOTH loops.
    The diversion had nothing to divert to. A missing declaration and a wrong
    choice present the same way at the call site.

    Positioned before TStrings and after the forward so the enumerator can name
    it; FPC does the same thing in the same order. }
  TStringsEnumerator = class
  private
    FStrings: TStrings;
    FPosition: Integer;
  public
    constructor Create(AStrings: TStrings);
    function GetCurrent: string;
    function MoveNext: Boolean;
    property Current: string read GetCurrent;
  end;

  { ---- TStrings: abstract string-list base ---- }
  TStringsFilterMethod = function(const s: string): Boolean of object;
  TStringsMapMethod = function(const s: string): string of object;
  TStringsReduceMethod = function(const s1, s2: string): string of object;
  TStringsForEachMethod = procedure(const CurrentValue: string) of object;
  TStringsForEachMethodEx = procedure(const CurrentValue: string; const index: Integer) of object;

  TStrings = class(TPersistent)
  private
    FEncoding, FDefaultEncoding: TEncoding;
    FWriteBOM: Boolean;
    function GetDefaultEncoding: TEncoding;
    FUpdateCount: Integer;
    FNoLastBreak: Boolean;
    FLineBreak: string;
    function GetLineBreak: string;
    function GetTrailingLineBreak: Boolean;
    procedure SetTrailingLineBreak(Value: Boolean);
  protected
    { BeginUpdate and EndUpdate call it at the outermost level }
    procedure SetUpdateState(Updating: Boolean); virtual;
    function GetCapacity: Integer; virtual;
    procedure SetCapacity(NewCapacity: Integer); virtual;
    property UpdateCount: Integer read FUpdateCount;
    function Get(Index: Integer): string; virtual; abstract;
    function GetCount: Integer; virtual; abstract;
    function GetObject(Index: Integer): TObject; virtual; abstract;
    procedure Put(Index: Integer; const S: string); virtual; abstract;
    procedure PutObject(Index: Integer; AObject: TObject); virtual; abstract;
    { THE one place a string comparison is decided, for every lookup on this
      class and its descendants — IndexOf, IndexOfName, Values, and (in
      TStringList) Find, Sort and the sorted Add. Virtual so TStringList can
      make it follow CaseSensitive; case-INSENSITIVE here, which is FPC's
      default for a bare TStrings.

      It lives on TStrings and not on TStringList because it was on TStringList,
      and the lookups that could not reach it grew their own comparisons instead
      — three mechanisms for one concept, disagreeing in BOTH directions:
      IndexOf compared with `=` and so stayed case-sensitive when the flag said
      otherwise, while IndexOfName hardcoded SameText and stayed
      case-insensitive when the flag said otherwise. Only Find/Sort were right.
      ([[bug-b-tstringlist-lookups-use-three-different-comparisons]]) }
    function CompareStrings(const S1, S2: string): Integer; virtual;
    function DoCompareText(const S1, S2: string): PtrInt; virtual;
    function GetTextStr: string; virtual;
    procedure SetTextStr(const Value: string); virtual;
  public
    function Add(const S: string): Integer; virtual;
    function AddObject(const S: string; AObject: TObject): Integer; virtual;
    procedure Clear; virtual; abstract;
    procedure Delete(Index: Integer); virtual; abstract;
    procedure Insert(Index: Integer; const S: string); virtual; abstract;
    function IndexOf(const S: string): Integer; overload; virtual;
    { `for S in AStrings` -- see TStringsEnumerator above. }
    function GetEnumerator: TStringsEnumerator;
    function GetText: string;
    procedure SetText(const Value: string);
    procedure LoadFromStream(Stream: TStream); overload; virtual;
    procedure LoadFromStream(Stream: TStream; AEncoding: TEncoding); overload; virtual;
    procedure SaveToStream(Stream: TStream); overload; virtual;
    procedure SaveToStream(Stream: TStream; AEncoding: TEncoding); overload; virtual;
    procedure LoadFromFile(const FileName: string); overload; virtual;
    procedure LoadFromFile(const FileName: string; AEncoding: TEncoding); overload; virtual;
    procedure SaveToFile(const FileName: string); overload; virtual;
    procedure SaveToFile(const FileName: string; AEncoding: TEncoding); overload; virtual;
    { the encoding of the last load, nil before one; used by a save without one }
    property Encoding: TEncoding read FEncoding;
    property DefaultEncoding: TEncoding read GetDefaultEncoding write FDefaultEncoding;
    property WriteBOM: Boolean read FWriteBOM write FWriteBOM;
    procedure Assign(Source: TPersistent); override;
    procedure AddStrings(Source: TStrings); overload; virtual;
    procedure AddStrings(Source: TStrings; ClearFirst: Boolean); overload;
    procedure AddStrings(const Source: array of string); overload; virtual;
    procedure AddStrings(const Source: array of string; ClearFirst: Boolean); overload;
    procedure SetStrings(Source: TStrings); overload; virtual;
    procedure SetStrings(const Source: array of string); overload; virtual;
    procedure AddText(const S: string); virtual;
    procedure AddCommaText(const S: string);
    procedure AddDelimitedText(const S: string; ADelimiter: Char; AStrictDelimiter: Boolean); overload;
    procedure AddDelimitedText(const S: string); overload;
    procedure InsertObject(Index: Integer; const S: string; AObject: TObject);
    function ExtractName(const S: string): string;
    procedure GetNameValue(Index: Integer; out AName, AValue: string);
    function IndexOf(const S: string; aStart: Integer): Integer; overload; virtual;
    function LastIndexOf(const S: string): Integer; overload;
    function LastIndexOf(const S: string; aStart: Integer): Integer; overload; virtual;
    function ToStringArray: TStringArray; overload;
    function ToStringArray(aStart, aEnd: Integer): TStringArray; overload;
    procedure Fill(const aValue: string; aStart, aEnd: Integer);
    procedure Filter(aFilter: TStringsFilterMethod; aList: TStrings); overload;
    function Filter(aFilter: TStringsFilterMethod): TStrings; overload;
    procedure Map(aMap: TStringsMapMethod; aList: TStrings); overload;
    function Map(aMap: TStringsMapMethod): TStrings; overload;
    function Reduce(aReduceMethod: TStringsReduceMethod; const startingValue: string): string;
    procedure ForEach(aCallback: TStringsForEachMethod); overload;
    procedure ForEach(aCallback: TStringsForEachMethodEx); overload;
    procedure Reverse(aList: TStrings); overload;
    function Reverse: TStrings; overload;
    procedure Slice(fromIndex: Integer; aList: TStrings); overload;
    function Slice(fromIndex: Integer): TStrings; overload;
    function Pop: string;
    function Shift: string;
    procedure Append(const S: string);
    function AddPair(const Name, Value: string): TStrings;
    function Equals(Other: TStrings): Boolean;
    function IndexOfObject(AObject: TObject): Integer; virtual;
    procedure Exchange(Index1, Index2: Integer); virtual;
    procedure Move(CurIndex, NewIndex: Integer); virtual;
    procedure BeginUpdate;
    procedure EndUpdate;
    { ---- the Name=Value surface ----
      A TStrings doubles as a string-keyed map in FPC and Delphi, and real
      source leans on it hard: Synapse's cookie jar is
      `FCookies.Values[name] := v` and nothing else. The separator is a
      settable field because FPC exposes it and `:` shows up in header
      parsers; the constructor gives it FPC's default. Name matching is
      CASE-INSENSITIVE, as FPC's is. }
    NameValueSeparator: Char;

    { ---- the CommaText / DelimitedText surface ----
      A TStrings is also how FPC code parses and emits a delimited line, and
      the QUOTING RULES are the whole job. Read off an FPC build case by case,
      because none of them is obvious from the description:

      Writing: an item is quoted when it contains the Delimiter, the QuoteChar,
      or — unless StrictDelimiter — any character <= ' '. An embedded QuoteChar
      is DOUBLED. An empty item normally writes as nothing (`a,,b`), with one
      exception: a list of exactly one empty string writes as `""`, which is
      what keeps it distinguishable from an empty list. A list with no items
      writes as ''.

      Reading: a quoted section is taken literally with doubled QuoteChars
      collapsed. Unless StrictDelimiter, WHITESPACE ALSO SEPARATES — `a b,c d`
      parses to FOUR items, not two — and space around an item is dropped. Under
      StrictDelimiter only the Delimiter separates and spacing is preserved.

      CommaText is DelimitedText pinned to ',' and '"' and forced NON-strict,
      and reading or writing it does NOT disturb Delimiter/QuoteChar/
      StrictDelimiter. }
    Delimiter: Char;
    QuoteChar: Char;
    StrictDelimiter: Boolean;
    AlwaysQuote: Boolean;
    function BuildDelimited(delim, quote: Char; strict: Boolean): string;
    procedure AddDelimited(const Value: string; delim, quote: Char; strict: Boolean);
    function NewOfThisClass: TStrings;
    procedure ParseDelimited(const Value: string; delim, quote: Char; strict: Boolean);
    function GetDelimitedText: string;
    procedure SetDelimitedText(const Value: string);
    function GetCommaText: string;
    procedure SetCommaText(const Value: string);

    constructor Create;
    function IndexOfName(const Name: string): Integer; virtual;
    function GetName(Index: Integer): string;
    function GetValue(const Name: string): string;
    procedure SetValue(const Name, Value: string);
    function GetValueFromIndex(Index: Integer): string;
    procedure SetValueFromIndex(Index: Integer; const Value: string);
    property Capacity: Integer read GetCapacity write SetCapacity;
    property LineBreak: string read GetLineBreak write FLineBreak;
    { Text without a line break after the last line }
    property SkipLastLineBreak: Boolean read FNoLastBreak write FNoLastBreak;
    property TrailingLineBreak: Boolean read GetTrailingLineBreak write SetTrailingLineBreak;
    property Count: Integer read GetCount;
    property Strings[Index: Integer]: string read Get write Put; default;
    property Objects[Index: Integer]: TObject read GetObject write PutObject;
    property Text: string read GetTextStr write SetTextStr;
    property DelimitedText: string read GetDelimitedText write SetDelimitedText;
    property CommaText: string read GetCommaText write SetCommaText;
    property Names[Index: Integer]: string read GetName;
    { Assigning an empty value here keeps `Name=` with an empty value; it is
      ValueFromIndex that deletes. Both follow FPC, measured. }
    property Values[const Name: string]: string read GetValue write SetValue;
    property ValueFromIndex[Index: Integer]: string
      read GetValueFromIndex write SetValueFromIndex;
  end;

  TStringList = class;
  TStringListSortCompare = function(List: TStringList; Index1, Index2: Integer): Integer;

  { ---- TStringList: concrete string list with paired objects ---- }
  TStringItem = record
    FStr: string;
    FObj: TObject;
  end;

  { FPC's TStringList duplicate policy, meaningful only while Sorted:
    dupIgnore drops a repeat, dupError raises, dupAccept keeps both. }
  TDuplicates = Types.TDuplicates;

const
  dupIgnore = Types.dupIgnore;
  dupAccept = Types.dupAccept;
  dupError  = Types.dupError;

type

  TStringList = class(TStrings)
  private
    FList: array of TStringItem;
    FCount: Integer;
    FSorted: Boolean;
    FDuplicates: TDuplicates;
    FCaseSensitive: Boolean;
    FOwnsObjects: Boolean;
    FOnChange: TNotifyEvent;
    FOnChanging: TNotifyEvent;
    procedure CheckIndex(Index: Integer);
    procedure SetSorted(Value: Boolean);
    procedure SetCaseSensitive(Value: Boolean);
  protected
    function Get(Index: Integer): string; override;
    function GetCount: Integer; override;
    function GetObject(Index: Integer): TObject; override;
    procedure Put(Index: Integer; const S: string); override;
    procedure PutObject(Index: Integer; AObject: TObject); override;
    { Follows CaseSensitive. FPC compares case-INSENSITIVELY unless it is set,
      which is why `Sort` on (Banana, apple, Cherry) yields apple, Banana,
      Cherry and not the ASCII order. Overriding TStrings' virtual is what makes
      the INHERITED lookups (IndexOf, IndexOfName, Values) follow the flag too. }
    function DoCompareText(const S1, S2: string): PtrInt; override;
    procedure InsertItem(Index: Integer; const S: string); virtual;
    procedure Changed; virtual;
    procedure Changing; virtual;
    procedure SetUpdateState(Updating: Boolean); override;
    function GetCapacity: Integer; override;
    procedure SetCapacity(NewCapacity: Integer); override;
  public
    constructor Create;
    destructor Destroy; override;
    procedure Clear; override;
    procedure Delete(Index: Integer); override;
    procedure Insert(Index: Integer; const S: string); override;
    function Add(const S: string): Integer; override;
    function IndexOf(const S: string): Integer; overload; override;
    { Binary search over a sorted list. Returns whether S is present; Index is
      where it is, or where it WOULD be inserted when it is not — that second
      use is what the sorted Add needs, so the two cannot drift apart. }
    function Find(const S: string; var Index: Integer): Boolean; virtual;
    procedure Sort; virtual;
    procedure CustomSort(Compare: TStringListSortCompare); virtual;
    procedure Exchange(Index1, Index2: Integer); override;
    property Sorted: Boolean read FSorted write SetSorted;
    property Duplicates: TDuplicates read FDuplicates write FDuplicates;
    property CaseSensitive: Boolean read FCaseSensitive write SetCaseSensitive;
    { frees the objects of the lines it drops }
    property OwnsObjects: Boolean read FOwnsObjects write FOwnsObjects;
    property OnChange: TNotifyEvent read FOnChange write FOnChange;
    property OnChanging: TNotifyEvent read FOnChanging write FOnChanging;
  end;

  { ---- TBits: a growing row of bits ---- }
  TBits = class(TObject)
  private
    FBits: array of LongWord;
    FBSize: LongInt;
    FFindIndex: LongInt;
    FFindState: Boolean;
    procedure SetBit(Bit: LongInt; Value: Boolean);
    procedure SetSize(Value: LongInt);
    procedure CheckBit(Bit: LongInt; InSize: Boolean);
    function Scan(from, step: LongInt): LongInt;
  public
    constructor Create(TheSize: LongInt = 0); virtual;
    function GetFSize: LongInt;
    procedure SetOn(Bit: LongInt);
    procedure Clear(Bit: LongInt);
    procedure ClearAll;
    procedure CopyBits(BitSet: TBits);
    procedure AndBits(BitSet: TBits);
    procedure OrBits(BitSet: TBits);
    procedure XorBits(BitSet: TBits);
    procedure NotBits(BitSet: TBits);
    function Get(Bit: LongInt): Boolean;
    procedure Grow(NBit: LongInt);
    function Equals(BitSet: TBits): Boolean;
    procedure SetIndex(Index: LongInt);
    { -1 when there is none }
    function FindFirstBit(State: Boolean): LongInt;
    function FindNextBit: LongInt;
    function FindPrevBit: LongInt;
    { the first bit that is off }
    function OpenBit: LongInt;
    property Bits[Bit: LongInt]: Boolean read Get write SetBit; default;
    property Size: LongInt read FBSize write SetSize;
  end;

  { ---- TThreadList: a TList behind a lock (a threaded build only locks) ---- }
  TThreadList = class
  private
    FList: TList;
    FDuplicates: TDuplicates;
    {$ifdef PXX_THREADSAFE}FLock: TRTLCriticalSection;{$endif}
  public
    constructor Create;
    destructor Destroy; override;
    procedure Add(Item: Pointer);
    procedure Clear;
    function LockList: TList;
    procedure Remove(Item: Pointer);
    procedure UnlockList;
    property Duplicates: TDuplicates read FDuplicates write FDuplicates;
  end;

  { ---- interface lists ---- }
  IInterfaceList = interface ['{285DEA8A-B865-11D1-AAA7-00C04FB17A72}']
    function Get(i: Integer): IInterface;
    function GetCapacity: Integer;
    function GetCount: Integer;
    procedure Put(i: Integer; item: IInterface);
    procedure SetCapacity(NewCapacity: Integer);
    procedure SetCount(NewCount: Integer);
    procedure Clear;
    procedure Delete(index: Integer);
    procedure Exchange(index1, index2: Integer);
    function First: IInterface;
    function IndexOf(const item: IInterface): Integer;
    function Add(item: IInterface): Integer;
    procedure Insert(i: Integer; item: IInterface);
    function Last: IInterface;
    function Remove(item: IInterface): Integer;
    procedure Lock;
    procedure Unlock;
    property Capacity: Integer read GetCapacity write SetCapacity;
    property Count: Integer read GetCount write SetCount;
    property Items[index: Integer]: IInterface read Get write Put; default;
  end;

  TInterfaceList = class;
  TInterfaceListEnumerator = class
  private
    FList: TInterfaceList;
    FPosition: Integer;
  public
    constructor Create(AList: TInterfaceList);
    function GetCurrent: IInterface;
    function MoveNext: Boolean;
    property Current: IInterface read GetCurrent;
  end;

  TInterfaceList = class(TInterfacedObject, IInterfaceList)
  private
    FItems: array of IInterface;
    FCount: Integer;
    {$ifdef PXX_THREADSAFE}FLock: TRTLCriticalSection;{$endif}
    procedure CheckIndex(i, limit: Integer);
  protected
    function Get(i: Integer): IInterface;
    function GetCapacity: Integer;
    function GetCount: Integer;
    procedure Put(i: Integer; item: IInterface);
    procedure SetCapacity(NewCapacity: Integer);
    procedure SetCount(NewCount: Integer);
  public
    constructor Create;
    destructor Destroy; override;
    procedure Clear;
    procedure Delete(index: Integer);
    procedure Exchange(index1, index2: Integer);
    function First: IInterface;
    function GetEnumerator: TInterfaceListEnumerator;
    function IndexOf(const item: IInterface): Integer;
    function Add(item: IInterface): Integer;
    procedure Insert(i: Integer; item: IInterface);
    function Last: IInterface;
    function Remove(item: IInterface): Integer;
    procedure Lock;
    procedure Unlock;
    property Capacity: Integer read GetCapacity write SetCapacity;
    property Count: Integer read GetCount write SetCount;
    property Items[index: Integer]: IInterface read Get write Put; default;
  end;

  { ---- TCollection: a list of items of one class, which it owns ---- }
  TCollection = class;
  TCollectionItem = class(TPersistent)
  private
    FCollection: TCollection;
    FID: Integer;
    FUpdateCount: Integer;
    function GetIndex: Integer;
  protected
    procedure SetCollection(Value: TCollection); virtual;
    procedure Changed(AllItems: Boolean);
    function GetOwner: TPersistent; override;
    function GetDisplayName: string; virtual;
    procedure SetIndex(Value: Integer); virtual;
    procedure SetDisplayName(const Value: string); virtual;
    property UpdateCount: Integer read FUpdateCount;
  public
    constructor Create(ACollection: TCollection); virtual;
    destructor Destroy; override;
    function GetNamePath: string; override;
    property Collection: TCollection read FCollection write SetCollection;
    property ID: Integer read FID;
    property Index: Integer read GetIndex write SetIndex;
    property DisplayName: string read GetDisplayName write SetDisplayName;
  end;
  TCollectionItemClass = class of TCollectionItem;
  TCollectionNotification = (cnAdded, cnExtracting, cnDeleting);
  TCollectionSortCompare = function(Item1, Item2: TCollectionItem): Integer;

  TCollectionEnumerator = class
  private
    FCollection: TCollection;
    FPosition: Integer;
  public
    constructor Create(ACollection: TCollection);
    function GetCurrent: TCollectionItem;
    function MoveNext: Boolean;
    property Current: TCollectionItem read GetCurrent;
  end;

  TCollection = class(TPersistent)
  private
    FItemClass: TCollectionItemClass;
    FItems: TFPList;
    FUpdateCount: Integer;
    FNextID: Integer;
    FPropName: string;
    function GetCount: Integer;
    procedure InsertItem(Item: TCollectionItem);
    procedure RemoveItem(Item: TCollectionItem);
  protected
    procedure Changed;
    function GetItem(Index: Integer): TCollectionItem;
    procedure SetItem(Index: Integer; Value: TCollectionItem);
    procedure SetItemName(Item: TCollectionItem); virtual;
    { Item = nil: the whole collection changed }
    procedure Update(Item: TCollectionItem); virtual;
    procedure Notify(Item: TCollectionItem; Action: TCollectionNotification); virtual;
    property PropName: string read FPropName write FPropName;
    property UpdateCount: Integer read FUpdateCount;
  public
    constructor Create(AItemClass: TCollectionItemClass);
    destructor Destroy; override;
    function Owner: TPersistent;
    function Add: TCollectionItem;
    procedure Assign(Source: TPersistent); override;
    procedure BeginUpdate; virtual;
    procedure Clear;
    procedure EndUpdate; virtual;
    procedure Delete(Index: Integer);
    function GetEnumerator: TCollectionEnumerator;
    function GetNamePath: string; override;
    function Insert(Index: Integer): TCollectionItem;
    function FindItemID(ID: Integer): TCollectionItem;
    procedure Exchange(const Index1, Index2: Integer);
    procedure Move(const Index1, Index2: Integer);
    procedure Sort(const Compare: TCollectionSortCompare);
    property Count: Integer read GetCount;
    property ItemClass: TCollectionItemClass read FItemClass;
    property Items[Index: Integer]: TCollectionItem read GetItem write SetItem;
  end;

  TOwnedCollection = class(TCollection)
  private
    FOwner: TPersistent;
  protected
    function GetOwner: TPersistent; override;
  public
    constructor Create(AOwner: TPersistent; AItemClass: TCollectionItemClass);
  end;

  TIdentMapEntry = record
    Value: Integer;
    Name: string;
  end;

{ the class registry }
procedure RegisterClass(AClass: TPersistentClass);
procedure RegisterClasses(const AClasses: array of TPersistentClass);
procedure RegisterClassAlias(AClass: TPersistentClass; const Alias: string);
procedure UnRegisterClass(AClass: TPersistentClass);
function GetClass(const AClassName: string): TPersistentClass;
function FindClass(const AClassName: string): TPersistentClass;

function IdentToInt(const Ident: string; out Int: LongInt; const Map: array of TIdentMapEntry): Boolean;
function IntToIdent(Int: LongInt; var Ident: string; const Map: array of TIdentMapEntry): Boolean;
function LineStart(Buffer, BufPos: PChar): PChar;
function Rect(ALeft, ATop, ARight, ABottom: Integer): TRect;
function Bounds(ALeft, ATop, AWidth, AHeight: Integer): TRect;
function Point(AX, AY: Integer): TPoint;
function SmallPoint(AX, AY: SmallInt): TSmallPoint;
function PointsEqual(const P1, P2: TPoint): Boolean; overload;
function PointsEqual(const P1, P2: TSmallPoint): Boolean; overload;
function InvalidPoint(X, Y: Integer): Boolean; overload;
function InvalidPoint(const At: TPoint): Boolean; overload;
function InvalidPoint(const At: TSmallPoint): Boolean; overload;
procedure BinToHex(BinValue, HexValue: PChar; BinBufSize: Integer);
{ the number of bytes it read }
function HexToBin(HexValue, BinValue: PChar; BinBufSize: Integer): Integer;
function ExtractStrings(Separators, WhiteSpace: TSysCharSet; Content: PChar; Strings: TStrings; AddEmptyStrings: Boolean = False): Integer;

implementation

function Rect(ALeft, ATop, ARight, ABottom: Integer): TRect;
begin
  Result := Types.Rect(ALeft, ATop, ARight, ABottom);
end;

function Bounds(ALeft, ATop, AWidth, AHeight: Integer): TRect;
begin
  Result := Types.Bounds(ALeft, ATop, AWidth, AHeight);
end;

function Point(AX, AY: Integer): TPoint;
begin
  Result.X := AX;
  Result.Y := AY;
end;

function SmallPoint(AX, AY: SmallInt): TSmallPoint;
begin
  Result.X := AX;
  Result.Y := AY;
end;

function PointsEqual(const P1, P2: TPoint): Boolean;
begin
  Result := (P1.X = P2.X) and (P1.Y = P2.Y);
end;

function PointsEqual(const P1, P2: TSmallPoint): Boolean;
begin
  Result := (P1.X = P2.X) and (P1.Y = P2.Y);
end;

{ (-1, -1) is no point }
function InvalidPoint(X, Y: Integer): Boolean;
begin
  Result := (X = -1) and (Y = -1);
end;

function InvalidPoint(const At: TPoint): Boolean;
begin
  Result := (At.X = -1) and (At.Y = -1);
end;

function InvalidPoint(const At: TSmallPoint): Boolean;
begin
  Result := (At.X = -1) and (At.Y = -1);
end;

{ These errors are not made by CreateFmt: that kept Format, 20 KB with the float
  printing, in every program with a list. }
procedure ListIndexError(Index: Integer);
begin
  raise EListError.Create('List index (' + IntToStr(Index) + ') out of bounds');
end;

procedure LinesIndexError(i: Integer);
begin
  raise EStringListError.Create('List index (' + IntToStr(i) + ') out of bounds');
end;

{ ============================ TStream ============================ }

function TStream.GetPosition: Int64;
begin
  Result := Seek(0, soCurrent);
end;

procedure TStream.SetPosition(const Pos: Int64);
begin
  Seek(Pos, soBeginning);
end;

procedure TStream.SetSize64(const NewSize: Int64);
begin
  SetSize(NewSize);
end;

procedure TStream.SetSize(NewSize: Longint);
begin
  { base: not resizable; nothing happens, as in FPC }
end;

procedure TStream.SetSize(const NewSize: Int64);
begin
  if (NewSize < Low(Longint)) or (NewSize > High(Longint)) then
    raise ERangeError.Create('Range check error');
  SetSize(Longint(NewSize));
end;

function TStream.Seek(Offset: Longint; Origin: Word): Longint;
begin
  if FSeeking then raise EStreamError.Create(ClassName + '.Seek is not implemented');
  FSeeking := True;
  try
    Result := Longint(Seek(Int64(Offset), TSeekOrigin(Origin)));
  finally
    FSeeking := False;
  end;
end;

function TStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
var old, org: Longint;
begin
  if FSeeking then raise EStreamError.Create(ClassName + '.Seek is not implemented');
  FSeeking := True;
  try
    old := Longint(Offset);
    org := Ord(Origin);
    Result := Seek(old, Word(org));
  finally
    FSeeking := False;
  end;
end;

procedure TMemoryStream.SetSize(NewSize: Longint);
begin
  SetSize(Int64(NewSize));
end;

function TStream.GetSize: Int64;
var p: Int64;
begin
  p := Seek(0, soCurrent);
  Result := Seek(0, soEnd);
  Seek(p, soBeginning);
end;

procedure TStream.ReadNotImplemented;
begin
  raise EStreamError.Create('Reading from ' + ClassName + ' is not supported');
end;

procedure TStream.WriteNotImplemented;
begin
  raise EStreamError.Create('Writing to ' + ClassName + ' is not supported');
end;

procedure TStream.InvalidSeek;
begin
  raise EStreamError.Create('Invalid stream operation ' + ClassName + '.Seek');
end;

procedure TStream.Discard(const Count: Int64);
var left: Int64; n: Longint; buf: array[0..511] of Byte;
begin
  left := Count;
  while left > 0 do
  begin
    n := SizeOf(buf);
    if left < n then n := left;
    ReadBuffer(buf, n);
    left := left - n;
  end;
end;

procedure TStream.FakeSeekForward(Offset: Int64; const Origin: TSeekOrigin; const Pos: Int64);
begin
  if Origin = soBeginning then Offset := Offset - Pos;
  if (Offset < 0) or (Origin = soEnd) then InvalidSeek;
  if Offset > 0 then Discard(Offset);
end;

procedure TStream.ReadBuffer(var Buffer; Count: Longint);
begin
  if Read(Buffer, Count) < Count then raise EReadError.Create('Stream read error');
end;

procedure TStream.WriteBuffer(const Buffer; Count: Longint);
begin
  if Write(Buffer, Count) < Count then raise EWriteError.Create('Stream write error');
end;

function TStream.ReadByte: Byte;
var v: Byte;
begin
  ReadBuffer(v, 1);
  Result := v;
end;

function TStream.ReadWord: Word;
var v: Word;
begin
  ReadBuffer(v, 2);
  Result := v;
end;

function TStream.ReadDWord: Cardinal;
var v: Cardinal;
begin
  ReadBuffer(v, 4);
  Result := v;
end;

function TStream.ReadQWord: QWord;
var v: QWord;
begin
  ReadBuffer(v, 8);
  Result := v;
end;

{ the length as 4 bytes, then the characters }
function TStream.ReadAnsiString: string;
var n: Longint;
begin
  ReadBuffer(n, 4);
  if n < 0 then raise EReadError.Create('Stream read error');
  SetLength(Result, n);
  if n > 0 then ReadBuffer(Result[1], n);
end;

procedure TStream.WriteByte(b: Byte);
begin
  WriteBuffer(b, 1);
end;

procedure TStream.WriteWord(w: Word);
begin
  WriteBuffer(w, 2);
end;

procedure TStream.WriteDWord(d: Cardinal);
begin
  WriteBuffer(d, 4);
end;

procedure TStream.WriteQWord(q: QWord);
begin
  WriteBuffer(q, 8);
end;

procedure TStream.WriteAnsiString(const S: string);
var n: Longint;
begin
  n := Length(S);
  WriteBuffer(n, 4);
  if n > 0 then WriteBuffer(S[1], n);
end;

function TStream.CopyFrom(Source: TStream; Count: Int64): Int64;
var buf: array[0..4095] of Byte; chunk, got: Longint;
begin
  Result := 0;
  if Count = 0 then
  begin
    Source.Position := 0;
    Count := Source.Size;
  end;
  while Count > 0 do
  begin
    if Count > 4096 then chunk := 4096 else chunk := Longint(Count);
    got := Source.Read(buf[0], chunk);
    if got <= 0 then Break;
    Write(buf[0], got);
    Result := Result + got;
    Count := Count - got;
  end;
end;

{ ============================ TStringStream =========================== }

constructor TStringStream.Create;
begin
  { an empty stream, ready to be written into }
end;

constructor TStringStream.Create(const AString: string);
begin
  if Length(AString) > 0 then
    Self.Write(AString[1], Length(AString));
  Position := 0;      { FPC: a string-constructed stream starts at the beginning }
end;

constructor TStringStream.Create(const AString: string; ACodePage: Integer);
begin
  if Length(AString) > 0 then
    Self.Write(AString[1], Length(AString));
  Position := 0;
end;

function TStringStream.GetDataString: string;
var
  n: Longint;
  savedPos: Int64;
begin
  Result := '';
  n := Longint(Size);
  if n <= 0 then Exit;
  SetLength(Result, n);
  savedPos := Position;         { reading DataString must not move Position }
  Position := 0;
  Self.Read(Result[1], n);      { Self-qualified: bare `Read` is the console intrinsic }
  Position := savedPos;
end;

procedure TStringStream.WriteString(const AString: string);
begin
  if Length(AString) > 0 then
    Self.Write(AString[1], Length(AString));
end;

function TStringStream.ReadString(Count: Longint): string;
var got: Longint;
begin
  Result := '';
  if Count <= 0 then Exit;
  SetLength(Result, Count);
  got := Self.Read(Result[1], Count);
  if got < Count then SetLength(Result, got);
end;

{ ============================ TMemoryStream ============================ }

procedure TCustomMemoryStream.SetPointer(Ptr: Pointer; ASize: PtrInt);
begin
  FMemory := Ptr;
  FSize := ASize;
end;

function TCustomMemoryStream.GetSize: Int64;
begin
  Result := FSize;
end;

function TCustomMemoryStream.GetPosition: Int64;
begin
  Result := FPosition;
end;

function TCustomMemoryStream.Read(var Buffer; Count: Longint): Longint;
var avail: Int64; src: PByte;
begin
  avail := FSize - FPosition;
  if avail <= 0 then begin Result := 0; Exit; end;
  if Count > avail then Count := Longint(avail);
  if Count > 0 then
  begin
    src := PByte(FMemory);
    Inc(src, FPosition);
    Move(src^, Buffer, Count);
    FPosition := FPosition + Count;
  end;
  Result := Count;
end;

function TCustomMemoryStream.Write(const Buffer; Count: Longint): Longint;
begin
  Result := 0;
end;

function TCustomMemoryStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
begin
  case Origin of
    soBeginning: FPosition := Offset;
    soCurrent:   FPosition := FPosition + Offset;
    soEnd:       FPosition := FSize + Offset;
  end;
  if FPosition < 0 then FPosition := 0;
  Result := FPosition;
end;

procedure TCustomMemoryStream.SaveToStream(Stream: TStream);
var src: PByte;
begin
  src := PByte(FMemory);
  if FSize > 0 then Stream.WriteBuffer(src^, Longint(FSize));
end;

procedure TCustomMemoryStream.SaveToFile(const FileName: string);
var f: TFileStream;
begin
  f := TFileStream.Create(FileName, fmCreate);
  try
    SaveToStream(f);
  finally
    f.Free;
  end;
end;

{ What a stream of capacity Cap takes when it needs n bytes: twice as much
  while small, a quarter more later, in steps of 64. }
function StreamCapacityFor(n, Cap: PtrInt): PtrInt;
var g: PtrInt;
begin
  if n <= 0 then begin Result := 0; Exit; end;
  if Cap < 65536 then g := Cap * 2 else g := Cap + Cap div 4;
  if (n > Cap) and (n < g) then n := g;
  Result := (n + 63) and not PtrInt(63);
end;

function TMemoryStream.Realloc(var NewCapacity: PtrInt): Pointer;
var p: PByte;
begin
  NewCapacity := StreamCapacityFor(NewCapacity, FCapacity);
  Result := FMemory;
  if NewCapacity = FCapacity then Exit;
  if NewCapacity = 0 then
  begin
    FreeMem(FMemory);
    Result := nil;
    Exit;
  end;
  ReallocMem(Result, NewCapacity);
  if Result = nil then raise EStreamError.Create('Out of memory while expanding memory stream');
  if NewCapacity > FCapacity then
  begin
    p := PByte(Result);
    Inc(p, FCapacity);
    FillChar(p^, NewCapacity - FCapacity, 0);
  end;
end;

procedure TMemoryStream.SetCapacity(NewCapacity: PtrInt);
var n: PtrInt;
begin
  n := NewCapacity;
  FMemory := Realloc(n);
  FCapacity := n;
end;

destructor TMemoryStream.Destroy;
begin
  Clear;
  inherited Destroy;
end;

procedure TMemoryStream.Clear;
begin
  FSize := 0;
  FPosition := 0;
  SetCapacity(0);
end;

procedure TMemoryStream.SetSize(const NewSize: Int64);
begin
  SetCapacity(PtrInt(NewSize));
  FSize := NewSize;
  if FPosition > FSize then FPosition := FSize;
end;

function TMemoryStream.Write(const Buffer; Count: Longint): Longint;
var dst: PByte; last: Int64;
begin
  if Count <= 0 then begin Result := 0; Exit; end;
  last := FPosition + Count;
  if last > FCapacity then SetCapacity(PtrInt(last));
  dst := PByte(FMemory);
  Inc(dst, FPosition);
  Move(Buffer, dst^, Count);
  FPosition := last;
  if last > FSize then FSize := last;
  Result := Count;
end;

procedure TMemoryStream.LoadFromStream(Stream: TStream);
var n: Int64; dst: PByte;
begin
  Stream.Position := 0;
  n := Stream.Size;
  SetSize(n);
  dst := PByte(FMemory);
  if n > 0 then Stream.ReadBuffer(dst^, Longint(n));
end;

procedure TMemoryStream.LoadFromFile(const FileName: string);
var f: TFileStream;
begin
  f := TFileStream.Create(FileName, fmOpenRead);
  try
    LoadFromStream(f);
  finally
    f.Free;
  end;
end;

constructor TBytesStream.Create(const ABytes: TBytes);
begin
  inherited Create;
  FBytes := ABytes;
  SetPointer(Pointer(FBytes), Length(FBytes));
  FCapacity := Length(FBytes);
end;

function TBytesStream.Realloc(var NewCapacity: PtrInt): Pointer;
begin
  NewCapacity := StreamCapacityFor(NewCapacity, FCapacity);
  if NewCapacity <> FCapacity then SetLength(FBytes, NewCapacity);
  Result := Pointer(FBytes);
end;

constructor TOwnerStream.Create(ASource: TStream);
begin
  inherited Create;
  FSource := ASource;
end;

destructor TOwnerStream.Destroy;
begin
  if FOwner then FSource.Free;
  inherited Destroy;
end;

constructor THandleStream.Create(AHandle: Integer);
begin
  inherited Create;
  FHandle := AHandle;
end;

procedure THandleStream.SetSize(NewSize: Longint);
begin
  SetSize(Int64(NewSize));
end;

procedure THandleStream.SetSize(const NewSize: Int64);
begin
  FileTruncate(FHandle, NewSize);
  Position := NewSize;          { as FPC leaves it }
end;

constructor TFileStream.Create(const AFileName: string; Mode: Word);
begin
  Create(AFileName, Mode, 438);   { 0666 }
end;

constructor TFileStream.Create(const AFileName: string; Mode: Word; Rights: Cardinal);
var flags: Integer;
begin
  FFileName := AFileName;
  if (Mode and fmCreate) = fmCreate then
    flags := PAL_OPEN_RDWR or PAL_OPEN_CREATE or PAL_OPEN_TRUNC
  else
    case Mode and 3 of
      fmOpenWrite:     flags := PAL_OPEN_WRITE;
      fmOpenReadWrite: flags := PAL_OPEN_RDWR;
    else
      flags := PAL_OPEN_READ;
    end;
  inherited Create(PalOpen(PChar(AFileName), flags, Rights));
  if FHandle < 0 then
    if (Mode and fmCreate) = fmCreate then
      raise EFCreateError.Create('Unable to create file "' + AFileName + '": ' + SysErrorMessage(-FHandle))
    else
      raise EFOpenError.Create('Unable to open file "' + AFileName + '": ' + SysErrorMessage(-FHandle));
end;

destructor TFileStream.Destroy;
begin
  if FHandle >= 0 then PalClose(FHandle);
  FHandle := -1;
  inherited Destroy;
end;

function THandleStream.Read(var Buffer; Count: Longint): Longint;
begin
  Result := Longint(PalRead(FHandle, @Buffer, Count));
  if Result < 0 then Result := 0;
end;

function THandleStream.Write(const Buffer; Count: Longint): Longint;
begin
  Result := Longint(PalWrite(FHandle, @Buffer, Count));
  if Result < 0 then Result := 0;
end;

function THandleStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
var whence: Integer;
begin
  case Origin of
    soCurrent: whence := PAL_SEEK_CUR;
    soEnd:     whence := PAL_SEEK_END;
  else
    whence := PAL_SEEK_SET;
  end;
  Result := PalSeek(FHandle, Offset, whence);
end;

function THandleStream.GetSize: Int64;
var cur: Int64;
begin
  cur := PalSeek(FHandle, 0, PAL_SEEK_CUR);
  Result := PalSeek(FHandle, 0, PAL_SEEK_END);
  PalSeek(FHandle, cur, PAL_SEEK_SET);
end;

function THandleStream.GetPosition: Int64;
begin
  Result := PalSeek(FHandle, 0, PAL_SEEK_CUR);
end;

procedure THandleStream.SetPosition(const Pos: Int64);
begin
  PalSeek(FHandle, Pos, PAL_SEEK_SET);
end;

{ ============================ TList ============================ }

{ ---- TListEnumerator / TFPListEnumerator ---- }

constructor TListEnumerator.Create(AList: TList);
begin
  inherited Create;
  FList := AList;
  FPosition := -1;
end;

function TListEnumerator.GetCurrent: Pointer;
begin
  Result := FList[FPosition];
end;

function TListEnumerator.MoveNext: Boolean;
begin
  Inc(FPosition);
  Result := FPosition < FList.Count;
end;

constructor TFPListEnumerator.Create(AList: TFPList);
begin
  inherited Create;
  FList := AList;
  FPosition := -1;
end;

function TFPListEnumerator.GetCurrent: Pointer;
begin
  Result := FList[FPosition];
end;

function TFPListEnumerator.MoveNext: Boolean;
begin
  Inc(FPosition);
  Result := FPosition < FList.Count;
end;

function TList.GetEnumerator: TListEnumerator;
begin
  Result := TListEnumerator.Create(Self);
end;

function TFPList.GetEnumerator: TFPListEnumerator;
begin
  Result := TFPListEnumerator.Create(Self);
end;

function TList.GetList: PPointerList;
begin
  Result := PPointerList(FItems);
end;

function TList.Get(Index: Integer): Pointer;
begin
  if (Index < 0) or (Index >= FCount) then ListIndexError(Index);
  Result := FItems[Index];
end;

procedure TList.Put(Index: Integer; Item: Pointer);
var old: Pointer;
begin
  if (Index < 0) or (Index >= FCount) then ListIndexError(Index);
  old := FItems[Index];
  if old = Item then Exit;
  FItems[Index] := Item;
  if old <> nil then Notify(old, lnDeleted);
  if Item <> nil then Notify(Item, lnAdded);
end;

procedure TList.Notify(Ptr: Pointer; Action: TListNotification);
begin
  { base: no-op; descendants (e.g. an owning list) override to free/track }
end;

function TList.Add(Item: Pointer): Integer;
begin
  if FCount >= Length(FItems) then
  begin
    if Length(FItems) = 0 then SetLength(FItems, 8)
    else SetLength(FItems, Length(FItems) * 2);
  end;
  FItems[FCount] := Item;
  Result := FCount;
  FCount := FCount + 1;
  if Item <> nil then Notify(Item, lnAdded);
end;

destructor TList.Destroy;
begin
  Clear;
  inherited Destroy;
end;

procedure TList.AddList(AList: TList);
var i: Integer;
begin
  for i := 0 to AList.Count - 1 do Add(AList[i]);
end;

function TList.Expand: TList;
begin
  if FCount >= Length(FItems) then
    if FCount = 0 then SetLength(FItems, 4) else SetLength(FItems, FCount * 2);
  Result := Self;
end;

procedure TList.Clear;
begin
  { from the end, as fpc; a Notify may take items out itself }
  while FCount > 0 do Self.Delete(FCount - 1);
  SetLength(FItems, 0);
  FCount := 0;
end;

procedure TList.Delete(Index: Integer);
var old: Pointer;
begin
  if (Index < 0) or (Index >= FCount) then ListIndexError(Index);
  old := FItems[Index];
  FCount := FCount - 1;
  System.Move(FItems[Index + 1], FItems[Index], (FCount - Index) * SizeOf(Pointer));
  if old <> nil then Notify(old, lnDeleted);
end;

procedure TList.SetCount(NewCount: Integer);
{ FPC's TList.SetCount shrinks through Delete and grows through the backing
  list, and the two halves are NOT symmetric — that asymmetry is the whole
  behaviour, so it is spelled out here rather than collapsed into one resize.

  SHRINKING NOTIFIES. Every removed element goes through Delete, so an owning
  descendant's Notify(lnDeleted) fires exactly as it would for the same number
  of Delete calls. A plain SetLength would silently drop the elements and leave
  such a list leaking, and nothing in an output assertion could see it.

  GROWING ZEROES. New slots read nil, not whatever the capacity happened to
  hold. `SetLength` on a dynamic array of Pointer already guarantees that, which
  is why there is no FillChar here — but the guarantee is the contract, not an
  accident of the implementation, so do not swap this for a raw capacity bump.
  Growing does NOT notify: FPC adds no elements, it exposes empty slots.

  Deleting from the END each time keeps Delete's element shuffle at zero work,
  so the shrink is linear rather than quadratic. }
var i: Integer;
begin
  if NewCount < 0 then Exit;
  if NewCount < FCount then
  begin
    for i := FCount - 1 downto NewCount do Delete(i);
    Exit;
  end;
  if NewCount > FCount then
  begin
    if NewCount > Length(FItems) then SetLength(FItems, NewCount);
    for i := FCount to NewCount - 1 do FItems[i] := nil;
    FCount := NewCount;
  end;
end;

procedure TList.Insert(Index: Integer; Item: Pointer);
var i: Integer;
begin
  if (Index < 0) or (Index > FCount) then ListIndexError(Index);
  { grow by one WITHOUT going through Add (which would fire Notify(nil, lnAdded)) }
  if FCount >= Length(FItems) then
  begin
    if Length(FItems) = 0 then SetLength(FItems, 8)
    else SetLength(FItems, Length(FItems) * 2);
  end;
  FCount := FCount + 1;
  for i := FCount - 1 downto Index + 1 do FItems[i] := FItems[i - 1];
  FItems[Index] := Item;
  if Item <> nil then Notify(Item, lnAdded);
end;

function TList.IndexOf(Item: Pointer): Integer;
var i: Integer;
begin
  for i := 0 to FCount - 1 do
    if FItems[i] = Item then begin Result := i; Exit; end;
  Result := -1;
end;

function TList.Remove(Item: Pointer): Integer;
begin
  Result := IndexOf(Item);
  if Result >= 0 then Self.Delete(Result);   { Self. — Delete is also a builtin }
end;

function TList.First: Pointer;
begin
  if FCount > 0 then Result := FItems[0] else Result := nil;
end;

function TList.Last: Pointer;
begin
  if FCount > 0 then Result := FItems[FCount - 1] else Result := nil;
end;

procedure TList.Exchange(Index1, Index2: Integer);
var t: Pointer;
begin
  if (Index1 < 0) or (Index1 >= FCount) then ListIndexError(Index1);
  if (Index2 < 0) or (Index2 >= FCount) then ListIndexError(Index2);
  t := FItems[Index1];
  FItems[Index1] := FItems[Index2];
  FItems[Index2] := t;
end;

procedure TList.Move(CurIndex, NewIndex: Integer);
var t: Pointer; i: Integer;
begin
  if (CurIndex < 0) or (CurIndex >= FCount) then ListIndexError(CurIndex);
  if (NewIndex < 0) or (NewIndex >= FCount) then ListIndexError(NewIndex);
  t := FItems[CurIndex];
  if CurIndex < NewIndex then
    for i := CurIndex to NewIndex - 1 do FItems[i] := FItems[i + 1]
  else
    for i := CurIndex downto NewIndex + 1 do FItems[i] := FItems[i - 1];
  FItems[NewIndex] := t;
end;

function TList.Extract(Item: Pointer): Pointer;
var i, k: Integer;
begin
  Result := nil;
  i := IndexOf(Item);
  if i < 0 then Exit;
  Result := Item;
  for k := i to FCount - 2 do FItems[k] := FItems[k + 1];
  FCount := FCount - 1;
  if Item <> nil then Notify(Item, lnExtracted);
end;

procedure TList.Pack;
var i, k: Integer;
begin
  k := 0;
  for i := 0 to FCount - 1 do
    if FItems[i] <> nil then
    begin
      FItems[k] := FItems[i];
      k := k + 1;
    end;
  FCount := k;
end;

procedure TList.Sort(Compare: TListSortCompare);
{ A quicksort around the middle item, as in Delphi and fpc: items that compare
  equal come out in the same order there and here. The smaller part recurses,
  so the depth stays logarithmic.
  bug-p-tlist-sort-orders-equal-items-unlike-delphi }

  procedure Part(lo, hi: Integer);
  var i, j: Integer; mid, t: Pointer;
  begin
    while lo < hi do
    begin
      i := lo;
      j := hi;
      mid := FItems[(lo + hi) div 2];
      repeat
        while Compare(mid, FItems[i]) > 0 do Inc(i);
        while Compare(mid, FItems[j]) < 0 do Dec(j);
        if i <= j then
        begin
          t := FItems[i]; FItems[i] := FItems[j]; FItems[j] := t;
          Inc(i);
          Dec(j);
        end;
      until i > j;
      if j - lo < hi - i then
      begin
        Part(lo, j);
        lo := i;
      end
      else
      begin
        Part(i, hi);
        hi := j;
      end;
    end;
  end;

begin
  Part(0, FCount - 1);
end;

function TList.GetCapacity: Integer;
begin
  Result := Length(FItems);
end;

procedure TList.SetCapacity(NewCapacity: Integer);
begin
  if NewCapacity < FCount then raise EListError.Create('List capacity (' + IntToStr(NewCapacity) + ') exceeded.');
  SetLength(FItems, NewCapacity);
end;

procedure TList.Assign(ListA: TList; AOperator: TListAssignOp; ListB: TList);

  { keep the items of Self that are (or are not) in o }
  procedure Keep(o: TList; inside: Boolean);
  var i: Integer;
  begin
    for i := FCount - 1 downto 0 do
      if (o.IndexOf(FItems[i]) >= 0) <> inside then Self.Delete(i);
  end;

  { add the items of a that are not in o }
  procedure AddNew(a, o: TList);
  var i: Integer;
  begin
    for i := 0 to a.Count - 1 do
      if o.IndexOf(a[i]) < 0 then Add(a[i]);
  end;

var
  old: TList;
begin
  { assigning nil or the list itself: left alone (fpc crashes, or empties it) }
  if ListA = nil then Exit;
  if (ListB = nil) and (AOperator = laCopy) then
  begin
    if ListA = Self then Exit;
    Clear;
    AddList(ListA);
    Exit;
  end;
  if ListB <> nil then
  begin
    if AOperator = laCopy then
    begin
      Assign(ListB);
      Exit;
    end;
    if (ListB = Self) or (ListA = Self) then
    begin
      old := TList.Create;
      old.AddList(Self);
      if ListA = Self then ListA := old;
      if ListB = Self then ListB := old;
      Assign(ListA, AOperator, ListB);
      old.Free;
      Exit;
    end;
    Assign(ListA);
    ListA := ListB;
  end;
  case AOperator of
    laAnd: Keep(ListA, True);
    laOr: AddNew(ListA, Self);
    laSrcUnique: Keep(ListA, False);
    laXor, laDestUnique:
      begin
        old := TList.Create;
        old.AddList(Self);
        if AOperator = laXor then Keep(ListA, False) else Clear;
        AddNew(ListA, old);
        old.Free;
      end;
  end;
end;

procedure TFPList.ForEachCall(proc2call: TListCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FCount - 1 do
    if FItems[i] <> nil then proc2call(FItems[i], arg);
end;

procedure TFPList.ForEachCall(proc2call: TListStaticCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FCount - 1 do
    if FItems[i] <> nil then proc2call(FItems[i], arg);
end;

{ ============================ TPersistent ============================ }

procedure TPersistent.AssignTo(Dest: TPersistent);
begin
  raise EConvertError.Create('Cannot assign a ' + ClassName + ' to a ' + Dest.ClassName + '.');
end;

function TPersistent.GetOwner: TPersistent;
begin
  Result := nil;
end;

procedure TPersistent.Assign(Source: TPersistent);
begin
  if Source <> nil then Source.AssignTo(Self)
  else raise EConvertError.Create('Cannot assign a Nil to a ' + ClassName + '.');
end;

function TPersistent.GetNamePath: string;
var o: TPersistent;
begin
  Result := ClassName;
  o := GetOwner;
  if (o <> nil) and (o.GetNamePath <> '') then Result := o.GetNamePath + '.' + Result;
end;

{ ============================ TComponent ============================ }

procedure TComponent.Loaded;
begin
end;

procedure TComponent.Updating;
begin
end;

procedure TComponent.Updated;
begin
end;

constructor TComponent.Create(AOwner: TComponent);
begin
  FOwner := nil;
  FComponentCount := 0;
  FName := '';
  FTag := 0;
  if AOwner <> nil then AOwner.InsertComponent(Self);
end;

destructor TComponent.Destroy;
var i: Integer;
begin
  Destroying;
  for i := High(FNotify) downto 0 do
    if i <= High(FNotify) then
    begin
      FNotify[i].DropNotify(Self);
      FNotify[i].Notification(Self, opRemove);
    end;
  FNotify := nil;
  DestroyComponents;
  if FOwner <> nil then FOwner.RemoveComponent(Self);
  inherited Destroy;
end;

procedure TComponent.DestroyComponents;
var c: TComponent;
begin
  while FComponentCount > 0 do
  begin
    { out of the list first: a dying owner is not told }
    c := FComponents[FComponentCount - 1];
    Dec(FComponentCount);
    c.FOwner := nil;
    c.Free;
  end;
end;

procedure TComponent.Destroying;
var i: Integer;
begin
  if csDestroying in FState then Exit;
  Include(FState, csDestroying);
  for i := 0 to FComponentCount - 1 do FComponents[i].Destroying;
end;

procedure TComponent.DropNotify(c: TComponent);
var i, n: Integer;
begin
  n := 0;
  for i := 0 to High(FNotify) do
    if FNotify[i] <> c then
    begin
      FNotify[n] := FNotify[i];
      Inc(n);
    end;
  SetLength(FNotify, n);
end;

procedure TComponent.FreeNotification(AComponent: TComponent);
var i: Integer;
begin
  { an owner hears of its components anyway }
  if (AComponent = nil) or (AComponent = FOwner) then Exit;
  for i := 0 to High(FNotify) do if FNotify[i] = AComponent then Exit;
  SetLength(FNotify, Length(FNotify) + 1);
  FNotify[High(FNotify)] := AComponent;
  AComponent.FreeNotification(Self);
end;

procedure TComponent.RemoveFreeNotification(AComponent: TComponent);
begin
  if AComponent = nil then Exit;
  DropNotify(AComponent);
  AComponent.DropNotify(Self);
end;

function TComponent.GetOwner: TPersistent;
begin
  Result := FOwner;
end;

function TComponent.GetNamePath: string;
begin
  Result := FName;
end;

function TComponent.GetParentComponent: TComponent;
begin
  Result := nil;
end;

function TComponent.HasParent: Boolean;
begin
  Result := False;
end;

function TComponent.GetComponentIndex: Integer;
begin
  Result := -1;
  if FOwner <> nil then
    for Result := 0 to FOwner.FComponentCount - 1 do
      if FOwner.FComponents[Result] = Self then Exit;
end;

procedure TComponent.SetComponentIndex(Value: Integer);
var cur, i: Integer;
begin
  cur := GetComponentIndex;
  if cur < 0 then Exit;
  if Value < 0 then Value := 0;
  if Value >= FOwner.FComponentCount then Value := FOwner.FComponentCount - 1;
  for i := cur to Value - 1 do FOwner.FComponents[i] := FOwner.FComponents[i + 1];
  for i := cur downto Value + 1 do FOwner.FComponents[i] := FOwner.FComponents[i - 1];
  FOwner.FComponents[Value] := Self;
end;

procedure TComponent.SetName(const NewName: string);
begin
  if FName = NewName then Exit;
  if (NewName <> '') and not IsValidIdent(NewName) then
    raise EComponentError.Create('"' + NewName + '" is not a valid component name');
  if FOwner <> nil then FOwner.ValidateRename(Self, FName, NewName)
  else ValidateRename(nil, FName, NewName);
  FName := NewName;
end;

procedure TComponent.ValidateRename(AComponent: TComponent; const CurName, NewName: string);
begin
  if (AComponent <> nil) and not SameText(CurName, NewName) and (FindComponent(NewName) <> nil) then
    raise EComponentError.Create('Duplicate name: A component named "' + NewName + '" already exists');
end;

{ ---- TComponentEnumerator ---- }

constructor TComponentEnumerator.Create(AComponent: TComponent);
begin
  inherited Create;
  FComponent := AComponent;
  FPosition := -1;
end;

function TComponentEnumerator.GetCurrent: TComponent;
begin
  Result := FComponent.Components[FPosition];
end;

function TComponentEnumerator.MoveNext: Boolean;
begin
  Inc(FPosition);
  Result := FPosition < FComponent.ComponentCount;
end;

function TComponent.GetEnumerator: TComponentEnumerator;
begin
  Result := TComponentEnumerator.Create(Self);
end;

function TComponent.GetComponent(Index: Integer): TComponent;
begin
  if (Index < 0) or (Index >= FComponentCount) then
    Result := nil
  else
    Result := FComponents[Index];
end;

procedure TComponent.Notification(AComponent: TComponent; Operation: TOperation);
var i: Integer;
begin
  if Operation = opRemove then RemoveFreeNotification(AComponent);
  i := FComponentCount - 1;
  while i >= 0 do
  begin
    FComponents[i].Notification(AComponent, Operation);
    Dec(i);
    if i >= FComponentCount then i := FComponentCount - 1;
  end;
end;

procedure TComponent.InsertComponent(AComponent: TComponent);
begin
  if AComponent = nil then Exit;
  ValidateRename(AComponent, '', AComponent.FName);
  AComponent.FOwner := Self;
  if FComponentCount >= Length(FComponents) then
  begin
    if Length(FComponents) = 0 then SetLength(FComponents, 8)
    else SetLength(FComponents, Length(FComponents) * 2);
  end;
  FComponents[FComponentCount] := AComponent;
  FComponentCount := FComponentCount + 1;
  Notification(AComponent, opInsert);
end;

procedure TComponent.RemoveComponent(AComponent: TComponent);
var i, j: Integer;
begin
  for i := 0 to FComponentCount - 1 do
    if FComponents[i] = AComponent then
    begin
      Notification(AComponent, opRemove);
      for j := i to FComponentCount - 2 do FComponents[j] := FComponents[j + 1];
      FComponentCount := FComponentCount - 1;
      AComponent.FOwner := nil;
      Exit;
    end;
end;

function TComponent.FindComponent(const AName: string): TComponent;
var i: Integer;
begin
  Result := nil;
  if AName = '' then Exit;
  for i := 0 to FComponentCount - 1 do
    if SameText(FComponents[i].FName, AName) then
    begin
      Result := FComponents[i];
      Exit;
    end;
end;

{ ============================ TStrings ============================ }

function TStrings.Add(const S: string): Integer;
begin
  Result := GetCount;
  Self.Insert(Result, S);                    { Self. — Insert is also a builtin }
end;

function TStrings.AddObject(const S: string; AObject: TObject): Integer;
begin
  Result := Add(S);
  PutObject(Result, AObject);
end;

{ Through CompareStrings, not `=`: with a plain `=` this ignored TStringList's
  CaseSensitive entirely and answered -1 for a string that was present under a
  different case — where FPC, whose default is case-insensitive, finds it. }
function TStrings.IndexOf(const S: string): Integer;
var i: Integer;
begin
  for i := 0 to GetCount - 1 do
    if CompareStrings(Get(i), S) = 0 then begin Result := i; Exit; end;
  Result := -1;
end;

{ TStrings' own comparison: case-insensitive, FPC's default. TStringList
  overrides this to follow CaseSensitive. }
function TStrings.CompareStrings(const S1, S2: string): Integer;
begin
  Result := DoCompareText(S1, S2);
end;

function TStrings.DoCompareText(const S1, S2: string): PtrInt;
begin
  Result := AnsiCompareText(S1, S2);
end;

{ The separator is the PLATFORM one (LineEnding: LF here, and a
  compiler-known constant so it follows the target), not a hardcoded CRLF.
  FPC's TStrings.GetTextStr does the same, so a two-line list is 4 bytes on
  Linux, not 6 — and SaveToFile through here was writing DOS line endings into
  files on a Unix host. SetText below already accepts either form, which is why
  the round-trip hid this. }
{ ---- TStringsEnumerator ---- }

constructor TStringsEnumerator.Create(AStrings: TStrings);
begin
  inherited Create;
  FStrings := AStrings;
  { -1 so the first MoveNext lands on 0. FPC's is identical; the enumerator is
    positioned BEFORE the first element, which is what lets a caller drive
    MoveNext/Current by hand exactly as the loop does. }
  FPosition := -1;
end;

function TStringsEnumerator.GetCurrent: string;
begin
  Result := FStrings[FPosition];
end;

function TStringsEnumerator.MoveNext: Boolean;
begin
  Inc(FPosition);
  Result := FPosition < FStrings.Count;
end;

function TStrings.GetEnumerator: TStringsEnumerator;
begin
  Result := TStringsEnumerator.Create(Self);
end;

function TStrings.GetText: string;
begin
  Result := GetTextStr;
end;

procedure TStrings.SetText(const Value: string);
begin
  SetTextStr(Value);
end;

function TStrings.GetTextStr: string;
var i, n: Integer; at, total: SizeInt; brk, r: string;

  procedure Put(const t: string);
  begin
    if Length(t) > 0 then System.Move(t[1], r[at], Length(t));
    at := at + Length(t);
  end;

begin
  brk := GetLineBreak;
  n := GetCount;
  total := 0;
  for i := 0 to n - 1 do total := total + Length(Get(i)) + Length(brk);
  if FNoLastBreak and (n > 0) then total := total - Length(brk);
  r := '';
  SetLength(r, total);
  at := 1;
  for i := 0 to n - 1 do
  begin
    Put(Get(i));
    if (i < n - 1) or not FNoLastBreak then Put(brk);
  end;
  Result := r;
end;

procedure TStrings.SetTextStr(const Value: string);
begin
  BeginUpdate;
  try
    Clear;
    AddText(Value);
  finally
    EndUpdate;
  end;
end;

{ a line ends at LF, CR or CR LF, or at LineBreak when that is set }
procedure TStrings.AddText(const S: string);
var i, start, n, w: Integer;
begin
  n := Length(S);
  start := 1;
  i := 1;
  BeginUpdate;
  try
    while i <= n do
    begin
      w := 0;
      if FLineBreak <> '' then
      begin
        if (S[i] = FLineBreak[1]) and (Copy(S, i, Length(FLineBreak)) = FLineBreak) then w := Length(FLineBreak);
      end
      else if S[i] = #10 then w := 1
      else if S[i] = #13 then
      begin
        w := 1;
        if (i < n) and (S[i + 1] = #10) then w := 2;
      end;
      if w = 0 then Inc(i)
      else begin
        Self.Add(Copy(S, start, i - start));
        i := i + w;
        start := i;
      end;
    end;
    if start <= n then Self.Add(Copy(S, start, n - start + 1));
  finally
    EndUpdate;
  end;
end;

constructor TStrings.Create;
begin
  NameValueSeparator := '=';
  Delimiter := ',';
  QuoteChar := '"';
  StrictDelimiter := False;
end;

{ The shared engine for both properties: CommaText is this with the delimiter,
  quote and strictness pinned, which is why they are parameters here rather than
  reads of the fields. }
function TStrings.BuildDelimited(delim, quote: Char; strict: Boolean): string;
var
  i, j: Integer;
  item, r: string;
  needQuote: Boolean;
  ch: Char;
begin
  r := '';
  { FPC's one special case: a single empty string must not render as '', or it
    would be indistinguishable from a list with no items at all. }
  if (GetCount = 1) and (Get(0) = '') then
  begin
    Result := quote + quote;
    Exit;
  end;
  for i := 0 to GetCount - 1 do
  begin
    if i > 0 then r := r + delim;
    item := Get(i);
    needQuote := AlwaysQuote;
    for j := 1 to Length(item) do
    begin
      ch := item[j];
      if (ch = delim) or (ch = quote) or ((not strict) and (ch <= ' ')) then
      begin
        needQuote := True;
        Break;
      end;
    end;
    if needQuote then
    begin
      r := r + quote;
      for j := 1 to Length(item) do
      begin
        ch := item[j];
        if ch = quote then r := r + quote;   { doubled, not escaped }
        r := r + ch;
      end;
      r := r + quote;
    end
    else
      r := r + item;
  end;
  Result := r;
end;

type
  TStringsClass = class of TStrings;

function TStrings.NewOfThisClass: TStrings;
begin
  Result := TStringsClass(ClassType).Create;
end;

procedure TStrings.ParseDelimited(const Value: string; delim, quote: Char;
                                  strict: Boolean);
begin
  BeginUpdate;
  try
    Clear;
    AddDelimited(Value, delim, quote, strict);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.AddDelimited(const Value: string; delim, quote: Char;
                                  strict: Boolean);
var
  i, n: Integer;
  item: string;
  ch: Char;
begin
  n := Length(Value);
  i := 1;
  { An empty (or, when non-strict, all-whitespace) input is a list of NO items,
    not a list of one empty item. }
  if not strict then
    while (i <= n) and (Value[i] <= ' ') do i := i + 1;
  if i > n then Exit;
  while i <= n do
  begin
    item := '';
    { The quote is special ONLY at the start of an item, and the closing quote
      ENDS the item — measured, both directions:
        `"a"b`  -> two items <a> <b>   (closing quote terminates, b starts anew)
        `a"b"`  -> one item <a"b">     (a quote mid-item is a literal character)
      Getting this from the description rather than from FPC produced <ab> for
      both, which round-trips fine and is wrong twice. }
    if Value[i] = quote then
    begin
      i := i + 1;
      while i <= n do
      begin
        if Value[i] = quote then
        begin
          if (i < n) and (Value[i + 1] = quote) then
          begin
            item := item + quote;            { doubled quote = one literal }
            i := i + 2;
          end
          else
          begin
            i := i + 1;                      { closing quote ends the item }
            Break;
          end;
        end
        else
        begin
          item := item + Value[i];
          i := i + 1;
        end;
      end;
    end
    else
      while i <= n do
      begin
        ch := Value[i];
        if ch = delim then Break;
        if (not strict) and (ch <= ' ') then Break;   { whitespace separates too }
        item := item + ch;
        i := i + 1;
      end;
    Add(item);
    { Consume the separator. Non-strict, a run of whitespace and at most one
      delimiter count as ONE separator, which is what makes `a, b` two items
      rather than three. }
    if not strict then
    begin
      while (i <= n) and (Value[i] <= ' ') do i := i + 1;
      if (i <= n) and (Value[i] = delim) then
      begin
        i := i + 1;
        while (i <= n) and (Value[i] <= ' ') do i := i + 1;
        if i > n then Add('');               { trailing delimiter = empty item }
      end;
    end
    else if i <= n then
    begin
      { behind a closing quote anything but the delimiter starts the next item }
      if Value[i] = delim then
      begin
        i := i + 1;
        if i > n then Add('');
      end;
    end;
  end;
end;

function TStrings.GetDelimitedText: string;
begin
  Result := BuildDelimited(Delimiter, QuoteChar, StrictDelimiter);
end;

procedure TStrings.SetDelimitedText(const Value: string);
begin
  ParseDelimited(Value, Delimiter, QuoteChar, StrictDelimiter);
end;

function TStrings.GetCommaText: string;
begin
  Result := BuildDelimited(',', '"', False);
end;

procedure TStrings.SetCommaText(const Value: string);
begin
  ParseDelimited(Value, ',', '"', StrictDelimiter);
end;

{ FPC's own rule, measured against an FPC build rather than assumed: the
  separator is looked for from position 1, and a line with NO separator has an
  empty Name — its whole text is then the Value. }
function TStrings.GetName(Index: Integer): string;
var s: string; p: Integer;
begin
  s := Get(Index);
  p := Pos(NameValueSeparator, s);
  if p = 0 then GetName := ''
  else GetName := Copy(s, 1, p - 1);
end;

function TStrings.GetValueFromIndex(Index: Integer): string;
var s: string;
begin
  { without a separator Pos gives 0: the whole line }
  s := Get(Index);
  GetValueFromIndex := Copy(s, Pos(NameValueSeparator, s) + 1, Length(s));
end;

{ Note the asymmetry with SetValue below, which is FPC's and not a slip:
  assigning an empty value THROUGH THE INDEX deletes the line, while assigning
  one through the NAME keeps `Name=` with an empty value. }
procedure TStrings.SetValueFromIndex(Index: Integer; const Value: string);
begin
  if Value = '' then Delete(Index)
  else Put(Index, GetName(Index) + NameValueSeparator + Value);
end;

function TStrings.IndexOfName(const Name: string): Integer;
var i, p: Integer; s: string;
begin
  IndexOfName := -1;
  for i := 0 to GetCount - 1 do
  begin
    s := Get(i);
    p := Pos(NameValueSeparator, s);
    if (p > 0) and (CompareStrings(Copy(s, 1, p - 1), Name) = 0) then
    begin
      IndexOfName := i;
      Exit;
    end;
  end;
end;

function TStrings.GetValue(const Name: string): string;
var i: Integer;
begin
  i := IndexOfName(Name);
  if i < 0 then GetValue := ''
  else GetValue := GetValueFromIndex(i);
end;

procedure TStrings.SetValue(const Name, Value: string);
var i: Integer;
begin
  i := IndexOfName(Name);
  if i < 0 then Add(Name + NameValueSeparator + Value)
  else Put(i, Name + NameValueSeparator + Value);
end;

procedure TStrings.Assign(Source: TPersistent);
var src: TStrings;
begin
  if (Source <> nil) and not (Source is TStrings) then begin inherited Assign(Source); Exit; end;
  BeginUpdate;
  try
    Clear;
    if Source = nil then Exit;
    src := TStrings(Source);
    NameValueSeparator := src.NameValueSeparator;
    Delimiter := src.Delimiter;
    QuoteChar := src.QuoteChar;
    StrictDelimiter := src.StrictDelimiter;
    FLineBreak := src.FLineBreak;
    AddStrings(src);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.AddStrings(Source: TStrings);
var i: Integer;
begin
  if Source = nil then Exit;
  BeginUpdate;
  try
    for i := 0 to Source.Count - 1 do
      AddObject(Source.Strings[i], Source.Objects[i]);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.AddStrings(Source: TStrings; ClearFirst: Boolean);
begin
  BeginUpdate;
  try
    if ClearFirst then Clear;
    AddStrings(Source);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.AddStrings(const Source: array of string);
var i: Integer;
begin
  BeginUpdate;
  try
    for i := 0 to High(Source) do Self.Add(Source[i]);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.AddStrings(const Source: array of string; ClearFirst: Boolean);
begin
  BeginUpdate;
  try
    if ClearFirst then Clear;
    AddStrings(Source);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.SetStrings(Source: TStrings);
begin
  AddStrings(Source, True);
end;

procedure TStrings.SetStrings(const Source: array of string);
begin
  AddStrings(Source, True);
end;

procedure TStrings.InsertObject(Index: Integer; const S: string; AObject: TObject);
begin
  Self.Insert(Index, S);
  PutObject(Index, AObject);
end;

procedure TStrings.AddCommaText(const S: string);
begin
  AddDelimited(S, ',', '"', False);
end;

procedure TStrings.AddDelimitedText(const S: string; ADelimiter: Char; AStrictDelimiter: Boolean);
begin
  AddDelimited(S, ADelimiter, QuoteChar, AStrictDelimiter);
end;

procedure TStrings.AddDelimitedText(const S: string);
begin
  AddDelimited(S, Delimiter, QuoteChar, StrictDelimiter);
end;

function TStrings.ExtractName(const S: string): string;
var p: Integer;
begin
  p := Pos(NameValueSeparator, S);
  if p = 0 then Result := '' else Result := Copy(S, 1, p - 1);
end;

procedure TStrings.GetNameValue(Index: Integer; out AName, AValue: string);
begin
  AName := GetName(Index);
  AValue := GetValueFromIndex(Index);
end;

function TStrings.IndexOf(const S: string; aStart: Integer): Integer;
var i: Integer;
begin
  if aStart < 0 then
  begin
    aStart := GetCount + aStart;
    if aStart < 0 then aStart := 0;
  end;
  for i := aStart to GetCount - 1 do
    if CompareStrings(Get(i), S) = 0 then Exit(i);
  Result := -1;
end;

function TStrings.LastIndexOf(const S: string; aStart: Integer): Integer;
begin
  if aStart < 0 then
  begin
    aStart := GetCount + aStart;
    if aStart < 0 then aStart := 0;
  end;
  Result := aStart;
  if Result >= GetCount - 1 then Result := GetCount - 1;
  while (Result >= 0) and (CompareStrings(Get(Result), S) <> 0) do Dec(Result);
end;

function TStrings.LastIndexOf(const S: string): Integer;
begin
  Result := LastIndexOf(S, GetCount - 1);
end;

function TStrings.ToStringArray(aStart, aEnd: Integer): TStringArray;
var i: Integer;
begin
  Result := nil;
  if aStart > aEnd then Exit;
  SetLength(Result, aEnd - aStart + 1);
  for i := aStart to aEnd do Result[i - aStart] := Get(i);
end;

function TStrings.ToStringArray: TStringArray;
begin
  Result := ToStringArray(0, GetCount - 1);
end;

{ a negative end counts from the last line }
procedure TStrings.Fill(const aValue: string; aStart, aEnd: Integer);
var i: Integer;
begin
  if aEnd < 0 then aEnd := GetCount + aEnd;
  if aEnd >= GetCount then aEnd := GetCount - 1;
  for i := aStart to aEnd do Put(i, aValue);
end;

procedure TStrings.Filter(aFilter: TStringsFilterMethod; aList: TStrings);
var i: Integer;
begin
  for i := 0 to GetCount - 1 do
    if aFilter(Get(i)) then aList.Add(Get(i));
end;

{ a new list of the same class }
function TStrings.Filter(aFilter: TStringsFilterMethod): TStrings;
begin
  Result := NewOfThisClass;
  Filter(aFilter, Result);
end;

procedure TStrings.Map(aMap: TStringsMapMethod; aList: TStrings);
var i: Integer;
begin
  for i := 0 to GetCount - 1 do aList.Add(aMap(Get(i)));
end;

function TStrings.Map(aMap: TStringsMapMethod): TStrings;
begin
  Result := NewOfThisClass;
  Map(aMap, Result);
end;

function TStrings.Reduce(aReduceMethod: TStringsReduceMethod; const startingValue: string): string;
var i: Integer;
begin
  Result := startingValue;
  for i := 0 to GetCount - 1 do Result := aReduceMethod(Result, Get(i));
end;

procedure TStrings.ForEach(aCallback: TStringsForEachMethod);
var i: Integer;
begin
  for i := 0 to GetCount - 1 do aCallback(Get(i));
end;

procedure TStrings.ForEach(aCallback: TStringsForEachMethodEx);
var i: Integer;
begin
  for i := 0 to GetCount - 1 do aCallback(Get(i), i);
end;

procedure TStrings.Reverse(aList: TStrings);
var i: Integer;
begin
  for i := GetCount - 1 downto 0 do aList.Add(Get(i));
end;

function TStrings.Reverse: TStrings;
begin
  Result := NewOfThisClass;
  Reverse(Result);
end;

procedure TStrings.Slice(fromIndex: Integer; aList: TStrings);
var i: Integer;
begin
  for i := fromIndex to GetCount - 1 do aList.Add(Get(i));
end;

function TStrings.Slice(fromIndex: Integer): TStrings;
begin
  Result := NewOfThisClass;
  Slice(fromIndex, Result);
end;

function TStrings.Pop: string;
var n: Integer;
begin
  Result := '';
  n := GetCount;
  if n = 0 then Exit;
  Result := Get(n - 1);
  Self.Delete(n - 1);
end;

function TStrings.Shift: string;
begin
  Result := '';
  if GetCount = 0 then Exit;
  Result := Get(0);
  Self.Delete(0);
end;

function TStrings.GetLineBreak: string;
begin
  if FLineBreak = '' then Result := LineEnding else Result := FLineBreak;
end;

function TStrings.GetTrailingLineBreak: Boolean;
begin
  Result := not FNoLastBreak;
end;

procedure TStrings.SetTrailingLineBreak(Value: Boolean);
begin
  FNoLastBreak := not Value;
end;

procedure TStrings.SetUpdateState(Updating: Boolean);
begin
end;

function TStrings.GetCapacity: Integer;
begin
  Result := GetCount;
end;

procedure TStrings.SetCapacity(NewCapacity: Integer);
begin
end;

function TStrings.GetDefaultEncoding: TEncoding;
begin
  Result := FDefaultEncoding;
  if Result = nil then Result := TEncoding.ANSI;
end;

procedure TStrings.LoadFromStream(Stream: TStream);
begin
  LoadFromStream(Stream, nil);
end;

procedure TStrings.LoadFromStream(Stream: TStream; AEncoding: TEncoding);
{ the bytes from Position to the end; a byte order mark names the encoding when
  none is given, and is not part of the first line }
var
  buf: TBytes;
  n, got, bom: Integer;
begin
  { a pipe has no size: read until nothing comes }
  n := Stream.Size - Stream.Position;
  if n < 0 then n := 0;
  SetLength(buf, n + 1);
  n := 0;
  repeat
    if n >= Length(buf) then SetLength(buf, n * 2 + 1024);
    got := Stream.Read(buf[n], Length(buf) - n);
    if got > 0 then n := n + got;
  until got <= 0;
  SetLength(buf, n);
  bom := TEncoding.GetBufferEncoding(buf, AEncoding, DefaultEncoding);
  FWriteBOM := bom > 0;
  FEncoding := AEncoding;
  SetText(AEncoding.GetString(buf, bom, n - bom));
end;

procedure TStrings.SaveToStream(Stream: TStream);
begin
  SaveToStream(Stream, FEncoding);
end;

procedure TStrings.SaveToStream(Stream: TStream; AEncoding: TEncoding);
var
  b: TBytes;
begin
  if AEncoding = nil then AEncoding := DefaultEncoding;
  if FWriteBOM then
  begin
    b := AEncoding.GetPreamble;
    if Length(b) > 0 then Stream.Write(b[0], Length(b));
  end;
  b := AEncoding.GetBytes(GetText);
  if Length(b) > 0 then Stream.Write(b[0], Length(b));
end;

procedure TStrings.LoadFromFile(const FileName: string);
begin
  LoadFromFile(FileName, nil);
end;

procedure TStrings.LoadFromFile(const FileName: string; AEncoding: TEncoding);
var f: TFileStream;
begin
  f := TFileStream.Create(FileName, fmOpenRead or fmShareDenyWrite);
  try
    LoadFromStream(f, AEncoding);
  finally
    f.Free;
  end;
end;

procedure TStrings.SaveToFile(const FileName: string);
begin
  SaveToFile(FileName, FEncoding);
end;

procedure TStrings.SaveToFile(const FileName: string; AEncoding: TEncoding);
var f: TFileStream;
begin
  f := TFileStream.Create(FileName, fmCreate);
  try
    SaveToStream(f, AEncoding);
  finally
    f.Free;
  end;
end;

procedure TStrings.Append(const S: string);
begin
  Add(S);
end;

function TStrings.AddPair(const Name, Value: string): TStrings;
begin
  Add(Name + NameValueSeparator + Value);
  Result := Self;
end;

function TStrings.Equals(Other: TStrings): Boolean;
var i: Integer;
begin
  Result := False;
  if (Other = nil) or (Count <> Other.Count) then Exit;
  for i := 0 to Count - 1 do
    if Get(i) <> Other[i] then Exit;
  Result := True;
end;

function TStrings.IndexOfObject(AObject: TObject): Integer;
var i: Integer;
begin
  for i := 0 to Count - 1 do
    if GetObject(i) = AObject then begin Result := i; Exit; end;
  Result := -1;
end;

procedure TStrings.Exchange(Index1, Index2: Integer);
var s: string; o: TObject;
begin
  BeginUpdate;
  try
    s := Get(Index1); o := GetObject(Index1);
    Put(Index1, Get(Index2)); PutObject(Index1, GetObject(Index2));
    Put(Index2, s); PutObject(Index2, o);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.Move(CurIndex, NewIndex: Integer);
var s: string; o: TObject;
begin
  if CurIndex = NewIndex then Exit;
  BeginUpdate;
  try
    s := Get(CurIndex); o := GetObject(CurIndex);
    PutObject(CurIndex, nil);   { an owning list must not free it }
    Self.Delete(CurIndex);
    Self.Insert(NewIndex, s);
    PutObject(NewIndex, o);
  finally
    EndUpdate;
  end;
end;

procedure TStrings.BeginUpdate;
begin
  if FUpdateCount = 0 then SetUpdateState(True);
  Inc(FUpdateCount);
end;

procedure TStrings.EndUpdate;
begin
  if FUpdateCount > 0 then Dec(FUpdateCount);
  if FUpdateCount = 0 then SetUpdateState(False);
end;

{ ============================ TStringList ============================ }

function TStringList.GetCount: Integer;
begin
  Result := FCount;
end;

procedure TStringList.CheckIndex(Index: Integer);
begin
  if (Index < 0) or (Index >= FCount) then
    LinesIndexError(Index);
end;

procedure TStringList.Changed;
begin
  if (FUpdateCount = 0) and Assigned(FOnChange) then FOnChange(Self);
end;

procedure TStringList.Changing;
begin
  if (FUpdateCount = 0) and Assigned(FOnChanging) then FOnChanging(Self);
end;

procedure TStringList.SetUpdateState(Updating: Boolean);
begin
  if Updating then Changing else Changed;
end;

function TStringList.GetCapacity: Integer;
begin
  Result := Length(FList);
end;

procedure TStringList.SetCapacity(NewCapacity: Integer);
begin
  if NewCapacity < 0 then raise EStringListError.Create('List capacity (' + IntToStr(NewCapacity) + ') exceeded.');
  if NewCapacity >= FCount then SetLength(FList, NewCapacity);
end;

destructor TStringList.Destroy;
begin
  FOnChange := nil;
  FOnChanging := nil;
  Clear;
  inherited Destroy;
end;

function TStringList.Get(Index: Integer): string;
begin
  CheckIndex(Index);
  Result := FList[Index].FStr;
end;

function TStringList.GetObject(Index: Integer): TObject;
begin
  CheckIndex(Index);
  Result := FList[Index].FObj;
end;

procedure TStringList.Put(Index: Integer; const S: string);
begin
  if FSorted then raise EStringListError.Create('Operation not allowed on sorted list');
  CheckIndex(Index);
  Changing;
  FList[Index].FStr := S;
  Changed;
end;

procedure TStringList.PutObject(Index: Integer; AObject: TObject);
begin
  CheckIndex(Index);
  Changing;
  FList[Index].FObj := AObject;
  Changed;
end;

procedure TStringList.Clear;
var i: Integer; o: TObject;
begin
  if FCount = 0 then begin SetLength(FList, 0); Exit; end;
  Changing;
  if FOwnsObjects then
    for i := 0 to FCount - 1 do
    begin
      o := FList[i].FObj;
      FList[i].FObj := nil;
      o.Free;
    end;
  SetLength(FList, 0);
  FCount := 0;
  Changed;
end;

procedure TStringList.Delete(Index: Integer);
var i: Integer; o: TObject;
begin
  CheckIndex(Index);
  Changing;
  o := FList[Index].FObj;
  for i := Index to FCount - 2 do FList[i] := FList[i + 1];
  FCount := FCount - 1;
  FList[FCount].FStr := '';
  FList[FCount].FObj := nil;
  if FOwnsObjects then o.Free;
  Changed;
end;

procedure TStringList.Insert(Index: Integer; const S: string);
begin
  { Placing a string at a caller-chosen index would break the ordering Find's
    binary search depends on, so FPC refuses it outright rather than silently
    leaving the list unsorted-but-marked-sorted. Add is the sorted entry point. }
  if FSorted then
    raise EStringListError.Create('Operation not allowed on sorted list');
  InsertItem(Index, S);
end;

constructor TStringList.Create;
begin
  inherited Create;
  FSorted := False;
  FDuplicates := dupIgnore;      { FPC's default }
  FCaseSensitive := False;       { FPC's default: comparisons ignore case }
end;

function TStringList.DoCompareText(const S1, S2: string): PtrInt;
begin
  if FCaseSensitive then Result := CompareStr(S1, S2)
  else Result := AnsiCompareText(S1, S2);
end;

procedure TStringList.SetCaseSensitive(Value: Boolean);
begin
  if Value = FCaseSensitive then Exit;
  FCaseSensitive := Value;
  { The ordering just changed underneath a sorted list, so it has to be
    re-established or Find's binary search would walk a list that is no longer
    ordered by the current comparison and report a miss for a present string. }
  if FSorted then
  begin
    FSorted := False;
    Sort;
    FSorted := True;
  end;
end;

procedure TStringList.SetSorted(Value: Boolean);
begin
  if Value = FSorted then Exit;
  if Value then Sort;
  { Clearing Sorted does NOT restore the original order — FPC leaves the list
    as it stands and simply stops maintaining it. }
  FSorted := Value;
end;

function TStringList.Find(const S: string; var Index: Integer): Boolean;
var lo, hi, mid, c: Integer;
begin
  Result := False;
  if not FSorted then
    raise EListError.Create('Cannot use find on unsorted list');
  lo := 0;
  hi := FCount - 1;
  while lo <= hi do
  begin
    mid := lo + (hi - lo) div 2;
    c := CompareStrings(FList[mid].FStr, S);
    if c < 0 then lo := mid + 1
    else if c > 0 then hi := mid - 1
    else
    begin
      Index := mid;
      Result := True;
      Exit;
    end;
  end;
  Index := lo;          { the insertion point when absent }
end;

{ The raw insert, with no sorted-list guard — Add uses it to place a string at
  the position Find chose, which TStringList.Insert itself refuses to do. }
procedure TStringList.InsertItem(Index: Integer; const S: string);
var i: Integer;
begin
  if (Index < 0) or (Index > FCount) then
    LinesIndexError(Index);
  Changing;
  if FCount >= Length(FList) then
  begin
    if Length(FList) = 0 then SetLength(FList, 8)
    else SetLength(FList, Length(FList) * 2);
  end;
  for i := FCount downto Index + 1 do FList[i] := FList[i - 1];
  FList[Index].FStr := S;
  FList[Index].FObj := nil;
  FCount := FCount + 1;
  Changed;
end;

function TStringList.Add(const S: string): Integer;
var idx: Integer;
begin
  if not FSorted then
  begin
    Result := FCount;
    InsertItem(Result, S);
    Exit;
  end;
  idx := 0;
  if Find(S, idx) then
  begin
    { Already present. dupIgnore hands back the EXISTING index rather than
      adding — so AddObject on a duplicate retargets the object, as in FPC. }
    if FDuplicates = dupIgnore then begin Result := idx; Exit; end;
    if FDuplicates = dupError then
      raise EStringListError.Create('String list does not allow duplicates');
  end;
  InsertItem(idx, S);
  Result := idx;
end;

function TStringList.IndexOf(const S: string): Integer;
var idx: Integer;
begin
  if FSorted then
  begin
    idx := 0;
    if Find(S, idx) then Result := idx else Result := -1;
    Exit;
  end;
  Result := inherited IndexOf(S);
end;

procedure TStringList.Exchange(Index1, Index2: Integer);
var t: TStringItem;
begin
  if (Index1 < 0) or (Index1 >= FCount) then LinesIndexError(Index1);
  if (Index2 < 0) or (Index2 >= FCount) then LinesIndexError(Index2);
  t := FList[Index1];
  FList[Index1] := FList[Index2];
  FList[Index2] := t;
end;

{ Compare is given INDEXES into this list, so the items move by Exchange }
procedure TStringList.CustomSort(Compare: TStringListSortCompare);

  procedure Sift(root, n: Integer);
  var c: Integer;
  begin
    while root * 2 + 1 < n do
    begin
      c := root * 2 + 1;
      if (c + 1 < n) and (Compare(Self, c, c + 1) < 0) then c := c + 1;
      if Compare(Self, root, c) >= 0 then Exit;
      Exchange(root, c);
      root := c;
    end;
  end;

var i: Integer;
begin
  if FSorted then Exit;
  for i := FCount div 2 - 1 downto 0 do Sift(i, FCount);
  for i := FCount - 1 downto 1 do
  begin
    Exchange(0, i);
    Sift(0, i);
  end;
end;

procedure TStringList.Sort;
{ A merge sort: equal lines keep their order, and a long list does not take
  quadratic time. Runs of up to 8 are sorted in place first. The entries move
  as plain words: each is there once at the end, so no count changes. }
type
  TRaw = record s, o: Pointer; end;
  PRaw = ^TRaw;
var f: PRaw; tmp: array of TRaw; t: TRaw; i, j, lo, mid, hi, k, run: Integer;
begin
  if FSorted or (FCount < 2) then Exit;
  Changing;
  f := PRaw(@FList[0]);
  lo := 0;
  while lo < FCount do
  begin
    hi := lo + 7;
    if hi >= FCount then hi := FCount - 1;
    for i := lo + 1 to hi do
    begin
      j := i;
      while (j > lo) and (CompareStrings(FList[j - 1].FStr, FList[j].FStr) > 0) do
      begin
        t := f[j]; f[j] := f[j - 1]; f[j - 1] := t;
        Dec(j);
      end;
    end;
    lo := lo + 8;
  end;
  run := 8;
  if FCount > run then SetLength(tmp, FCount);
  while run < FCount do
  begin
    { merge from the list into tmp, and copy back what moved }
    lo := 0;
    while lo + run < FCount do
    begin
      mid := lo + run;
      hi := mid + run;
      if hi > FCount then hi := FCount;
      if CompareStrings(FList[mid - 1].FStr, FList[mid].FStr) > 0 then
      begin
        i := lo; j := mid; k := lo;
        while (i < mid) and (j < hi) do
        begin
          if CompareStrings(FList[i].FStr, FList[j].FStr) > 0 then
          begin tmp[k] := f[j]; Inc(j); end
          else
          begin tmp[k] := f[i]; Inc(i); end;
          Inc(k);
        end;
        { what is left on the right is in place already }
        if i < mid then System.Move(f[i], f[k], (mid - i) * SizeOf(TRaw));
        if k > lo then System.Move(tmp[lo], f[lo], (k - lo) * SizeOf(TRaw));
      end;
      lo := hi;
    end;
    run := run * 2;
  end;
  Changed;
end;

{ ---- TInterfacedPersistent ---- }

function TComponent.QueryInterface(constref IID: TGuid; out Obj): HResult; cdecl;
begin
  if GetInterface(IID, Obj) then Result := S_OK else Result := E_NOINTERFACE;
end;

function TComponent._AddRef: Integer; cdecl;
begin
  Result := -1;
end;

function TComponent._Release: Integer; cdecl;
begin
  Result := -1;
end;

function TInterfacedPersistent._AddRef: Integer; cdecl;
begin
  FindOwner;
  if FOwnerInterface <> nil then Result := FOwnerInterface._AddRef else Result := -1;
end;

function TInterfacedPersistent._Release: Integer; cdecl;
begin
  if FOwnerInterface <> nil then Result := FOwnerInterface._Release else Result := -1;
end;

function TInterfacedPersistent.QueryInterface(constref IID: TGuid; out Obj): HResult; cdecl;
begin
  if GetInterface(IID, Obj) then Result := S_OK else Result := E_NOINTERFACE;
end;

procedure TInterfacedPersistent.FindOwner;
var o: TPersistent;
begin
  if FOwnerInterface <> nil then Exit;
  o := GetOwner;
  if o <> nil then o.GetInterface(IInterface, FOwnerInterface);
end;

{ ---- TBits ---- }

constructor TBits.Create(TheSize: LongInt = 0);
begin
  inherited Create;
  FFindIndex := -1;
  FFindState := True;
  if TheSize > 0 then Grow(TheSize);
end;

procedure TBits.CheckBit(Bit: LongInt; InSize: Boolean);
begin
  if (Bit < 0) or (InSize and (Bit >= FBSize)) then
    raise EBitsError.Create('Invalid bit index : ' + IntToStr(Bit));
end;

procedure TBits.Grow(NBit: LongInt);
var n: Integer;
begin
  if NBit < 0 then raise EBitsError.Create('Invalid size for bit array : ' + IntToStr(NBit));
  n := (NBit + 31) div 32;
  if n > Length(FBits) then SetLength(FBits, n);
  if NBit > FBSize then FBSize := NBit;
end;

procedure TBits.SetSize(Value: LongInt);
var old, i: LongInt;
begin
  old := FBSize;
  if Value < 0 then raise EBitsError.Create('Invalid size for bit array : ' + IntToStr(Value));
  Grow(Value);
  FBSize := Value;
  { what a smaller size cuts off must read as off after growing again }
  for i := Value to old - 1 do FBits[i shr 5] := FBits[i shr 5] and not (LongWord(1) shl (i and 31));
end;

function TBits.GetFSize: LongInt;
begin
  Result := Length(FBits);
end;

function TBits.Get(Bit: LongInt): Boolean;
begin
  CheckBit(Bit, True);
  Result := (FBits[Bit shr 5] and (LongWord(1) shl (Bit and 31))) <> 0;
end;

procedure TBits.SetBit(Bit: LongInt; Value: Boolean);
begin
  if Value then SetOn(Bit) else Clear(Bit);
end;

procedure TBits.SetOn(Bit: LongInt);
begin
  CheckBit(Bit, False);
  Grow(Bit + 1);
  FBits[Bit shr 5] := FBits[Bit shr 5] or (LongWord(1) shl (Bit and 31));
end;

procedure TBits.Clear(Bit: LongInt);
begin
  CheckBit(Bit, False);
  Grow(Bit + 1);
  FBits[Bit shr 5] := FBits[Bit shr 5] and not (LongWord(1) shl (Bit and 31));
end;

procedure TBits.ClearAll;
var i: Integer;
begin
  for i := 0 to High(FBits) do FBits[i] := 0;
end;

procedure TBits.CopyBits(BitSet: TBits);
var i: Integer;
begin
  SetSize(BitSet.FBSize);
  for i := 0 to High(FBits) do
    if i <= High(BitSet.FBits) then FBits[i] := BitSet.FBits[i] else FBits[i] := 0;
end;

procedure TBits.AndBits(BitSet: TBits);
var i: Integer;
begin
  for i := 0 to High(FBits) do
    if i <= High(BitSet.FBits) then FBits[i] := FBits[i] and BitSet.FBits[i] else FBits[i] := 0;
end;

procedure TBits.OrBits(BitSet: TBits);
var i: Integer;
begin
  Grow(BitSet.FBSize);
  for i := 0 to High(BitSet.FBits) do FBits[i] := FBits[i] or BitSet.FBits[i];
end;

procedure TBits.XorBits(BitSet: TBits);
var i: Integer;
begin
  Grow(BitSet.FBSize);
  for i := 0 to High(BitSet.FBits) do FBits[i] := FBits[i] xor BitSet.FBits[i];
end;

{ switches off what is on in BitSet }
procedure TBits.NotBits(BitSet: TBits);
var i: Integer;
begin
  for i := 0 to High(FBits) do
    if i <= High(BitSet.FBits) then FBits[i] := FBits[i] and not BitSet.FBits[i];
end;

function TBits.Equals(BitSet: TBits): Boolean;
var i: Integer; a, b: LongWord;
begin
  for i := 0 to High(FBits) + Length(BitSet.FBits) do
  begin
    a := 0; b := 0;
    if i <= High(FBits) then a := FBits[i];
    if i <= High(BitSet.FBits) then b := BitSet.FBits[i];
    if a <> b then Exit(False);
  end;
  Result := True;
end;

procedure TBits.SetIndex(Index: LongInt);
begin
  CheckBit(Index, True);
  FFindIndex := Index;
end;

function TBits.Scan(from, step: LongInt): LongInt;
begin
  while (from >= 0) and (from < FBSize) do
  begin
    if Get(from) = FFindState then begin FFindIndex := from; Exit(from); end;
    from := from + step;
  end;
  FFindIndex := -1;
  Result := -1;
end;

function TBits.FindFirstBit(State: Boolean): LongInt;
begin
  FFindState := State;
  FFindIndex := -1;
  Result := Scan(0, 1);
end;

function TBits.FindNextBit: LongInt;
begin
  if FFindIndex < 0 then Exit(-1);
  Result := Scan(FFindIndex + 1, 1);
end;

function TBits.FindPrevBit: LongInt;
begin
  if FFindIndex < 0 then Exit(-1);
  Result := Scan(FFindIndex - 1, -1);
end;

function TBits.OpenBit: LongInt;
var i: LongInt;
begin
  for i := 0 to FBSize - 1 do if not Get(i) then Exit(i);
  Result := FBSize;
end;

{ ---- TThreadList ---- }

constructor TThreadList.Create;
begin
  inherited Create;
  FDuplicates := dupIgnore;
  {$ifdef PXX_THREADSAFE}InitCriticalSection(FLock);{$endif}
  FList := TList.Create;
end;

destructor TThreadList.Destroy;
begin
  LockList;
  try
    FList.Free;
    inherited Destroy;
  finally
    UnlockList;
  end;
end;

function TThreadList.LockList: TList;
begin
  {$ifdef PXX_THREADSAFE}EnterCriticalSection(FLock);{$endif}
  Result := FList;
end;

procedure TThreadList.UnlockList;
begin
  {$ifdef PXX_THREADSAFE}LeaveCriticalSection(FLock);{$endif}
end;

procedure TThreadList.Add(Item: Pointer);
begin
  LockList;
  try
    if (FDuplicates = dupAccept) or (FList.IndexOf(Item) < 0) then FList.Add(Item)
    else if FDuplicates = dupError then
      raise EListError.Create('List does not allow duplicates ($0%x)');
  finally
    UnlockList;
  end;
end;

procedure TThreadList.Clear;
begin
  LockList;
  try
    FList.Clear;
  finally
    UnlockList;
  end;
end;

procedure TThreadList.Remove(Item: Pointer);
begin
  LockList;
  try
    FList.Remove(Item);
  finally
    UnlockList;
  end;
end;

{ ---- TInterfaceList ---- }

constructor TInterfaceListEnumerator.Create(AList: TInterfaceList);
begin
  inherited Create;
  FList := AList;
  FPosition := -1;
end;

function TInterfaceListEnumerator.GetCurrent: IInterface;
begin
  Result := FList[FPosition];
end;

function TInterfaceListEnumerator.MoveNext: Boolean;
begin
  Inc(FPosition);
  Result := FPosition < FList.Count;
end;

constructor TInterfaceList.Create;
begin
  inherited Create;
  {$ifdef PXX_THREADSAFE}InitCriticalSection(FLock);{$endif}
end;

destructor TInterfaceList.Destroy;
begin
  Clear;
  {$ifdef PXX_THREADSAFE}DoneCriticalSection(FLock);{$endif}
  inherited Destroy;
end;

procedure TInterfaceList.CheckIndex(i, limit: Integer);
begin
  if (i < 0) or (i >= limit) then ListIndexError(i);
end;

function TInterfaceList.Get(i: Integer): IInterface;
begin
  CheckIndex(i, FCount);
  Result := FItems[i];
end;

procedure TInterfaceList.Put(i: Integer; item: IInterface);
begin
  CheckIndex(i, FCount);
  FItems[i] := item;
end;

function TInterfaceList.GetCapacity: Integer;
begin
  Result := Length(FItems);
end;

function TInterfaceList.GetCount: Integer;
begin
  Result := FCount;
end;

procedure TInterfaceList.SetCapacity(NewCapacity: Integer);
begin
  if NewCapacity >= FCount then SetLength(FItems, NewCapacity);
end;

procedure TInterfaceList.SetCount(NewCount: Integer);
var i: Integer;
begin
  if NewCount < 0 then ListIndexError(NewCount);
  for i := NewCount to FCount - 1 do FItems[i] := nil;
  if NewCount > Length(FItems) then SetLength(FItems, NewCount);
  FCount := NewCount;
end;

procedure TInterfaceList.Clear;
begin
  FCount := 0;
  SetLength(FItems, 0);
end;

procedure TInterfaceList.Delete(index: Integer);
var i: Integer;
begin
  CheckIndex(index, FCount);
  for i := index to FCount - 2 do FItems[i] := FItems[i + 1];
  Dec(FCount);
  FItems[FCount] := nil;
end;

procedure TInterfaceList.Exchange(index1, index2: Integer);
var t: IInterface;
begin
  CheckIndex(index1, FCount);
  CheckIndex(index2, FCount);
  t := FItems[index1];
  FItems[index1] := FItems[index2];
  FItems[index2] := t;
end;

function TInterfaceList.First: IInterface;
begin
  Result := Get(0);
end;

function TInterfaceList.Last: IInterface;
begin
  Result := Get(FCount - 1);
end;

function TInterfaceList.GetEnumerator: TInterfaceListEnumerator;
begin
  Result := TInterfaceListEnumerator.Create(Self);
end;

function TInterfaceList.IndexOf(const item: IInterface): Integer;
var i: Integer;
begin
  for i := 0 to FCount - 1 do if FItems[i] = item then Exit(i);
  Result := -1;
end;

procedure TInterfaceList.Insert(i: Integer; item: IInterface);
var k: Integer;
begin
  CheckIndex(i, FCount + 1);
  if FCount >= Length(FItems) then SetLength(FItems, FCount * 2 + 4);
  for k := FCount downto i + 1 do FItems[k] := FItems[k - 1];
  FItems[i] := item;
  Inc(FCount);
end;

function TInterfaceList.Add(item: IInterface): Integer;
begin
  Result := FCount;
  Self.Insert(Result, item);
end;

function TInterfaceList.Remove(item: IInterface): Integer;
begin
  Result := IndexOf(item);
  if Result >= 0 then Self.Delete(Result);
end;

procedure TInterfaceList.Lock;
begin
  {$ifdef PXX_THREADSAFE}EnterCriticalSection(FLock);{$endif}
end;

procedure TInterfaceList.Unlock;
begin
  {$ifdef PXX_THREADSAFE}LeaveCriticalSection(FLock);{$endif}
end;

{ ---- TCollectionItem ---- }

constructor TCollectionItem.Create(ACollection: TCollection);
begin
  inherited Create;
  SetCollection(ACollection);
end;

destructor TCollectionItem.Destroy;
begin
  SetCollection(nil);
  inherited Destroy;
end;

function TCollectionItem.GetIndex: Integer;
begin
  if FCollection <> nil then Result := FCollection.FItems.IndexOf(Self) else Result := -1;
end;

procedure TCollectionItem.SetCollection(Value: TCollection);
begin
  if Value = FCollection then Exit;
  if FCollection <> nil then FCollection.RemoveItem(Self);
  if Value <> nil then Value.InsertItem(Self);
end;

procedure TCollectionItem.Changed(AllItems: Boolean);
begin
  if (FCollection <> nil) and (FCollection.FUpdateCount = 0) then
    if AllItems then FCollection.Update(nil) else FCollection.Update(Self);
end;

function TCollectionItem.GetNamePath: string;
begin
  if FCollection <> nil then
    Result := FCollection.GetNamePath + '[' + IntToStr(Index) + ']'
  else
    Result := ClassName;
end;

function TCollectionItem.GetOwner: TPersistent;
begin
  Result := FCollection;
end;

function TCollectionItem.GetDisplayName: string;
begin
  Result := ClassName;
end;

procedure TCollectionItem.SetDisplayName(const Value: string);
begin
  Changed(False);
end;

procedure TCollectionItem.SetIndex(Value: Integer);
var cur: Integer;
begin
  cur := Index;
  if (cur >= 0) and (cur <> Value) then
  begin
    FCollection.FItems.Move(cur, Value);
    Changed(True);
  end;
end;

{ ---- TCollection ---- }

constructor TCollectionEnumerator.Create(ACollection: TCollection);
begin
  inherited Create;
  FCollection := ACollection;
  FPosition := -1;
end;

function TCollectionEnumerator.GetCurrent: TCollectionItem;
begin
  Result := FCollection.Items[FPosition];
end;

function TCollectionEnumerator.MoveNext: Boolean;
begin
  Inc(FPosition);
  Result := FPosition < FCollection.Count;
end;

constructor TCollection.Create(AItemClass: TCollectionItemClass);
begin
  inherited Create;
  FItemClass := AItemClass;
  FItems := TFPList.Create;
end;

destructor TCollection.Destroy;
begin
  FUpdateCount := 1;   { no Update calls on the way down }
  if FItems <> nil then Clear;
  FItems.Free;
  inherited Destroy;
end;

function TCollection.Owner: TPersistent;
begin
  Result := GetOwner;
end;

function TCollection.GetCount: Integer;
begin
  Result := FItems.Count;
end;

function TCollection.GetEnumerator: TCollectionEnumerator;
begin
  Result := TCollectionEnumerator.Create(Self);
end;

function TCollection.GetNamePath: string;
var o: TPersistent;
begin
  o := GetOwner;
  if (o <> nil) and (FPropName <> '') and (o.GetNamePath <> '') then Result := o.GetNamePath + '.' + FPropName
  else Result := ClassName;
end;

procedure TCollection.Changed;
begin
  if FUpdateCount = 0 then Update(nil);
end;

procedure TCollection.Update(Item: TCollectionItem);
begin
end;

procedure TCollection.SetItemName(Item: TCollectionItem);
begin
end;

procedure TCollection.Notify(Item: TCollectionItem; Action: TCollectionNotification);
begin
end;

function TCollection.GetItem(Index: Integer): TCollectionItem;
begin
  Result := TCollectionItem(FItems[Index]);
end;

procedure TCollection.SetItem(Index: Integer; Value: TCollectionItem);
begin
  TCollectionItem(FItems[Index]).Assign(Value);
end;

procedure TCollection.InsertItem(Item: TCollectionItem);
begin
  if not (Item is FItemClass) then Exit;
  FItems.Add(Item);
  Item.FCollection := Self;
  Item.FID := FNextID;
  Inc(FNextID);
  SetItemName(Item);
  Notify(Item, cnAdded);
  Changed;
end;

procedure TCollection.RemoveItem(Item: TCollectionItem);
var i: Integer;
begin
  Notify(Item, cnExtracting);
  { mostly the last one }
  i := FItems.Count - 1;
  while (i >= 0) and (FItems[i] <> Pointer(Item)) do Dec(i);
  if i >= 0 then FItems.Delete(i);
  Item.FCollection := nil;
  Changed;
end;

function TCollection.Add: TCollectionItem;
begin
  Result := FItemClass.Create(Self);
end;

function TCollection.Insert(Index: Integer): TCollectionItem;
begin
  Result := Add;
  Result.Index := Index;
end;

procedure TCollection.Assign(Source: TPersistent);
var i: Integer;
begin
  if not (Source is TCollection) then begin inherited Assign(Source); Exit; end;
  BeginUpdate;
  try
    Clear;
    for i := 0 to TCollection(Source).Count - 1 do Self.Add.Assign(TCollection(Source).Items[i]);
  finally
    EndUpdate;
  end;
end;

procedure TCollection.BeginUpdate;
begin
  Inc(FUpdateCount);
end;

procedure TCollection.EndUpdate;
begin
  if FUpdateCount > 0 then Dec(FUpdateCount);
  Changed;
end;

procedure TCollection.Clear;
begin
  if FItems.Count = 0 then Exit;
  BeginUpdate;
  try
    while FItems.Count > 0 do TCollectionItem(FItems.Last).Free;
  finally
    EndUpdate;
  end;
end;

procedure TCollection.Delete(Index: Integer);
var it: TCollectionItem;
begin
  it := TCollectionItem(FItems[Index]);
  Notify(it, cnDeleting);
  it.Free;
end;

function TCollection.FindItemID(ID: Integer): TCollectionItem;
var i: Integer;
begin
  for i := 0 to FItems.Count - 1 do
  begin
    Result := TCollectionItem(FItems[i]);
    if Result.FID = ID then Exit;
  end;
  Result := nil;
end;

procedure TCollection.Exchange(const Index1, Index2: Integer);
begin
  FItems.Exchange(Index1, Index2);
end;

procedure TCollection.Move(const Index1, Index2: Integer);
begin
  Items[Index1].Index := Index2;
end;

procedure TCollection.Sort(const Compare: TCollectionSortCompare);
begin
  BeginUpdate;
  try
    FItems.Sort(TListSortCompare(Compare));
  finally
    EndUpdate;
  end;
end;

constructor TOwnedCollection.Create(AOwner: TPersistent; AItemClass: TCollectionItemClass);
begin
  FOwner := AOwner;
  inherited Create(AItemClass);
end;

function TOwnedCollection.GetOwner: TPersistent;
begin
  Result := FOwner;
end;

{ ---- the class registry ---- }

var
  RegNames: array of string;
  RegClasses: array of TPersistentClass;

procedure RegisterClassAlias(AClass: TPersistentClass; const Alias: string);
var i: Integer;
begin
  for i := 0 to High(RegNames) do
    if SameText(RegNames[i], Alias) then
      if RegClasses[i] = AClass then Exit;
  SetLength(RegNames, Length(RegNames) + 1);
  SetLength(RegClasses, Length(RegNames));
  RegNames[High(RegNames)] := Alias;
  RegClasses[High(RegNames)] := AClass;
end;

procedure RegisterClass(AClass: TPersistentClass);
var old: TPersistentClass;
begin
  old := GetClass(AClass.ClassName);
  if (old <> nil) and (old <> AClass) then
    raise EFilerError.Create('A class named "' + AClass.ClassName + '" already exists');
  RegisterClassAlias(AClass, AClass.ClassName);
end;

procedure RegisterClasses(const AClasses: array of TPersistentClass);
var i: Integer;
begin
  for i := 0 to High(AClasses) do RegisterClass(AClasses[i]);
end;

procedure UnRegisterClass(AClass: TPersistentClass);
var i, n: Integer;
begin
  n := 0;
  for i := 0 to High(RegNames) do
    if RegClasses[i] <> AClass then
    begin
      RegNames[n] := RegNames[i];
      RegClasses[n] := RegClasses[i];
      Inc(n);
    end;
  SetLength(RegNames, n);
  SetLength(RegClasses, n);
end;

function GetClass(const AClassName: string): TPersistentClass;
var i: Integer;
begin
  for i := 0 to High(RegNames) do
    if SameText(RegNames[i], AClassName) then Exit(RegClasses[i]);
  Result := nil;
end;

function FindClass(const AClassName: string): TPersistentClass;
begin
  Result := GetClass(AClassName);
  if Result = nil then raise EClassNotFound.Create('Class "' + AClassName + '" not found');
end;

{ ---- small helpers ---- }

function IdentToInt(const Ident: string; out Int: LongInt; const Map: array of TIdentMapEntry): Boolean;
var i: Integer;
begin
  for i := 0 to High(Map) do
    if SameText(Map[i].Name, Ident) then begin Int := Map[i].Value; Exit(True); end;
  Result := False;
end;

function IntToIdent(Int: LongInt; var Ident: string; const Map: array of TIdentMapEntry): Boolean;
var i: Integer;
begin
  for i := 0 to High(Map) do
    if Map[i].Value = Int then begin Ident := Map[i].Name; Exit(True); end;
  Result := False;
end;

function LineStart(Buffer, BufPos: PChar): PChar;
begin
  Result := BufPos;
  while Result > Buffer do
  begin
    Dec(Result);
    if Result^ = #10 then begin Inc(Result); Exit; end;
  end;
end;

procedure BinToHex(BinValue, HexValue: PChar; BinBufSize: Integer);
const Digits: array[0..15] of Char = '0123456789ABCDEF';
var i: Integer;
begin
  for i := 0 to BinBufSize - 1 do
  begin
    HexValue[i * 2] := Digits[Ord(BinValue[i]) shr 4];
    HexValue[i * 2 + 1] := Digits[Ord(BinValue[i]) and 15];
  end;
end;

function HexToBin(HexValue, BinValue: PChar; BinBufSize: Integer): Integer;

  function Nibble(c: Char): Integer;
  begin
    case c of
      '0'..'9': Nibble := Ord(c) - 48;
      'a'..'f': Nibble := Ord(c) - 87;
      'A'..'F': Nibble := Ord(c) - 55;
    else Nibble := -1;
    end;
  end;

var h, l: Integer;
begin
  Result := 0;
  while Result < BinBufSize do
  begin
    h := Nibble(HexValue[Result * 2]);
    if h < 0 then Exit;
    l := Nibble(HexValue[Result * 2 + 1]);
    if l < 0 then Exit;
    BinValue[Result] := Chr(h * 16 + l);
    Inc(Result);
  end;
end;

function ExtractStrings(Separators, WhiteSpace: TSysCharSet; Content: PChar; Strings: TStrings; AddEmptyStrings: Boolean = False): Integer;
var p, start: PChar; quote: Char; item: string;
begin
  Result := 0;
  p := Content;
  if (p = nil) or (p^ = #0) then Exit;
  while True do
  begin
    while (p^ <> #0) and (p^ in WhiteSpace) do Inc(p);
    start := p;
    quote := #0;
    while (p^ <> #0) and ((quote <> #0) or not ((p^ in Separators) or (p^ = #10) or (p^ = #13))) do
    begin
      if quote <> #0 then begin if p^ = quote then quote := #0; end
      else if (p^ = '"') or (p^ = #39) then quote := p^;
      Inc(p);
    end;
    if (p > start) or AddEmptyStrings then
    begin
      SetString(item, start, p - start);
      Inc(Result);
      if Strings <> nil then Strings.Add(item);
    end;
    if p^ = #0 then Break;
    Inc(p);
    if p^ = #0 then Break;
  end;
end;

end.
