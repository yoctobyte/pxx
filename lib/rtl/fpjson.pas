{ SPDX-License-Identifier: Zlib }
unit fpjson;
{ JSON as a tree of objects, FPC's unit. Reading text needs the unit jsonparser
  somewhere in the program. feature-p-json-units }
{$mode objfpc}{$H+}
interface

uses SysUtils, Classes, Variants, contnrs;

type
  TJSONType = (jtUnknown, jtNumber, jtString, jtBoolean, jtNull, jtArray, jtObject);
  TJSONInstanceType = (jitUnknown, jitNumberInteger, jitNumberInt64, jitNumberQWord, jitNumberFloat, jitString,
    jitBoolean, jitNull, jitArray, jitObject);
  TJSONFloat = Double;
  TJSONStringType = UTF8String;
  TJSONUnicodeStringType = UnicodeString;
  TJSONCharType = AnsiChar;
  PJSONCharType = ^TJSONCharType;
  TJSONVariant = Variant;
  TFPJSStream = TMemoryStream;
  TJSONLargeInt = Int64;
  TFormatOption = (foSingleLineArray, foSingleLineObject, foDoNotQuoteMembers, foUseTabchar, foSkipWhiteSpace,
    foSkipWhiteSpaceOnlyLeading);
  TFormatOptions = set of TFormatOption;

const
  DefaultIndentSize = 2;
  DefaultFormat = [];
  AsJSONFormat = [foSingleLineArray, foSingleLineObject];
  AsCompressedJSON = [foSingleLineArray, foSingleLineObject, foSkipWhiteSpace];
  AsCompactJSON = [foSingleLineArray, foSingleLineObject, foSkipWhiteSpace, foDoNotQuoteMembers];
  ValueJSONTypes = [jtNumber, jtString, jtBoolean, jtNull];
  ActualValueJSONTypes = ValueJSONTypes - [jtNull];
  StructuredJSONTypes = [jtArray, jtObject];
  jitNumberLargeInt = jitNumberInt64;

type
  EJSON = class(Exception);
  TJSONData = class;
  TJSONArray = class;
  TJSONObject = class;

  TJSONEnum = record
    Key: TJSONStringType;
    KeyNum: Integer;
    Value: TJSONData;
  end;
  TBaseJSONEnumerator = class
  public
    function GetCurrent: TJSONEnum; virtual; abstract;
    function MoveNext: Boolean; virtual; abstract;
    property Current: TJSONEnum read GetCurrent;
  end;

  TJSONData = class(TObject)
  private
    class var FCompressedJSON: Boolean;
    class function GetCompressedJSON: Boolean; static;
    class procedure SetCompressedJSON(AValue: Boolean); static;
    function OwnFormat: TFormatOptions;
  protected
    class procedure DoError(const Msg: string); overload;
    class procedure DoError(const Fmt: string; const Args: array of const); overload;
    function DoFindPath(const APath: TJSONStringType; out NotFound: TJSONStringType): TJSONData; virtual;
    function GetAsBoolean: Boolean; virtual; abstract;
    function GetAsFloat: TJSONFloat; virtual; abstract;
    function GetAsInteger: Integer; virtual; abstract;
    function GetIsNull: Boolean; virtual;
    function GetAsInt64: Int64; virtual; abstract;
    function GetAsQWord: QWord; virtual; abstract;
    function GetAsUnicodeString: TJSONUnicodeStringType; virtual;
    procedure SetAsInt64(const AValue: Int64); virtual; abstract;
    procedure SetAsQWord(const AValue: QWord); virtual; abstract;
    procedure SetAsUnicodeString(const AValue: TJSONUnicodeStringType); virtual;
    procedure SetAsBoolean(const AValue: Boolean); virtual; abstract;
    procedure SetAsFloat(const AValue: TJSONFloat); virtual; abstract;
    procedure SetAsInteger(const AValue: Integer); virtual; abstract;
    function GetAsJSON: TJSONStringType; virtual; abstract;
    function GetAsString: TJSONStringType; virtual; abstract;
    procedure SetAsString(const AValue: TJSONStringType); virtual; abstract;
    function GetValue: TJSONVariant; virtual; abstract;
    procedure SetValue(const AValue: TJSONVariant); virtual; abstract;
    function GetItem(Index: Integer): TJSONData; virtual;
    procedure SetItem(Index: Integer; const AValue: TJSONData); virtual;
    function DoFormatJSON(Options: TFormatOptions; CurrentIndent, Indent: Integer): TJSONStringType; virtual;
    function GetCount: Integer; virtual;
  public
    constructor Create; virtual;
    class function JSONType: TJSONType; virtual;
    class property CompressedJSON: Boolean read GetCompressedJSON write SetCompressedJSON;
    procedure Clear; virtual; abstract;
    procedure DumpJSON(S: TFPJSStream);
    function GetEnumerator: TBaseJSONEnumerator; virtual;
    { `a.b[2].c`: nil, or an EJSON from GetPath, when it is not there }
    function FindPath(const APath: TJSONStringType): TJSONData;
    function GetPath(const APath: TJSONStringType): TJSONData;
    function Clone: TJSONData; virtual; abstract;
    function FormatJSON(Options: TFormatOptions = DefaultFormat; IndentSize: Integer = DefaultIndentSize): TJSONStringType;
    property Count: Integer read GetCount;
    property Items[Index: Integer]: TJSONData read GetItem write SetItem;
    property Value: TJSONVariant read GetValue write SetValue;
    property AsString: TJSONStringType read GetAsString write SetAsString;
    property AsUnicodeString: TJSONUnicodeStringType read GetAsUnicodeString write SetAsUnicodeString;
    property AsInt64: Int64 read GetAsInt64 write SetAsInt64;
    property AsQWord: QWord read GetAsQWord write SetAsQWord;
    property AsLargeInt: TJSONLargeInt read GetAsInt64 write SetAsInt64;
    property AsFloat: TJSONFloat read GetAsFloat write SetAsFloat;
    property AsInteger: Integer read GetAsInteger write SetAsInteger;
    property AsBoolean: Boolean read GetAsBoolean write SetAsBoolean;
    property IsNull: Boolean read GetIsNull;
    property AsJSON: TJSONStringType read GetAsJSON;
  end;
  TJSONDataClass = class of TJSONData;

  TJSONNumberType = (ntFloat, ntInteger, ntInt64, ntQWord);
  TJSONNumber = class(TJSONData)
  public
    class function JSONType: TJSONType; override;
    class function NumberType: TJSONNumberType; virtual; abstract;
  end;

  TJSONIntegerNumber = class(TJSONNumber)
  private
    FValue: Integer;
  protected
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
  public
    constructor Create(AValue: Integer); reintroduce;
    class function NumberType: TJSONNumberType; override;
    procedure Clear; override;
    function Clone: TJSONData; override;
  end;
  TJSONIntegerNumberClass = class of TJSONIntegerNumber;

  TJSONInt64Number = class(TJSONNumber)
  private
    FValue: Int64;
  protected
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
  public
    constructor Create(AValue: Int64); reintroduce;
    class function NumberType: TJSONNumberType; override;
    procedure Clear; override;
    function Clone: TJSONData; override;
  end;
  TJSONInt64NumberClass = class of TJSONInt64Number;

  TJSONQWordNumber = class(TJSONNumber)
  private
    FValue: QWord;
  protected
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
  public
    constructor Create(AValue: QWord); reintroduce;
    class function NumberType: TJSONNumberType; override;
    procedure Clear; override;
    function Clone: TJSONData; override;
  end;
  TJSONQWordNumberClass = class of TJSONQWordNumber;

  TJSONFloatNumber = class(TJSONNumber)
  private
    FValue: TJSONFloat;
  protected
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
  public
    constructor Create(AValue: TJSONFloat); reintroduce;
    class function NumberType: TJSONNumberType; override;
    procedure Clear; override;
    function Clone: TJSONData; override;
  end;
  TJSONFloatNumberClass = class of TJSONFloatNumber;

  TJSONString = class(TJSONData)
  private
    FValue: TJSONStringType;
  protected
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
  public
    class var StrictEscaping: Boolean;   { `/` as `\/` too }
  public
    constructor Create(const AValue: TJSONStringType); reintroduce;
    class function JSONType: TJSONType; override;
    procedure Clear; override;
    function Clone: TJSONData; override;
  end;
  TJSONStringClass = class of TJSONString;

  TJSONBoolean = class(TJSONData)
  private
    FValue: Boolean;
  protected
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
  public
    constructor Create(AValue: Boolean); reintroduce;
    class function JSONType: TJSONType; override;
    procedure Clear; override;
    function Clone: TJSONData; override;
  end;
  TJSONBooleanClass = class of TJSONBoolean;

  TJSONNull = class(TJSONData)
  private
  protected
    function GetIsNull: Boolean; override;
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
  public
    class function JSONType: TJSONType; override;
    procedure Clear; override;
    function Clone: TJSONData; override;
  end;
  TJSONNullClass = class of TJSONNull;

  TJSONLargeIntNumber = TJSONInt64Number;
  TJSONLargeIntNumberClass = TJSONInt64NumberClass;

  TJSONArrayIterator = procedure(Item: TJSONData; Data: TObject; var Continue: Boolean) of object;
  TJSONObjectIterator = procedure(const AName: TJSONStringType; Item: TJSONData; Data: TObject; var Continue: Boolean) of object;

  TJSONArray = class(TJSONData)
  private
    FList: TFPList;
    function GetNulls(Index: Integer): Boolean;
    function GetTypes(Index: Integer): TJSONType;
    procedure Take(Item: TJSONData);
    function GetIntegers(Index: Integer): Integer;
    procedure SetIntegers(Index: Integer; const AValue: Integer);
    function GetInt64s(Index: Integer): Int64;
    procedure SetInt64s(Index: Integer; const AValue: Int64);
    function GetQWords(Index: Integer): QWord;
    procedure SetQWords(Index: Integer; const AValue: QWord);
    function GetFloats(Index: Integer): TJSONFloat;
    procedure SetFloats(Index: Integer; const AValue: TJSONFloat);
    function GetBooleans(Index: Integer): Boolean;
    procedure SetBooleans(Index: Integer; const AValue: Boolean);
    function GetStrings(Index: Integer): TJSONStringType;
    procedure SetStrings(Index: Integer; const AValue: TJSONStringType);
    function GetUnicodeStrings(Index: Integer): TJSONUnicodeStringType;
    procedure SetUnicodeStrings(Index: Integer; const AValue: TJSONUnicodeStringType);
    function GetArrays(Index: Integer): TJSONArray;
    procedure SetArrays(Index: Integer; const AValue: TJSONArray);
    function GetObjects(Index: Integer): TJSONObject;
    procedure SetObjects(Index: Integer; const AValue: TJSONObject);
  protected
    function DoFindPath(const APath: TJSONStringType; out NotFound: TJSONStringType): TJSONData; override;
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
    function GetCount: Integer; override;
    function GetItem(Index: Integer): TJSONData; override;
    procedure SetItem(Index: Integer; const AValue: TJSONData); override;
    function DoFormatJSON(Options: TFormatOptions; CurrentIndent, Indent: Integer): TJSONStringType; override;
  public
    constructor Create; overload; reintroduce;
    constructor Create(const Elements: array of const); overload;
    destructor Destroy; override;
    class function JSONType: TJSONType; override;
    function Clone: TJSONData; override;
    procedure Iterate(Iterator: TJSONArrayIterator; Data: TObject);
    function IndexOf(obj: TJSONData): Integer;
    function GetEnumerator: TBaseJSONEnumerator; override;
    procedure Clear; override;
    function Add(Item: TJSONData): Integer; overload;
    function Add: Integer; overload;
    function Add(AnArray: TJSONArray): Integer; overload;
    function Add(AnObject: TJSONObject): Integer; overload;
    procedure Delete(Index: Integer);
    procedure Exchange(Index1, Index2: Integer);
    function Extract(Item: TJSONData): TJSONData; overload;
    function Extract(Index: Integer): TJSONData; overload;
    procedure Insert(Index: Integer); overload;
    procedure Insert(Index: Integer; Item: TJSONData); overload;
    procedure Insert(Index: Integer; AnArray: TJSONArray); overload;
    procedure Insert(Index: Integer; AnObject: TJSONObject); overload;
    function Add(AValue: Integer): Integer; overload;
    procedure Insert(Index: Integer; AValue: Integer); overload;
    function Add(AValue: Int64): Integer; overload;
    procedure Insert(Index: Integer; AValue: Int64); overload;
    function Add(AValue: QWord): Integer; overload;
    procedure Insert(Index: Integer; AValue: QWord); overload;
    function Add(const AValue: UnicodeString): Integer; overload;
    procedure Insert(Index: Integer; const AValue: UnicodeString); overload;
    function Add(const AValue: string): Integer; overload;
    procedure Insert(Index: Integer; const AValue: string); overload;
    function Add(AValue: TJSONFloat): Integer; overload;
    procedure Insert(Index: Integer; AValue: TJSONFloat); overload;
    function Add(AValue: Boolean): Integer; overload;
    procedure Insert(Index: Integer; AValue: Boolean); overload;
    procedure Move(CurIndex, NewIndex: Integer);
    procedure Remove(Item: TJSONData);
    procedure Sort(Compare: TListSortCompare);
    property Items; default;
    property Types[Index: Integer]: TJSONType read GetTypes;
    property Nulls[Index: Integer]: Boolean read GetNulls;
    property Integers[Index: Integer]: Integer read GetIntegers write SetIntegers;
    property Int64s[Index: Integer]: Int64 read GetInt64s write SetInt64s;
    property LargeInts[Index: Integer]: Int64 read GetInt64s write SetInt64s;
    property QWords[Index: Integer]: QWord read GetQWords write SetQWords;
    property Floats[Index: Integer]: TJSONFloat read GetFloats write SetFloats;
    property Booleans[Index: Integer]: Boolean read GetBooleans write SetBooleans;
    property Strings[Index: Integer]: TJSONStringType read GetStrings write SetStrings;
    property UnicodeStrings[Index: Integer]: TJSONUnicodeStringType read GetUnicodeStrings write SetUnicodeStrings;
    property Arrays[Index: Integer]: TJSONArray read GetArrays write SetArrays;
    property Objects[Index: Integer]: TJSONObject read GetObjects write SetObjects;
  end;
  TJSONArrayClass = class of TJSONArray;

  TJSONObject = class(TJSONData)
  private
    class var FUnquotedMemberNames: Boolean;
  private
    FNames: array of TJSONStringType;
    FItems: array of TJSONData;
    FCount: Integer;
    FSlots: array of Integer;   { member index + 1 by the hash of its name, 0 = free; empty: to be made }
    function SlotOf(const AName: TJSONStringType): Integer;
    procedure MakeSlots;
    function GetElements(const AName: string): TJSONData;
    procedure SetElements(const AName: string; const AValue: TJSONData);
    function GetIsNullOf(const AName: string): Boolean;
    procedure SetIsNullOf(const AName: string; const AValue: Boolean);
    function GetNameOf(Index: Integer): TJSONStringType;
    function GetTypes(const AName: string): TJSONType;
    procedure CheckIndex(Index: Integer);
    procedure Drop(Index: Integer);
    function GetIntegers(const AName: string): Integer;
    procedure SetIntegers(const AName: string; const AValue: Integer);
    function GetInt64s(const AName: string): Int64;
    procedure SetInt64s(const AName: string; const AValue: Int64);
    function GetQWords(const AName: string): QWord;
    procedure SetQWords(const AName: string; const AValue: QWord);
    function GetFloats(const AName: string): TJSONFloat;
    procedure SetFloats(const AName: string; const AValue: TJSONFloat);
    function GetBooleans(const AName: string): Boolean;
    procedure SetBooleans(const AName: string; const AValue: Boolean);
    function GetStrings(const AName: string): TJSONStringType;
    procedure SetStrings(const AName: string; const AValue: TJSONStringType);
    function GetUnicodeStrings(const AName: string): TJSONUnicodeStringType;
    procedure SetUnicodeStrings(const AName: string; const AValue: TJSONUnicodeStringType);
    function GetArrays(const AName: string): TJSONArray;
    procedure SetArrays(const AName: string; const AValue: TJSONArray);
    function GetObjects(const AName: string): TJSONObject;
    procedure SetObjects(const AName: string; const AValue: TJSONObject);
    class function GetUnquotedMemberNames: Boolean; static;
    class procedure SetUnquotedMemberNames(AValue: Boolean); static;
  protected
    function DoFindPath(const APath: TJSONStringType; out NotFound: TJSONStringType): TJSONData; override;
    function GetAsBoolean: Boolean; override;
    procedure SetAsBoolean(const AValue: Boolean); override;
    function GetAsFloat: TJSONFloat; override;
    procedure SetAsFloat(const AValue: TJSONFloat); override;
    function GetAsInteger: Integer; override;
    procedure SetAsInteger(const AValue: Integer); override;
    function GetAsInt64: Int64; override;
    procedure SetAsInt64(const AValue: Int64); override;
    function GetAsQWord: QWord; override;
    procedure SetAsQWord(const AValue: QWord); override;
    function GetAsJSON: TJSONStringType; override;
    function GetAsString: TJSONStringType; override;
    procedure SetAsString(const AValue: TJSONStringType); override;
    function GetValue: TJSONVariant; override;
    procedure SetValue(const AValue: TJSONVariant); override;
    function GetCount: Integer; override;
    function GetItem(Index: Integer): TJSONData; override;
    procedure SetItem(Index: Integer; const AValue: TJSONData); override;
    function DoFormatJSON(Options: TFormatOptions; CurrentIndent, Indent: Integer): TJSONStringType; override;
  public
    constructor Create; overload; reintroduce;
    constructor Create(const Elements: array of const); overload;
    destructor Destroy; override;
    class function JSONType: TJSONType; override;
    class property UnquotedMemberNames: Boolean read GetUnquotedMemberNames write SetUnquotedMemberNames;
    function Clone: TJSONData; override;
    function GetEnumerator: TBaseJSONEnumerator; override;
    procedure Iterate(Iterator: TJSONObjectIterator; Data: TObject);
    function IndexOf(Item: TJSONData): Integer;
    function IndexOfName(const AName: TJSONStringType; CaseInsensitive: Boolean = False): Integer;
    function Find(const AName: string): TJSONData; overload;
    function Find(const AName: string; AType: TJSONType): TJSONData; overload;
    function Find(const key: TJSONStringType; out AValue: TJSONData): Boolean; overload;
    function Find(const key: TJSONStringType; out AValue: TJSONObject): Boolean; overload;
    function Find(const key: TJSONStringType; out AValue: TJSONArray): Boolean; overload;
    function Find(const key: TJSONStringType; out AValue: TJSONString): Boolean; overload;
    function Find(const key: TJSONStringType; out AValue: TJSONBoolean): Boolean; overload;
    function Find(const key: TJSONStringType; out AValue: TJSONNumber): Boolean; overload;
    { the member when it is there and of the type of ADefault }
    function Get(const AName: string): TJSONVariant; overload;
    function Get(const AName: string; ADefault: TJSONFloat): TJSONFloat; overload;
    function Get(const AName: string; ADefault: Integer): Integer; overload;
    function Get(const AName: string; ADefault: Int64): Int64; overload;
    function Get(const AName: string; ADefault: QWord): QWord; overload;
    function Get(const AName: string; ADefault: Boolean): Boolean; overload;
    function Get(const AName: string; const ADefault: TJSONStringType): TJSONStringType; overload;
    function Get(const AName: string; const ADefault: TJSONUnicodeStringType): TJSONUnicodeStringType; overload;
    function Get(const AName: string; ADefault: TJSONArray): TJSONArray; overload;
    function Get(const AName: string; ADefault: TJSONObject): TJSONObject; overload;
    procedure Clear; override;
    function Add(const AName: TJSONStringType; AValue: TJSONData): Integer; overload;
    function Add(const AName: TJSONStringType): Integer; overload;
    function Add(const AName: TJSONStringType; AValue: TJSONArray): Integer; overload;
    function Add(const AName: TJSONStringType; AValue: Integer): Integer; overload;
    function Add(const AName: TJSONStringType; AValue: Int64): Integer; overload;
    function Add(const AName: TJSONStringType; AValue: QWord): Integer; overload;
    function Add(const AName: TJSONStringType; const AValue: UnicodeString): Integer; overload;
    function Add(const AName: TJSONStringType; const AValue: string): Integer; overload;
    function Add(const AName: TJSONStringType; AValue: TJSONFloat): Integer; overload;
    function Add(const AName: TJSONStringType; AValue: Boolean): Integer; overload;
    procedure Delete(Index: Integer); overload;
    procedure Delete(const AName: string); overload;
    procedure Remove(Item: TJSONData);
    function Extract(Index: Integer): TJSONData; overload;
    function Extract(const AName: string): TJSONData; overload;
    property Names[Index: Integer]: TJSONStringType read GetNameOf;
    property Elements[AName: string]: TJSONData read GetElements write SetElements; default;
    property Types[AName: string]: TJSONType read GetTypes;
    property Nulls[AName: string]: Boolean read GetIsNullOf write SetIsNullOf;
    property Integers[AName: string]: Integer read GetIntegers write SetIntegers;
    property Int64s[AName: string]: Int64 read GetInt64s write SetInt64s;
    property LargeInts[AName: string]: Int64 read GetInt64s write SetInt64s;
    property QWords[AName: string]: QWord read GetQWords write SetQWords;
    property Floats[AName: string]: TJSONFloat read GetFloats write SetFloats;
    property Booleans[AName: string]: Boolean read GetBooleans write SetBooleans;
    property Strings[AName: string]: TJSONStringType read GetStrings write SetStrings;
    property UnicodeStrings[AName: string]: TJSONUnicodeStringType read GetUnicodeStrings write SetUnicodeStrings;
    property Arrays[AName: string]: TJSONArray read GetArrays write SetArrays;
    property Objects[AName: string]: TJSONObject read GetObjects write SetObjects;
  end;
  TJSONObjectClass = class of TJSONObject;

  TJSONParserHandler = procedure(AStream: TStream; const AUseUTF8: Boolean; out Data: TJSONData);
  TJSONStringParserHandler = procedure(const aJSON: TJSONStringType; const AUseUTF8: Boolean; out Data: TJSONData);

{ The class made for a kind of value; it must descend from the present one }
function SetJSONInstanceType(AType: TJSONInstanceType; AClass: TJSONDataClass): TJSONDataClass;
function GetJSONInstanceType(AType: TJSONInstanceType): TJSONDataClass;

function StringToJSONString(const S: TJSONStringType; Strict: Boolean = False): TJSONStringType;
function JSONStringToString(const S: TJSONStringType): TJSONStringType;
function JSONTypeName(JSONType: TJSONType): string;

function CreateJSON: TJSONNull; overload;
function CreateJSON(AValue: Boolean): TJSONBoolean; overload;
function CreateJSON(AValue: Integer): TJSONIntegerNumber; overload;
function CreateJSON(AValue: Int64): TJSONInt64Number; overload;
function CreateJSON(AValue: QWord): TJSONQWordNumber; overload;
function CreateJSON(AValue: TJSONFloat): TJSONFloatNumber; overload;
function CreateJSON(const AValue: TJSONStringType): TJSONString; overload;
function CreateJSON(const AValue: TJSONUnicodeStringType): TJSONString; overload;
function CreateJSONArray(const Data: array of const): TJSONArray;
function CreateJSONObject(const Data: array of const): TJSONObject;

function GetJSON(const JSON: TJSONStringType; const UseUTF8: Boolean = True): TJSONData; overload;
function GetJSON(const JSON: TStream; const UseUTF8: Boolean = True): TJSONData; overload;
function SetJSONParserHandler(AHandler: TJSONParserHandler): TJSONParserHandler;
function SetJSONStringParserHandler(AHandler: TJSONStringParserHandler): TJSONStringParserHandler;
function GetJSONParserHandler: TJSONParserHandler;
function GetJSONStringParserHandler: TJSONStringParserHandler;

implementation

const
  SErrCannotConvertFromNull = 'Cannot convert data from Null value';
  SErrCannotConvertToNull = 'Cannot convert data to Null value';
  SErrCannotConvertFromArray = 'Cannot convert data from array value';
  SErrCannotConvertToArray = 'Cannot convert data to array value';
  SErrCannotConvertFromObject = 'Cannot convert data from object value';
  SErrCannotConvertToObject = 'Cannot convert data to object value';
  SErrInvalidFloat = 'Invalid float value : %s';
  SErrCannotSetNotIsNull = 'IsNull cannot be set to False';
  SErrCannotAddArrayTwice = 'Adding an array object to an array twice is not allowed';
  SErrCannotAddObjectTwice = 'Adding an object to an array twice is not allowed';
  SErrUnknownTypeInConstructor = 'Unknown type in JSON%s constructor: %d';
  SErrNotJSONData = 'Cannot add object of type %s to TJSON%s';
  SErrOddNumber = 'TJSONObject must be constructed with name,value pairs';
  SErrNameMustBeString = 'TJSONObject constructor element name at pos %d is not a string';
  SErrNonexistentElement = 'Unknown object member: "%s"';
  SErrDuplicateValue = 'Duplicate object member: "%s"';
  SErrPathElementNotFound = 'Path "%s" invalid: element "%s" not found.';
  SErrWrongInstanceClass = 'Cannot set instance class: %s does not descend from %s.';
  SErrPointerNotNil = 'Cannot add non-nil pointer to JSON%s';
  SErrNoParserHandler = 'No JSON parser handler installed. Recompile your project with the jsonparser unit included';

type
  TItemEnumerator = class(TBaseJSONEnumerator)
  private
    FOf: TJSONData;
    FAt: Integer;
  public
    constructor Create(d: TJSONData);
    function GetCurrent: TJSONEnum; override;
    function MoveNext: Boolean; override;
  end;

  { a scalar enumerates once, as itself, with key '' and number 0: arrays and
    objects override GetEnumerator to walk their items }
  TSelfEnumerator = class(TBaseJSONEnumerator)
  private
    FOf: TJSONData;
    FDone: Boolean;
  public
    constructor Create(d: TJSONData);
    function GetCurrent: TJSONEnum; override;
    function MoveNext: Boolean; override;
  end;

var
  InstClass: array[TJSONInstanceType] of TJSONDataClass;
  { the class each kind must descend from: the check is against this, not
    against the class set now, or a test that installs its own subclasses can
    never put the defaults back (FPC's MinJSONInstanceTypes) }
  MinClass: array[TJSONInstanceType] of TJSONDataClass;
  Plain: TFormatSettings;   { a point, whatever the locale }
  OnParse: TJSONParserHandler;
  OnParseText: TJSONStringParserHandler;

function FloatText(v: TJSONFloat): string;
begin
  Str(v, Result);
  if (Result <> '') and (Result[1] = ' ') then System.Delete(Result, 1, 1);
end;

function TextFloat(const s: string): TJSONFloat;
var e: Integer;
begin
  Val(s, Result, e);
  if e <> 0 then raise EConvertError.CreateFmt(SErrInvalidFloat, [s]);
end;

function StringToJSONString(const S: TJSONStringType; Strict: Boolean): TJSONStringType;
var i, from: Integer; e: string;
begin
  Result := '';
  from := 1;
  for i := 1 to Length(S) do
    if (S[i] < ' ') or (S[i] = '"') or (S[i] = '\') or (Strict and (S[i] = '/')) then
    begin
      case S[i] of
        '"', '\', '/': e := '\' + S[i];
        #8: e := '\b';
        #9: e := '\t';
        #10: e := '\n';
        #12: e := '\f';
        #13: e := '\r';
      else
        e := '\u' + HexStr(Ord(S[i]), 4);
      end;
      Result := Result + Copy(S, from, i - from) + e;
      from := i + 1;
    end;
  if from = 1 then Result := S else Result := Result + Copy(S, from, Length(S));
end;

function JSONStringToString(const S: TJSONStringType): TJSONStringType;
var i, v, w: Integer;
begin
  Result := '';
  i := 1;
  while i <= Length(S) do
  begin
    if (S[i] <> '\') or (i = Length(S)) then
    begin
      Result := Result + S[i];
      Inc(i);
      Continue;
    end;
    Inc(i);
    case S[i] of
      'b': Result := Result + #8;
      't': Result := Result + #9;
      'n': Result := Result + #10;
      'f': Result := Result + #12;
      'r': Result := Result + #13;
      'u':
        begin
          v := StrToInt('$' + Copy(S, i + 1, 4));
          Inc(i, 4);
          { a surrogate pair is one character. It is combined here into its
            code point and written as UTF-8 by hand: a lone surrogate held in
            a UnicodeString is dropped while the string is UTF-8 bytes (the
            default, without PXX_WIDE_PAYLOAD), so building the pair from two
            WideChars gave '' }
          if (v >= $D800) and (v < $DC00) and (Copy(S, i + 1, 2) = '\u') and
             TryStrToInt('$' + Copy(S, i + 3, 4), w) and (w >= $DC00) and (w < $E000) then
          begin
            v := $10000 + ((v - $D800) shl 10) + (w - $DC00);
            Inc(i, 6);
          end;
          if v < $80 then
            Result := Result + Chr(v)
          else if v < $800 then
            Result := Result + Chr($C0 or (v shr 6)) + Chr($80 or (v and $3F))
          else if v < $10000 then
            Result := Result + Chr($E0 or (v shr 12)) + Chr($80 or ((v shr 6) and $3F)) +
              Chr($80 or (v and $3F))
          else
            Result := Result + Chr($F0 or (v shr 18)) + Chr($80 or ((v shr 12) and $3F)) +
              Chr($80 or ((v shr 6) and $3F)) + Chr($80 or (v and $3F));
        end;
    else
      Result := Result + S[i];
    end;
    Inc(i);
  end;
end;

function JSONTypeName(JSONType: TJSONType): string;
const Names: array[TJSONType] of string = ('jtUnknown', 'jtNumber', 'jtString', 'jtBoolean', 'jtNull', 'jtArray', 'jtObject');
begin
  Result := Names[JSONType];
end;

function SetJSONInstanceType(AType: TJSONInstanceType; AClass: TJSONDataClass): TJSONDataClass;
begin
  if AClass = nil then
    raise EJSON.CreateFmt(SErrWrongInstanceClass, ['Nil', MinClass[AType].ClassName]);
  if not AClass.InheritsFrom(MinClass[AType]) then
    raise EJSON.CreateFmt(SErrWrongInstanceClass, [AClass.ClassName, MinClass[AType].ClassName]);
  Result := InstClass[AType];
  InstClass[AType] := AClass;
end;

function GetJSONInstanceType(AType: TJSONInstanceType): TJSONDataClass;
begin
  Result := InstClass[AType];
end;

function CreateJSON: TJSONNull;
begin
  Result := TJSONNullClass(InstClass[jitNull]).Create;
end;

function CreateJSON(AValue: Boolean): TJSONBoolean;
begin
  Result := TJSONBooleanClass(InstClass[jitBoolean]).Create(AValue);
end;

function CreateJSON(AValue: Integer): TJSONIntegerNumber;
begin
  Result := TJSONIntegerNumberClass(InstClass[jitNumberInteger]).Create(AValue);
end;

function CreateJSON(AValue: Int64): TJSONInt64Number;
begin
  Result := TJSONInt64NumberClass(InstClass[jitNumberInt64]).Create(AValue);
end;

function CreateJSON(AValue: QWord): TJSONQWordNumber;
begin
  Result := TJSONQWordNumberClass(InstClass[jitNumberQWord]).Create(AValue);
end;

function CreateJSON(AValue: TJSONFloat): TJSONFloatNumber;
begin
  Result := TJSONFloatNumberClass(InstClass[jitNumberFloat]).Create(AValue);
end;

function CreateJSON(const AValue: TJSONStringType): TJSONString;
begin
  Result := TJSONStringClass(InstClass[jitString]).Create(AValue);
end;

function CreateJSON(const AValue: TJSONUnicodeStringType): TJSONString;
begin
  Result := TJSONStringClass(InstClass[jitString]).Create(UTF8Encode(AValue));
end;

function CreateJSONArray(const Data: array of const): TJSONArray;
begin
  Result := TJSONArrayClass(InstClass[jitArray]).Create(Data);
end;

function CreateJSONObject(const Data: array of const): TJSONObject;
begin
  Result := TJSONObjectClass(InstClass[jitObject]).Create(Data);
end;

function FromVarRec(const v: TVarRec; const Where: string): TJSONData;
begin
  case v.VType of
    vtInteger: Result := CreateJSON(v.VInteger);
    vtInt64: Result := CreateJSON(v.VInt64^);
    vtQWord: Result := CreateJSON(v.VQWord^);
    vtBoolean: Result := CreateJSON(v.VBoolean);
    vtExtended: Result := CreateJSON(TJSONFloat(v.VExtended^));
    vtCurrency: Result := CreateJSON(TJSONFloat(v.VCurrency^));
    vtChar: Result := CreateJSON(TJSONStringType(v.VChar));
    vtWideChar: Result := CreateJSON(UTF8Encode(UnicodeString(v.VWideChar)));
    vtString: Result := CreateJSON(TJSONStringType(v.VString^));
    vtAnsiString: Result := CreateJSON(TJSONStringType(AnsiString(v.VAnsiString)));
    vtUnicodeString: Result := CreateJSON(UTF8Encode(UnicodeString(v.VUnicodeString)));
    vtWideString: Result := CreateJSON(UTF8Encode(WideString(v.VWideString)));
    vtPChar: Result := CreateJSON(TJSONStringType(StrPas(v.VPChar)));
    vtPointer:
      if v.VPointer = nil then Result := CreateJSON
      else raise EJSON.CreateFmt(SErrPointerNotNil, [Where]);
    vtObject:
      if v.VObject = nil then Result := CreateJSON
      else if v.VObject is TJSONData then Result := TJSONData(v.VObject)
      else raise EJSON.CreateFmt(SErrNotJSONData, [v.VObject.ClassName, Where]);
  else
    raise EJSON.CreateFmt(SErrUnknownTypeInConstructor, [Where, v.VType]);
  end;
end;

function GetJSON(const JSON: TJSONStringType; const UseUTF8: Boolean): TJSONData;
var s: TStringStream;
begin
  if Assigned(OnParseText) then
  begin
    OnParseText(JSON, UseUTF8, Result);
    Exit;
  end;
  s := TStringStream.Create(JSON);
  try
    Result := GetJSON(s, UseUTF8);
  finally
    s.Free;
  end;
end;

function GetJSON(const JSON: TStream; const UseUTF8: Boolean): TJSONData;
begin
  Result := nil;
  if not Assigned(OnParse) then raise EJSON.Create(SErrNoParserHandler);
  OnParse(JSON, UseUTF8, Result);
end;

function SetJSONParserHandler(AHandler: TJSONParserHandler): TJSONParserHandler;
begin
  Result := OnParse;
  OnParse := AHandler;
end;

function SetJSONStringParserHandler(AHandler: TJSONStringParserHandler): TJSONStringParserHandler;
begin
  Result := OnParseText;
  OnParseText := AHandler;
end;

function GetJSONParserHandler: TJSONParserHandler;
begin
  Result := OnParse;
end;

function GetJSONStringParserHandler: TJSONStringParserHandler;
begin
  Result := OnParseText;
end;

constructor TItemEnumerator.Create(d: TJSONData);
begin
  inherited Create;
  FOf := d;
  FAt := -1;
end;

function TItemEnumerator.GetCurrent: TJSONEnum;
begin
  Result.KeyNum := FAt;
  if FOf is TJSONObject then Result.Key := TJSONObject(FOf).Names[FAt] else Result.Key := IntToStr(FAt);
  Result.Value := FOf.Items[FAt];
end;

function TItemEnumerator.MoveNext: Boolean;
begin
  Inc(FAt);
  Result := FAt < FOf.Count;
end;

constructor TSelfEnumerator.Create(d: TJSONData);
begin
  inherited Create;
  FOf := d;
end;

function TSelfEnumerator.GetCurrent: TJSONEnum;
begin
  Result.KeyNum := 0;
  Result.Key := '';
  Result.Value := FOf;
end;

function TSelfEnumerator.MoveNext: Boolean;
begin
  Result := not FDone;
  FDone := True;
end;

class function TJSONData.GetCompressedJSON: Boolean;
begin
  Result := FCompressedJSON;
end;

class procedure TJSONData.SetCompressedJSON(AValue: Boolean);
begin
  FCompressedJSON := AValue;
end;

function TJSONData.OwnFormat: TFormatOptions;
{ what AsJSON writes: one line, by the two class settings }
begin
  Result := AsJSONFormat;
  if FCompressedJSON then Include(Result, foSkipWhiteSpace);
  if TJSONObject.FUnquotedMemberNames then Include(Result, foDoNotQuoteMembers);
end;

class procedure TJSONData.DoError(const Msg: string);
begin
  raise EJSON.Create(Msg);
end;

class procedure TJSONData.DoError(const Fmt: string; const Args: array of const);
begin
  raise EJSON.CreateFmt(Fmt, Args);
end;

constructor TJSONData.Create;
begin
  inherited Create;
end;

class function TJSONData.JSONType: TJSONType;
begin
  Result := jtUnknown;
end;

function TJSONData.GetIsNull: Boolean;
begin
  Result := False;
end;

function TJSONData.GetAsUnicodeString: TJSONUnicodeStringType;
begin
  Result := UTF8Decode(AsString);
end;

procedure TJSONData.SetAsUnicodeString(const AValue: TJSONUnicodeStringType);
begin
  AsString := UTF8Encode(AValue);
end;

function TJSONData.GetItem(Index: Integer): TJSONData;
begin
  Result := nil;
end;

procedure TJSONData.SetItem(Index: Integer; const AValue: TJSONData);
begin
end;

function TJSONData.GetCount: Integer;
begin
  Result := 0;
end;

function TJSONData.DoFindPath(const APath: TJSONStringType; out NotFound: TJSONStringType): TJSONData;
begin
  if APath = '' then
  begin
    NotFound := '';
    Result := Self;
  end
  else
  begin
    NotFound := APath;
    Result := nil;
  end;
end;

function TJSONData.FindPath(const APath: TJSONStringType): TJSONData;
var rest: TJSONStringType;
begin
  Result := DoFindPath(APath, rest);
end;

function TJSONData.GetPath(const APath: TJSONStringType): TJSONData;
var rest: TJSONStringType;
begin
  Result := DoFindPath(APath, rest);
  if Result = nil then DoError(SErrPathElementNotFound, [APath, rest]);
end;

function TJSONData.GetEnumerator: TBaseJSONEnumerator;
begin
  Result := TSelfEnumerator.Create(Self);
end;

function TJSONData.FormatJSON(Options: TFormatOptions; IndentSize: Integer): TJSONStringType;
begin
  Result := DoFormatJSON(Options, 0, IndentSize);
end;

function TJSONData.DoFormatJSON(Options: TFormatOptions; CurrentIndent, Indent: Integer): TJSONStringType;
begin
  Result := AsJSON;
end;

procedure TJSONData.DumpJSON(S: TFPJSStream);
var t: TJSONStringType;
begin
  t := DoFormatJSON(AsCompressedJSON, 0, 0);
  if t <> '' then S.WriteBuffer(t[1], Length(t));
end;

function Margin(Options: TFormatOptions; n: Integer): string;
begin
  if foUseTabchar in Options then Result := StringOfChar(#9, n) else Result := StringOfChar(' ', n);
end;

class function TJSONNumber.JSONType: TJSONType;
begin
  Result := jtNumber;
end;

constructor TJSONIntegerNumber.Create(AValue: Integer);
begin
  inherited Create;
  FValue := AValue;
end;

class function TJSONIntegerNumber.NumberType: TJSONNumberType;
begin
  Result := ntInteger;
end;

function TJSONIntegerNumber.GetAsBoolean: Boolean;
begin
  Result := FValue <> 0;
end;

procedure TJSONIntegerNumber.SetAsBoolean(const AValue: Boolean);
begin
  FValue := Ord(AValue);
end;

function TJSONIntegerNumber.GetAsFloat: TJSONFloat;
begin
  Result := FValue;
end;

procedure TJSONIntegerNumber.SetAsFloat(const AValue: TJSONFloat);
begin
  FValue := Round(AValue);
end;

function TJSONIntegerNumber.GetAsInteger: Integer;
begin
  Result := FValue;
end;

procedure TJSONIntegerNumber.SetAsInteger(const AValue: Integer);
begin
  FValue := AValue;
end;

function TJSONIntegerNumber.GetAsInt64: Int64;
begin
  Result := FValue;
end;

procedure TJSONIntegerNumber.SetAsInt64(const AValue: Int64);
begin
  FValue := AValue;
end;

function TJSONIntegerNumber.GetAsQWord: QWord;
begin
  Result := FValue;
end;

procedure TJSONIntegerNumber.SetAsQWord(const AValue: QWord);
begin
  FValue := AValue;
end;

function TJSONIntegerNumber.GetAsJSON: TJSONStringType;
begin
  Result := AsString;
end;

function TJSONIntegerNumber.GetAsString: TJSONStringType;
begin
  Result := IntToStr(FValue);
end;

procedure TJSONIntegerNumber.SetAsString(const AValue: TJSONStringType);
begin
  FValue := StrToInt(AValue);
end;

function TJSONIntegerNumber.GetValue: TJSONVariant;
begin
  Result := FValue;
end;

procedure TJSONIntegerNumber.SetValue(const AValue: TJSONVariant);
begin
  FValue := AValue;
end;

procedure TJSONIntegerNumber.Clear;
begin
  FValue := 0;
end;

function TJSONIntegerNumber.Clone: TJSONData;
begin
  Result := TJSONIntegerNumberClass(ClassType).Create(FValue);
end;

constructor TJSONInt64Number.Create(AValue: Int64);
begin
  inherited Create;
  FValue := AValue;
end;

class function TJSONInt64Number.NumberType: TJSONNumberType;
begin
  Result := ntInt64;
end;

function TJSONInt64Number.GetAsBoolean: Boolean;
begin
  Result := FValue <> 0;
end;

procedure TJSONInt64Number.SetAsBoolean(const AValue: Boolean);
begin
  FValue := Ord(AValue);
end;

function TJSONInt64Number.GetAsFloat: TJSONFloat;
begin
  Result := FValue;
end;

procedure TJSONInt64Number.SetAsFloat(const AValue: TJSONFloat);
begin
  FValue := Round(AValue);
end;

function TJSONInt64Number.GetAsInteger: Integer;
begin
  Result := FValue;
end;

procedure TJSONInt64Number.SetAsInteger(const AValue: Integer);
begin
  FValue := AValue;
end;

function TJSONInt64Number.GetAsInt64: Int64;
begin
  Result := FValue;
end;

procedure TJSONInt64Number.SetAsInt64(const AValue: Int64);
begin
  FValue := AValue;
end;

function TJSONInt64Number.GetAsQWord: QWord;
begin
  Result := FValue;
end;

procedure TJSONInt64Number.SetAsQWord(const AValue: QWord);
begin
  FValue := AValue;
end;

function TJSONInt64Number.GetAsJSON: TJSONStringType;
begin
  Result := AsString;
end;

function TJSONInt64Number.GetAsString: TJSONStringType;
begin
  Result := IntToStr(FValue);
end;

procedure TJSONInt64Number.SetAsString(const AValue: TJSONStringType);
begin
  FValue := StrToInt64(AValue);
end;

function TJSONInt64Number.GetValue: TJSONVariant;
begin
  Result := FValue;
end;

procedure TJSONInt64Number.SetValue(const AValue: TJSONVariant);
begin
  FValue := AValue;
end;

procedure TJSONInt64Number.Clear;
begin
  FValue := 0;
end;

function TJSONInt64Number.Clone: TJSONData;
begin
  Result := TJSONInt64NumberClass(ClassType).Create(FValue);
end;

constructor TJSONQWordNumber.Create(AValue: QWord);
begin
  inherited Create;
  FValue := AValue;
end;

class function TJSONQWordNumber.NumberType: TJSONNumberType;
begin
  Result := ntQWord;
end;

function TJSONQWordNumber.GetAsBoolean: Boolean;
begin
  Result := FValue <> 0;
end;

procedure TJSONQWordNumber.SetAsBoolean(const AValue: Boolean);
begin
  FValue := Ord(AValue);
end;

function TJSONQWordNumber.GetAsFloat: TJSONFloat;
begin
  Result := FValue;
end;

procedure TJSONQWordNumber.SetAsFloat(const AValue: TJSONFloat);
begin
  FValue := Round(AValue);
end;

function TJSONQWordNumber.GetAsInteger: Integer;
begin
  Result := FValue;
end;

procedure TJSONQWordNumber.SetAsInteger(const AValue: Integer);
begin
  FValue := AValue;
end;

function TJSONQWordNumber.GetAsInt64: Int64;
begin
  Result := FValue;
end;

procedure TJSONQWordNumber.SetAsInt64(const AValue: Int64);
begin
  FValue := AValue;
end;

function TJSONQWordNumber.GetAsQWord: QWord;
begin
  Result := FValue;
end;

procedure TJSONQWordNumber.SetAsQWord(const AValue: QWord);
begin
  FValue := AValue;
end;

function TJSONQWordNumber.GetAsJSON: TJSONStringType;
begin
  Result := AsString;
end;

function TJSONQWordNumber.GetAsString: TJSONStringType;
begin
  Result := IntToStr(FValue);
end;

procedure TJSONQWordNumber.SetAsString(const AValue: TJSONStringType);
begin
  FValue := StrToQWord(AValue);
end;

function TJSONQWordNumber.GetValue: TJSONVariant;
begin
  Result := FValue;
end;

procedure TJSONQWordNumber.SetValue(const AValue: TJSONVariant);
begin
  FValue := AValue;
end;

procedure TJSONQWordNumber.Clear;
begin
  FValue := 0;
end;

function TJSONQWordNumber.Clone: TJSONData;
begin
  Result := TJSONQWordNumberClass(ClassType).Create(FValue);
end;

constructor TJSONFloatNumber.Create(AValue: TJSONFloat);
begin
  inherited Create;
  FValue := AValue;
end;

class function TJSONFloatNumber.NumberType: TJSONNumberType;
begin
  Result := ntFloat;
end;

function TJSONFloatNumber.GetAsBoolean: Boolean;
begin
  Result := FValue <> 0;
end;

procedure TJSONFloatNumber.SetAsBoolean(const AValue: Boolean);
begin
  FValue := Ord(AValue);
end;

function TJSONFloatNumber.GetAsFloat: TJSONFloat;
begin
  Result := FValue;
end;

procedure TJSONFloatNumber.SetAsFloat(const AValue: TJSONFloat);
begin
  FValue := AValue;
end;

function TJSONFloatNumber.GetAsInteger: Integer;
begin
  Result := Round(FValue);
end;

procedure TJSONFloatNumber.SetAsInteger(const AValue: Integer);
begin
  FValue := AValue;
end;

function TJSONFloatNumber.GetAsInt64: Int64;
begin
  Result := Round(FValue);
end;

procedure TJSONFloatNumber.SetAsInt64(const AValue: Int64);
begin
  FValue := AValue;
end;

function TJSONFloatNumber.GetAsQWord: QWord;
begin
  Result := Round(FValue);
end;

procedure TJSONFloatNumber.SetAsQWord(const AValue: QWord);
begin
  FValue := AValue;
end;

function TJSONFloatNumber.GetAsJSON: TJSONStringType;
begin
  Result := AsString;
end;

function TJSONFloatNumber.GetAsString: TJSONStringType;
begin
  Result := FloatText(FValue);
end;

procedure TJSONFloatNumber.SetAsString(const AValue: TJSONStringType);
begin
  FValue := TextFloat(AValue);
end;

function TJSONFloatNumber.GetValue: TJSONVariant;
begin
  Result := FValue;
end;

procedure TJSONFloatNumber.SetValue(const AValue: TJSONVariant);
begin
  FValue := AValue;
end;

procedure TJSONFloatNumber.Clear;
begin
  FValue := 0;
end;

function TJSONFloatNumber.Clone: TJSONData;
begin
  Result := TJSONFloatNumberClass(ClassType).Create(FValue);
end;

constructor TJSONString.Create(const AValue: TJSONStringType);
begin
  inherited Create;
  FValue := AValue;
end;

class function TJSONString.JSONType: TJSONType;
begin
  Result := jtString;
end;

function TJSONString.GetAsBoolean: Boolean;
begin
  Result := StrToBool(FValue);
end;

procedure TJSONString.SetAsBoolean(const AValue: Boolean);
begin
  FValue := BoolToStr(AValue);
end;

function TJSONString.GetAsFloat: TJSONFloat;
begin
  Result := TextFloat(FValue);
end;

procedure TJSONString.SetAsFloat(const AValue: TJSONFloat);
begin
  FValue := FloatToStr(AValue, Plain);
end;

function TJSONString.GetAsInteger: Integer;
begin
  Result := StrToInt(FValue);
end;

procedure TJSONString.SetAsInteger(const AValue: Integer);
begin
  FValue := IntToStr(AValue);
end;

function TJSONString.GetAsInt64: Int64;
begin
  Result := StrToInt64(FValue);
end;

procedure TJSONString.SetAsInt64(const AValue: Int64);
begin
  FValue := IntToStr(AValue);
end;

function TJSONString.GetAsQWord: QWord;
begin
  Result := StrToQWord(FValue);
end;

procedure TJSONString.SetAsQWord(const AValue: QWord);
begin
  FValue := IntToStr(AValue);
end;

function TJSONString.GetAsJSON: TJSONStringType;
begin
  Result := '"' + StringToJSONString(FValue, StrictEscaping) + '"';
end;

function TJSONString.GetAsString: TJSONStringType;
begin
  Result := FValue;
end;

procedure TJSONString.SetAsString(const AValue: TJSONStringType);
begin
  FValue := AValue;
end;

function TJSONString.GetValue: TJSONVariant;
begin
  Result := FValue;
end;

procedure TJSONString.SetValue(const AValue: TJSONVariant);
begin
  FValue := AValue;
end;

procedure TJSONString.Clear;
begin
  FValue := '';
end;

function TJSONString.Clone: TJSONData;
begin
  Result := TJSONStringClass(ClassType).Create(FValue);
end;

constructor TJSONBoolean.Create(AValue: Boolean);
begin
  inherited Create;
  FValue := AValue;
end;

class function TJSONBoolean.JSONType: TJSONType;
begin
  Result := jtBoolean;
end;

function TJSONBoolean.GetAsBoolean: Boolean;
begin
  Result := FValue;
end;

procedure TJSONBoolean.SetAsBoolean(const AValue: Boolean);
begin
  FValue := AValue;
end;

function TJSONBoolean.GetAsFloat: TJSONFloat;
begin
  Result := Ord(FValue);
end;

procedure TJSONBoolean.SetAsFloat(const AValue: TJSONFloat);
begin
  FValue := AValue <> 0;
end;

function TJSONBoolean.GetAsInteger: Integer;
begin
  Result := Ord(FValue);
end;

procedure TJSONBoolean.SetAsInteger(const AValue: Integer);
begin
  FValue := AValue <> 0;
end;

function TJSONBoolean.GetAsInt64: Int64;
begin
  Result := Ord(FValue);
end;

procedure TJSONBoolean.SetAsInt64(const AValue: Int64);
begin
  FValue := AValue <> 0;
end;

function TJSONBoolean.GetAsQWord: QWord;
begin
  Result := Ord(FValue);
end;

procedure TJSONBoolean.SetAsQWord(const AValue: QWord);
begin
  FValue := AValue <> 0;
end;

function TJSONBoolean.GetAsJSON: TJSONStringType;
begin
  if FValue then Result := 'true' else Result := 'false';
end;

function TJSONBoolean.GetAsString: TJSONStringType;
begin
  Result := BoolToStr(FValue, True);
end;

procedure TJSONBoolean.SetAsString(const AValue: TJSONStringType);
begin
  FValue := StrToBool(AValue);
end;

function TJSONBoolean.GetValue: TJSONVariant;
begin
  Result := FValue;
end;

procedure TJSONBoolean.SetValue(const AValue: TJSONVariant);
begin
  FValue := AValue;
end;

procedure TJSONBoolean.Clear;
begin
  FValue := False;
end;

function TJSONBoolean.Clone: TJSONData;
begin
  Result := TJSONBooleanClass(ClassType).Create(FValue);
end;

class function TJSONNull.JSONType: TJSONType;
begin
  Result := jtNull;
end;

function TJSONNull.GetAsBoolean: Boolean;
begin
  raise EJSON.Create(SErrCannotConvertFromNull);
end;

procedure TJSONNull.SetAsBoolean(const AValue: Boolean);
begin
  raise EJSON.Create(SErrCannotConvertToNull);
end;

function TJSONNull.GetAsFloat: TJSONFloat;
begin
  raise EJSON.Create(SErrCannotConvertFromNull);
end;

procedure TJSONNull.SetAsFloat(const AValue: TJSONFloat);
begin
  raise EJSON.Create(SErrCannotConvertToNull);
end;

function TJSONNull.GetAsInteger: Integer;
begin
  raise EJSON.Create(SErrCannotConvertFromNull);
end;

procedure TJSONNull.SetAsInteger(const AValue: Integer);
begin
  raise EJSON.Create(SErrCannotConvertToNull);
end;

function TJSONNull.GetAsInt64: Int64;
begin
  raise EJSON.Create(SErrCannotConvertFromNull);
end;

procedure TJSONNull.SetAsInt64(const AValue: Int64);
begin
  raise EJSON.Create(SErrCannotConvertToNull);
end;

function TJSONNull.GetAsQWord: QWord;
begin
  raise EJSON.Create(SErrCannotConvertFromNull);
end;

procedure TJSONNull.SetAsQWord(const AValue: QWord);
begin
  raise EJSON.Create(SErrCannotConvertToNull);
end;

function TJSONNull.GetAsJSON: TJSONStringType;
begin
  Result := 'null';
end;

function TJSONNull.GetAsString: TJSONStringType;
begin
  raise EJSON.Create(SErrCannotConvertFromNull);
end;

procedure TJSONNull.SetAsString(const AValue: TJSONStringType);
begin
  raise EJSON.Create(SErrCannotConvertToNull);
end;

function TJSONNull.GetValue: TJSONVariant;
begin
  Result := Variants.Null;
end;

procedure TJSONNull.SetValue(const AValue: TJSONVariant);
begin
  if not VarIsNull(AValue) then raise EJSON.Create(SErrCannotConvertToNull);
end;

procedure TJSONNull.Clear;
begin
end;

function TJSONNull.Clone: TJSONData;
begin
  Result := TJSONNullClass(ClassType).Create;
end;

function TJSONNull.GetIsNull: Boolean;
begin
  Result := True;
end;

{ TJSONArray }

constructor TJSONArray.Create;
begin
  inherited Create;
  FList := TFPList.Create;
end;

constructor TJSONArray.Create(const Elements: array of const);
var i: Integer;
begin
  Create;
  for i := Low(Elements) to High(Elements) do Add(FromVarRec(Elements[i], 'Array'));
end;

destructor TJSONArray.Destroy;
begin
  if FList <> nil then Clear;
  FList.Free;
  inherited Destroy;
end;

class function TJSONArray.JSONType: TJSONType;
begin
  Result := jtArray;
end;

function TJSONArray.GetAsBoolean: Boolean;
begin
  raise EJSON.Create(SErrCannotConvertFromArray);
end;

procedure TJSONArray.SetAsBoolean(const AValue: Boolean);
begin
  raise EJSON.Create(SErrCannotConvertToArray);
end;

function TJSONArray.GetAsFloat: TJSONFloat;
begin
  raise EJSON.Create(SErrCannotConvertFromArray);
end;

procedure TJSONArray.SetAsFloat(const AValue: TJSONFloat);
begin
  raise EJSON.Create(SErrCannotConvertToArray);
end;

function TJSONArray.GetAsInteger: Integer;
begin
  raise EJSON.Create(SErrCannotConvertFromArray);
end;

procedure TJSONArray.SetAsInteger(const AValue: Integer);
begin
  raise EJSON.Create(SErrCannotConvertToArray);
end;

function TJSONArray.GetAsInt64: Int64;
begin
  raise EJSON.Create(SErrCannotConvertFromArray);
end;

procedure TJSONArray.SetAsInt64(const AValue: Int64);
begin
  raise EJSON.Create(SErrCannotConvertToArray);
end;

function TJSONArray.GetAsQWord: QWord;
begin
  raise EJSON.Create(SErrCannotConvertFromArray);
end;

procedure TJSONArray.SetAsQWord(const AValue: QWord);
begin
  raise EJSON.Create(SErrCannotConvertToArray);
end;

function TJSONArray.GetAsJSON: TJSONStringType;
begin
  Result := DoFormatJSON(OwnFormat, 0, 0);
end;

function TJSONArray.GetAsString: TJSONStringType;
begin
  raise EJSON.Create(SErrCannotConvertFromArray);
end;

procedure TJSONArray.SetAsString(const AValue: TJSONStringType);
begin
  raise EJSON.Create(SErrCannotConvertToArray);
end;

function TJSONArray.GetValue: TJSONVariant;
begin
  raise EJSON.Create(SErrCannotConvertFromArray);
end;

procedure TJSONArray.SetValue(const AValue: TJSONVariant);
begin
  raise EJSON.Create(SErrCannotConvertToArray);
end;

function TJSONArray.GetIntegers(Index: Integer): Integer;
begin
  Result := Items[Index].AsInteger;
end;

procedure TJSONArray.SetIntegers(Index: Integer; const AValue: Integer);
begin
  SetItem(Index, CreateJSON(AValue));
end;

function TJSONArray.GetInt64s(Index: Integer): Int64;
begin
  Result := Items[Index].AsInt64;
end;

procedure TJSONArray.SetInt64s(Index: Integer; const AValue: Int64);
begin
  SetItem(Index, CreateJSON(AValue));
end;

function TJSONArray.GetQWords(Index: Integer): QWord;
begin
  Result := Items[Index].AsQWord;
end;

procedure TJSONArray.SetQWords(Index: Integer; const AValue: QWord);
begin
  SetItem(Index, CreateJSON(AValue));
end;

function TJSONArray.GetFloats(Index: Integer): TJSONFloat;
begin
  Result := Items[Index].AsFloat;
end;

procedure TJSONArray.SetFloats(Index: Integer; const AValue: TJSONFloat);
begin
  SetItem(Index, CreateJSON(AValue));
end;

function TJSONArray.GetBooleans(Index: Integer): Boolean;
begin
  Result := Items[Index].AsBoolean;
end;

procedure TJSONArray.SetBooleans(Index: Integer; const AValue: Boolean);
begin
  SetItem(Index, CreateJSON(AValue));
end;

function TJSONArray.GetStrings(Index: Integer): TJSONStringType;
begin
  Result := Items[Index].AsString;
end;

procedure TJSONArray.SetStrings(Index: Integer; const AValue: TJSONStringType);
begin
  SetItem(Index, CreateJSON(AValue));
end;

function TJSONArray.GetUnicodeStrings(Index: Integer): TJSONUnicodeStringType;
begin
  Result := Items[Index].AsUnicodeString;
end;

procedure TJSONArray.SetUnicodeStrings(Index: Integer; const AValue: TJSONUnicodeStringType);
begin
  SetItem(Index, CreateJSON(AValue));
end;

function TJSONArray.GetArrays(Index: Integer): TJSONArray;
begin
  Result := Items[Index] as TJSONArray;
end;

procedure TJSONArray.SetArrays(Index: Integer; const AValue: TJSONArray);
begin
  SetItem(Index, AValue);
end;

function TJSONArray.GetObjects(Index: Integer): TJSONObject;
begin
  Result := Items[Index] as TJSONObject;
end;

procedure TJSONArray.SetObjects(Index: Integer; const AValue: TJSONObject);
begin
  SetItem(Index, AValue);
end;

function TJSONArray.GetNulls(Index: Integer): Boolean;
begin
  Result := Items[Index].IsNull;
end;

function TJSONArray.GetTypes(Index: Integer): TJSONType;
begin
  Result := Items[Index].JSONType;
end;

function TJSONArray.GetCount: Integer;
begin
  Result := FList.Count;
end;

function TJSONArray.GetItem(Index: Integer): TJSONData;
begin
  Result := TJSONData(FList[Index]);
end;

procedure TJSONArray.SetItem(Index: Integer; const AValue: TJSONData);
var old: TJSONData;
begin
  if Index = Count then
  begin
    FList.Add(AValue);
    Exit;
  end;
  old := TJSONData(FList[Index]);
  if old = AValue then Exit;
  FList[Index] := AValue;
  old.Free;
end;

function TJSONArray.DoFindPath(const APath: TJSONStringType; out NotFound: TJSONStringType): TJSONData;
var i, e: Integer;
begin
  if (APath = '') or (APath[1] <> '[') then Exit(inherited DoFindPath(APath, NotFound));
  Result := nil;
  NotFound := APath;
  e := Pos(']', APath);
  if (e = 0) or not TryStrToInt(Copy(APath, 2, e - 2), i) then Exit;
  if (i < 0) or (i >= Count) then
  begin
    NotFound := Copy(APath, 1, e);
    Exit;
  end;
  Result := Items[i].DoFindPath(Copy(APath, e + 1, Length(APath)), NotFound);
end;

function TJSONArray.DoFormatJSON(Options: TFormatOptions; CurrentIndent, Indent: Integer): TJSONStringType;
var i: Integer; m: string; lines: Boolean;
begin
  lines := not (foSingleLineArray in Options);
  Result := '[';
  if lines then
  begin
    Result := Result + LineEnding;
    m := Margin(Options, CurrentIndent + Indent);
  end;
  for i := 0 to Count - 1 do
  begin
    if lines then Result := Result + m;
    if Items[i] = nil then Result := Result + 'null'
    else Result := Result + Items[i].DoFormatJSON(Options, CurrentIndent + Indent, Indent);
    if i < Count - 1 then
      if lines or (foSkipWhiteSpace in Options) then Result := Result + ',' else Result := Result + ', ';
    if lines then Result := Result + LineEnding;
  end;
  if lines then Result := Result + Margin(Options, CurrentIndent);
  Result := Result + ']';
end;

function TJSONArray.Clone: TJSONData;
var i: Integer; a: TJSONArray;
begin
  a := TJSONArrayClass(ClassType).Create;
  for i := 0 to Count - 1 do a.Add(Items[i].Clone);
  Result := a;
end;

procedure TJSONArray.Iterate(Iterator: TJSONArrayIterator; Data: TObject);
var i: Integer; go: Boolean;
begin
  go := True;
  i := 0;
  while go and (i < Count) do
  begin
    Iterator(Items[i], Data, go);
    Inc(i);
  end;
end;

function TJSONArray.IndexOf(obj: TJSONData): Integer;
begin
  Result := FList.IndexOf(obj);
end;

function TJSONArray.GetEnumerator: TBaseJSONEnumerator;
begin
  Result := TItemEnumerator.Create(Self);
end;

procedure TJSONArray.Clear;
var i: Integer;
begin
  for i := 0 to FList.Count - 1 do TJSONData(FList[i]).Free;
  FList.Clear;
end;

procedure TJSONArray.Take(Item: TJSONData);
begin
  if (Item is TJSONArray) and (IndexOf(Item) >= 0) then DoError(SErrCannotAddArrayTwice);
  if (Item is TJSONObject) and (IndexOf(Item) >= 0) then DoError(SErrCannotAddObjectTwice);
end;

function TJSONArray.Add(Item: TJSONData): Integer;
begin
  Result := FList.Add(Item);
end;

function TJSONArray.Add: Integer;
begin
  Result := Add(TJSONData(CreateJSON));
end;

function TJSONArray.Add(AnArray: TJSONArray): Integer;
begin
  Take(AnArray);
  Result := Add(TJSONData(AnArray));
end;

function TJSONArray.Add(AnObject: TJSONObject): Integer;
begin
  Take(AnObject);
  Result := Add(TJSONData(AnObject));
end;

function TJSONArray.Add(AValue: Integer): Integer;
begin
  Result := Add(TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer; AValue: Integer);
begin
  Insert(Index, TJSONData(CreateJSON(AValue)));
end;

function TJSONArray.Add(AValue: Int64): Integer;
begin
  Result := Add(TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer; AValue: Int64);
begin
  Insert(Index, TJSONData(CreateJSON(AValue)));
end;

function TJSONArray.Add(AValue: QWord): Integer;
begin
  Result := Add(TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer; AValue: QWord);
begin
  Insert(Index, TJSONData(CreateJSON(AValue)));
end;

function TJSONArray.Add(const AValue: UnicodeString): Integer;
begin
  Result := Add(TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer; const AValue: UnicodeString);
begin
  Insert(Index, TJSONData(CreateJSON(AValue)));
end;

function TJSONArray.Add(const AValue: string): Integer;
begin
  Result := Add(TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer; const AValue: string);
begin
  Insert(Index, TJSONData(CreateJSON(AValue)));
end;

function TJSONArray.Add(AValue: TJSONFloat): Integer;
begin
  Result := Add(TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer; AValue: TJSONFloat);
begin
  Insert(Index, TJSONData(CreateJSON(AValue)));
end;

function TJSONArray.Add(AValue: Boolean): Integer;
begin
  Result := Add(TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer; AValue: Boolean);
begin
  Insert(Index, TJSONData(CreateJSON(AValue)));
end;

procedure TJSONArray.Insert(Index: Integer);
begin
  Insert(Index, TJSONData(CreateJSON));
end;

procedure TJSONArray.Insert(Index: Integer; Item: TJSONData);
begin
  FList.Insert(Index, Item);
end;

procedure TJSONArray.Insert(Index: Integer; AnArray: TJSONArray);
begin
  Take(AnArray);
  Insert(Index, TJSONData(AnArray));
end;

procedure TJSONArray.Insert(Index: Integer; AnObject: TJSONObject);
begin
  Take(AnObject);
  Insert(Index, TJSONData(AnObject));
end;

procedure TJSONArray.Delete(Index: Integer);
begin
  Extract(Index).Free;
end;

function TJSONArray.Extract(Index: Integer): TJSONData;
begin
  Result := Items[Index];
  FList.Delete(Index);
end;

function TJSONArray.Extract(Item: TJSONData): TJSONData;
var i: Integer;
begin
  i := IndexOf(Item);
  if i < 0 then Result := nil else Result := Extract(i);
end;

procedure TJSONArray.Remove(Item: TJSONData);
begin
  Extract(Item).Free;
end;

procedure TJSONArray.Exchange(Index1, Index2: Integer);
begin
  FList.Exchange(Index1, Index2);
end;

procedure TJSONArray.Move(CurIndex, NewIndex: Integer);
begin
  FList.Move(CurIndex, NewIndex);
end;

procedure TJSONArray.Sort(Compare: TListSortCompare);
begin
  FList.Sort(Compare);
end;

{ TJSONObject }

constructor TJSONObject.Create;
begin
  inherited Create;
end;

constructor TJSONObject.Create(const Elements: array of const);
var i: Integer; n: TJSONStringType;
begin
  Create;
  if Odd(Length(Elements)) then DoError(SErrOddNumber);
  i := Low(Elements);
  while i < High(Elements) do
  begin
    case Elements[i].VType of
      vtChar: n := Elements[i].VChar;
      vtString: n := Elements[i].VString^;
      vtAnsiString: n := AnsiString(Elements[i].VAnsiString);
      vtPChar: n := StrPas(Elements[i].VPChar);
      vtUnicodeString: n := UTF8Encode(UnicodeString(Elements[i].VUnicodeString));
    else
      DoError(SErrNameMustBeString, [i + 1]);
    end;
    if n = '' then DoError(SErrNameMustBeString, [i + 1]);
    Add(n, FromVarRec(Elements[i + 1], 'Object'));
    Inc(i, 2);
  end;
end;

destructor TJSONObject.Destroy;
begin
  Clear;
  inherited Destroy;
end;

class function TJSONObject.JSONType: TJSONType;
begin
  Result := jtObject;
end;

class function TJSONObject.GetUnquotedMemberNames: Boolean;
begin
  Result := FUnquotedMemberNames;
end;

class procedure TJSONObject.SetUnquotedMemberNames(AValue: Boolean);
begin
  FUnquotedMemberNames := AValue;
end;

function TJSONObject.GetAsBoolean: Boolean;
begin
  raise EJSON.Create(SErrCannotConvertFromObject);
end;

procedure TJSONObject.SetAsBoolean(const AValue: Boolean);
begin
  raise EJSON.Create(SErrCannotConvertToObject);
end;

function TJSONObject.GetAsFloat: TJSONFloat;
begin
  raise EJSON.Create(SErrCannotConvertFromObject);
end;

procedure TJSONObject.SetAsFloat(const AValue: TJSONFloat);
begin
  raise EJSON.Create(SErrCannotConvertToObject);
end;

function TJSONObject.GetAsInteger: Integer;
begin
  raise EJSON.Create(SErrCannotConvertFromObject);
end;

procedure TJSONObject.SetAsInteger(const AValue: Integer);
begin
  raise EJSON.Create(SErrCannotConvertToObject);
end;

function TJSONObject.GetAsInt64: Int64;
begin
  raise EJSON.Create(SErrCannotConvertFromObject);
end;

procedure TJSONObject.SetAsInt64(const AValue: Int64);
begin
  raise EJSON.Create(SErrCannotConvertToObject);
end;

function TJSONObject.GetAsQWord: QWord;
begin
  raise EJSON.Create(SErrCannotConvertFromObject);
end;

procedure TJSONObject.SetAsQWord(const AValue: QWord);
begin
  raise EJSON.Create(SErrCannotConvertToObject);
end;

function TJSONObject.GetAsJSON: TJSONStringType;
begin
  Result := DoFormatJSON(OwnFormat, 0, 0);
end;

function TJSONObject.GetAsString: TJSONStringType;
begin
  raise EJSON.Create(SErrCannotConvertFromObject);
end;

procedure TJSONObject.SetAsString(const AValue: TJSONStringType);
begin
  raise EJSON.Create(SErrCannotConvertToObject);
end;

function TJSONObject.GetValue: TJSONVariant;
begin
  raise EJSON.Create(SErrCannotConvertFromObject);
end;

procedure TJSONObject.SetValue(const AValue: TJSONVariant);
begin
  raise EJSON.Create(SErrCannotConvertToObject);
end;

function TJSONObject.GetIntegers(const AName: string): Integer;
begin
  Result := GetElements(AName).AsInteger;
end;

procedure TJSONObject.SetIntegers(const AName: string; const AValue: Integer);
begin
  SetElements(AName, CreateJSON(AValue));
end;

function TJSONObject.GetInt64s(const AName: string): Int64;
begin
  Result := GetElements(AName).AsInt64;
end;

procedure TJSONObject.SetInt64s(const AName: string; const AValue: Int64);
begin
  SetElements(AName, CreateJSON(AValue));
end;

function TJSONObject.GetQWords(const AName: string): QWord;
begin
  Result := GetElements(AName).AsQWord;
end;

procedure TJSONObject.SetQWords(const AName: string; const AValue: QWord);
begin
  SetElements(AName, CreateJSON(AValue));
end;

function TJSONObject.GetFloats(const AName: string): TJSONFloat;
begin
  Result := GetElements(AName).AsFloat;
end;

procedure TJSONObject.SetFloats(const AName: string; const AValue: TJSONFloat);
begin
  SetElements(AName, CreateJSON(AValue));
end;

function TJSONObject.GetBooleans(const AName: string): Boolean;
begin
  Result := GetElements(AName).AsBoolean;
end;

procedure TJSONObject.SetBooleans(const AName: string; const AValue: Boolean);
begin
  SetElements(AName, CreateJSON(AValue));
end;

function TJSONObject.GetStrings(const AName: string): TJSONStringType;
begin
  Result := GetElements(AName).AsString;
end;

procedure TJSONObject.SetStrings(const AName: string; const AValue: TJSONStringType);
begin
  SetElements(AName, CreateJSON(AValue));
end;

function TJSONObject.GetUnicodeStrings(const AName: string): TJSONUnicodeStringType;
begin
  Result := GetElements(AName).AsUnicodeString;
end;

procedure TJSONObject.SetUnicodeStrings(const AName: string; const AValue: TJSONUnicodeStringType);
begin
  SetElements(AName, CreateJSON(AValue));
end;

function TJSONObject.GetArrays(const AName: string): TJSONArray;
begin
  Result := GetElements(AName) as TJSONArray;
end;

procedure TJSONObject.SetArrays(const AName: string; const AValue: TJSONArray);
begin
  SetElements(AName, AValue);
end;

function TJSONObject.GetObjects(const AName: string): TJSONObject;
begin
  Result := GetElements(AName) as TJSONObject;
end;

procedure TJSONObject.SetObjects(const AName: string; const AValue: TJSONObject);
begin
  SetElements(AName, AValue);
end;

{$push}{$Q-}{$R-}
function TJSONObject.SlotOf(const AName: TJSONStringType): Integer;
{ the slot that holds the name, or the free one where it goes }
var h: LongWord; i: Integer;
begin
  h := 5381;
  for i := 1 to Length(AName) do h := (h shl 5) + h + Ord(AName[i]);
  Result := (h xor (h shr 15)) and LongWord(High(FSlots));
  while (FSlots[Result] <> 0) and (FNames[FSlots[Result] - 1] <> AName) do
    Result := (Result + 1) and High(FSlots);
end;
{$pop}

procedure TJSONObject.MakeSlots;
var i, n: Integer;
begin
  n := 16;
  while n < Length(FNames) * 2 do n := n * 2;
  SetLength(FSlots, 0);
  SetLength(FSlots, n);
  for i := 0 to FCount - 1 do FSlots[SlotOf(FNames[i])] := i + 1;
end;

function TJSONObject.IndexOfName(const AName: TJSONStringType; CaseInsensitive: Boolean): Integer;
begin
  if (FCount > 8) then
  begin
    if Length(FSlots) = 0 then MakeSlots;
    Result := FSlots[SlotOf(AName)] - 1;
  end
  else
  begin
    Result := FCount - 1;
    while (Result >= 0) and (FNames[Result] <> AName) do Dec(Result);
  end;
  if (Result < 0) and CaseInsensitive then
  begin
    Result := FCount - 1;
    while (Result >= 0) and not SameText(FNames[Result], AName) do Dec(Result);
  end;
end;

procedure TJSONObject.CheckIndex(Index: Integer);
begin
  if (Index < 0) or (Index >= FCount) then
    raise EListError.CreateFmt('List index (%d) out of bounds', [Index]);
end;

procedure TJSONObject.Drop(Index: Integer);
var i: Integer;
begin
  for i := Index to FCount - 2 do
  begin
    FNames[i] := FNames[i + 1];
    FItems[i] := FItems[i + 1];
  end;
  Dec(FCount);
  FNames[FCount] := '';
  FItems[FCount] := nil;
  SetLength(FSlots, 0);
end;

function TJSONObject.GetCount: Integer;
begin
  Result := FCount;
end;

function TJSONObject.GetItem(Index: Integer): TJSONData;
begin
  CheckIndex(Index);
  Result := FItems[Index];
end;

procedure TJSONObject.SetItem(Index: Integer; const AValue: TJSONData);
var old: TJSONData;
begin
  CheckIndex(Index);
  old := FItems[Index];
  if old = AValue then Exit;
  FItems[Index] := AValue;
  old.Free;
end;

function TJSONObject.GetNameOf(Index: Integer): TJSONStringType;
begin
  CheckIndex(Index);
  Result := FNames[Index];
end;

function TJSONObject.GetElements(const AName: string): TJSONData;
var i: Integer;
begin
  i := IndexOfName(AName);
  if i < 0 then DoError(SErrNonexistentElement, [AName]);
  Result := FItems[i];
end;

procedure TJSONObject.SetElements(const AName: string; const AValue: TJSONData);
var i: Integer;
begin
  i := IndexOfName(AName);
  if i < 0 then Add(AName, AValue) else SetItem(i, AValue);
end;

function TJSONObject.GetIsNullOf(const AName: string): Boolean;
begin
  Result := GetElements(AName).IsNull;
end;

procedure TJSONObject.SetIsNullOf(const AName: string; const AValue: Boolean);
begin
  if not AValue then DoError(SErrCannotSetNotIsNull);
  SetElements(AName, CreateJSON);
end;

function TJSONObject.GetTypes(const AName: string): TJSONType;
begin
  Result := GetElements(AName).JSONType;
end;

function TJSONObject.DoFindPath(const APath: TJSONStringType; out NotFound: TJSONStringType): TJSONData;
var p, from, i: Integer; d: TJSONData;
begin
  { any run of leading dots is one separator, and a path of dots alone names
    the object itself }
  from := 1;
  while (from <= Length(APath)) and (APath[from] = '.') do Inc(from);
  if from > Length(APath) then Exit(inherited DoFindPath('', NotFound));
  p := from;
  while (p <= Length(APath)) and not (APath[p] in ['.', '[']) do Inc(p);
  i := IndexOfName(Copy(APath, from, p - from));
  d := nil;
  if i >= 0 then d := FItems[i];
  if d = nil then
  begin
    NotFound := Copy(APath, from, p - from + 1);
    Exit(nil);
  end;
  { the separator goes to the child with the rest, so `a.` on a scalar is nil,
    not the scalar }
  Result := d.DoFindPath(Copy(APath, p, Length(APath)), NotFound);
end;

function TJSONObject.DoFormatJSON(Options: TFormatOptions; CurrentIndent, Indent: Integer): TJSONStringType;
var i: Integer; m, q, colon: string; lines, tight: Boolean;
begin
  if FCount = 0 then Exit('{}');
  lines := not (foSingleLineObject in Options);
  tight := foSkipWhiteSpace in Options;
  if foDoNotQuoteMembers in Options then q := '' else q := '"';
  colon := ' : ';
  if tight then
    if foSkipWhiteSpaceOnlyLeading in Options then colon := ': ' else colon := ':';
  m := Margin(Options, CurrentIndent + Indent);
  if lines then Result := '{' + LineEnding
  else if tight then Result := '{'
  else Result := '{ ';
  for i := 0 to FCount - 1 do
  begin
    if lines then Result := Result + m;
    Result := Result + q + StringToJSONString(FNames[i]) + q + colon;
    if FItems[i] = nil then Result := Result + 'null'
    else Result := Result + FItems[i].DoFormatJSON(Options, CurrentIndent + Indent, Indent);
    if i < FCount - 1 then
      if lines or tight then Result := Result + ',' else Result := Result + ', ';
    if lines then Result := Result + LineEnding;
  end;
  if lines then Result := Result + Margin(Options, CurrentIndent)
  else if not tight then Result := Result + ' ';
  Result := Result + '}';
end;

function TJSONObject.Clone: TJSONData;
var i: Integer; o: TJSONObject;
begin
  o := TJSONObjectClass(ClassType).Create;
  for i := 0 to FCount - 1 do o.Add(FNames[i], FItems[i].Clone);
  Result := o;
end;

function TJSONObject.GetEnumerator: TBaseJSONEnumerator;
begin
  Result := TItemEnumerator.Create(Self);
end;

procedure TJSONObject.Iterate(Iterator: TJSONObjectIterator; Data: TObject);
var i: Integer; go: Boolean;
begin
  go := True;
  i := 0;
  while go and (i < FCount) do
  begin
    Iterator(FNames[i], FItems[i], Data, go);
    Inc(i);
  end;
end;

function TJSONObject.IndexOf(Item: TJSONData): Integer;
begin
  Result := FCount - 1;
  while (Result >= 0) and (FItems[Result] <> Item) do Dec(Result);
end;

function TJSONObject.Find(const AName: string): TJSONData;
var i: Integer;
begin
  i := IndexOfName(AName);
  if i < 0 then Result := nil else Result := FItems[i];
end;

function TJSONObject.Find(const AName: string; AType: TJSONType): TJSONData;
begin
  Result := Find(AName);
  if (Result <> nil) and (Result.JSONType <> AType) then Result := nil;
end;

function TJSONObject.Find(const key: TJSONStringType; out AValue: TJSONData): Boolean;
begin
  AValue := Find(key);
  Result := AValue <> nil;
end;

function TJSONObject.Find(const key: TJSONStringType; out AValue: TJSONObject): Boolean;
var d: TJSONData;
begin
  d := Find(key);
  Result := d is TJSONObject;
  if Result then AValue := TJSONObject(d) else AValue := nil;
end;

function TJSONObject.Find(const key: TJSONStringType; out AValue: TJSONArray): Boolean;
var d: TJSONData;
begin
  d := Find(key);
  Result := d is TJSONArray;
  if Result then AValue := TJSONArray(d) else AValue := nil;
end;

function TJSONObject.Find(const key: TJSONStringType; out AValue: TJSONString): Boolean;
var d: TJSONData;
begin
  d := Find(key);
  Result := d is TJSONString;
  if Result then AValue := TJSONString(d) else AValue := nil;
end;

function TJSONObject.Find(const key: TJSONStringType; out AValue: TJSONBoolean): Boolean;
var d: TJSONData;
begin
  d := Find(key);
  Result := d is TJSONBoolean;
  if Result then AValue := TJSONBoolean(d) else AValue := nil;
end;

function TJSONObject.Find(const key: TJSONStringType; out AValue: TJSONNumber): Boolean;
var d: TJSONData;
begin
  d := Find(key);
  Result := d is TJSONNumber;
  if Result then AValue := TJSONNumber(d) else AValue := nil;
end;

function TJSONObject.Get(const AName: string): TJSONVariant;
var d: TJSONData;
begin
  d := Find(AName);
  if d = nil then Result := Variants.Null else Result := d.Value;
end;

function TJSONObject.Get(const AName: string; ADefault: TJSONFloat): TJSONFloat;
var d: TJSONData;
begin
  d := Find(AName, jtNumber);
  if d <> nil then Result := d.AsFloat else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; ADefault: Integer): Integer;
var d: TJSONData;
begin
  d := Find(AName, jtNumber);
  if d <> nil then Result := d.AsInteger else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; ADefault: Int64): Int64;
var d: TJSONData;
begin
  d := Find(AName, jtNumber);
  if d <> nil then Result := d.AsInt64 else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; ADefault: QWord): QWord;
var d: TJSONData;
begin
  d := Find(AName, jtNumber);
  if d <> nil then Result := d.AsQWord else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; ADefault: Boolean): Boolean;
var d: TJSONData;
begin
  d := Find(AName, jtBoolean);
  if d <> nil then Result := d.AsBoolean else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; const ADefault: TJSONStringType): TJSONStringType;
var d: TJSONData;
begin
  d := Find(AName, jtString);
  if d <> nil then Result := d.AsString else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; const ADefault: TJSONUnicodeStringType): TJSONUnicodeStringType;
var d: TJSONData;
begin
  d := Find(AName, jtString);
  if d <> nil then Result := d.AsUnicodeString else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; ADefault: TJSONArray): TJSONArray;
var d: TJSONData;
begin
  d := Find(AName, jtArray);
  if d <> nil then Result := TJSONArray(d) else Result := ADefault;
end;

function TJSONObject.Get(const AName: string; ADefault: TJSONObject): TJSONObject;
var d: TJSONData;
begin
  d := Find(AName, jtObject);
  if d <> nil then Result := TJSONObject(d) else Result := ADefault;
end;

procedure TJSONObject.Clear;
var i: Integer;
begin
  for i := 0 to FCount - 1 do FItems[i].Free;
  FCount := 0;
  SetLength(FNames, 0);
  SetLength(FItems, 0);
  SetLength(FSlots, 0);
end;

function TJSONObject.Add(const AName: TJSONStringType; AValue: TJSONData): Integer;
{ takes AValue over, also when it refuses it }
begin
  if IndexOfName(AName) >= 0 then
  begin
    AValue.Free;
    DoError(SErrDuplicateValue, [AName]);
  end;
  if FCount = Length(FNames) then
  begin
    SetLength(FNames, FCount * 2 + 4);
    SetLength(FItems, FCount * 2 + 4);
    SetLength(FSlots, 0);
  end;
  Result := FCount;
  FNames[Result] := AName;
  FItems[Result] := AValue;
  if Length(FSlots) > 0 then FSlots[SlotOf(AName)] := Result + 1;
  Inc(FCount);
end;

function TJSONObject.Add(const AName: TJSONStringType): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON));
end;

function TJSONObject.Add(const AName: TJSONStringType; AValue: TJSONArray): Integer;
begin
  Result := Add(AName, TJSONData(AValue));
end;

function TJSONObject.Add(const AName: TJSONStringType; AValue: Integer): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON(AValue)));
end;

function TJSONObject.Add(const AName: TJSONStringType; AValue: Int64): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON(AValue)));
end;

function TJSONObject.Add(const AName: TJSONStringType; AValue: QWord): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON(AValue)));
end;

function TJSONObject.Add(const AName: TJSONStringType; const AValue: UnicodeString): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON(AValue)));
end;

function TJSONObject.Add(const AName: TJSONStringType; const AValue: string): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON(AValue)));
end;

function TJSONObject.Add(const AName: TJSONStringType; AValue: TJSONFloat): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON(AValue)));
end;

function TJSONObject.Add(const AName: TJSONStringType; AValue: Boolean): Integer;
begin
  Result := Add(AName, TJSONData(CreateJSON(AValue)));
end;

procedure TJSONObject.Delete(Index: Integer);
begin
  Extract(Index).Free;
end;

procedure TJSONObject.Delete(const AName: string);
var i: Integer;
begin
  i := IndexOfName(AName);
  if i >= 0 then Delete(i);
end;

procedure TJSONObject.Remove(Item: TJSONData);
var i: Integer;
begin
  i := IndexOf(Item);
  if i >= 0 then Delete(i);
end;

function TJSONObject.Extract(Index: Integer): TJSONData;
begin
  CheckIndex(Index);
  Result := FItems[Index];
  Drop(Index);
end;

function TJSONObject.Extract(const AName: string): TJSONData;
var i: Integer;
begin
  i := IndexOfName(AName);
  if i < 0 then Result := nil else Result := Extract(i);
end;

initialization
  Plain := DefaultFormatSettings;
  Plain.DecimalSeparator := '.';
  Plain.ThousandSeparator := ',';
  InstClass[jitUnknown] := TJSONData;
  InstClass[jitNumberInteger] := TJSONIntegerNumber;
  InstClass[jitNumberInt64] := TJSONInt64Number;
  InstClass[jitNumberQWord] := TJSONQWordNumber;
  InstClass[jitNumberFloat] := TJSONFloatNumber;
  InstClass[jitString] := TJSONString;
  InstClass[jitBoolean] := TJSONBoolean;
  InstClass[jitNull] := TJSONNull;
  InstClass[jitArray] := TJSONArray;
  InstClass[jitObject] := TJSONObject;
  MinClass := InstClass;
end.
