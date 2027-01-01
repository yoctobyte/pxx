{ SPDX-License-Identifier: Zlib }
unit fpexprpars;
{ Expressions in a string: numbers, texts, dates and truth values, variables,
  functions, IF and CASE, by the interface and the messages of fcl-base. The
  many node classes of fpc's unit are two here: TFPBinaryOperation and
  TFPUnaryOperator know their operator. feature-p-fpexprpars-unit }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils;

type
  TTokenType = (ttPlus, ttMinus, ttLessThan, ttLargerThan, ttEqual, ttDiv,
                ttMod, ttMul, ttLeft, ttRight, ttLessThanEqual,
                ttLargerThanEqual, ttUnequal, ttNumber, ttString, ttIdentifier,
                ttComma, ttAnd, ttOr, ttXor, ttTrue, ttFalse, ttNot, ttIf,
                ttCase, ttPower, ttEOF);

  TExprFloat = Double;

const
  ttComparisons = [ttLargerThan, ttLessThan, ttLargerThanEqual, ttLessThanEqual, ttEqual, ttUnequal];

type
  TFPExpressionParser = class;
  TExprBuiltInManager = class;
  TFPExprFunction = class;
  TFPExprFunctionClass = class of TFPExprFunction;

  EExprScanner = class(Exception);
  EExprParser = class(Exception);

  TFPExpressionScanner = class(TObject)
  private
    FSource, FToken: string;
    FPos: Integer;
    FTokenType: TTokenType;
    function GetCurrentChar: Char;
    procedure SetSource(const AValue: string);
    procedure Number;
    procedure Quoted(q: Char; const msg: string);
  public
    constructor Create;
    function GetToken: TTokenType;
    property Token: string read FToken;
    property TokenType: TTokenType read FTokenType;
    property Source: string read FSource write SetSource;
    property Pos: Integer read FPos;
    property CurrentChar: Char read GetCurrentChar;
  end;

  TResultType = (rtBoolean, rtInteger, rtFloat, rtDateTime, rtString, rtCurrency);
  TResultTypes = set of TResultType;

  TFPExpressionResult = record
    ResString: string;
    case ResultType: TResultType of
      rtBoolean: (ResBoolean: Boolean);
      rtInteger: (ResInteger: Int64);
      rtFloat: (ResFloat: TExprFloat);
      rtCurrency: (ResCurrency: Currency);
      rtDateTime: (ResDateTime: TDateTime);
      rtString: ();
  end;
  PFPExpressionResult = ^TFPExpressionResult;
  TExprParameterArray = array of TFPExpressionResult;

  TFPExprNode = class(TObject)
  protected
    procedure CheckNodeType(Anode: TFPExprNode; Allowed: TResultTypes);
    procedure GetNodeValue(var Result: TFPExpressionResult); virtual; abstract;
  public
    procedure Check; virtual; abstract;
    procedure InitAggregate; virtual;
    procedure UpdateAggregate; virtual;
    class function IsAggregate: Boolean; virtual;
    function HasAggregate: Boolean; virtual;
    function NodeType: TResultType; virtual; abstract;
    function NodeValue: TFPExpressionResult;
    function AsString: string; virtual; abstract;
  end;
  TExprArgumentArray = array of TFPExprNode;

  { every node with others below it }
  TFPParentNode = class(TFPExprNode)
  protected
    FKids: TExprArgumentArray;
  public
    destructor Destroy; override;
    procedure Check; override;
    procedure InitAggregate; override;
    procedure UpdateAggregate; override;
    function HasAggregate: Boolean; override;
  end;

  TFPBinaryOperation = class(TFPParentNode)
  private
    FOp: TTokenType;
    function GetKid(AIndex: Integer): TFPExprNode;
  protected
    procedure CheckSameNodeTypes;
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor Create(AOp: TTokenType; ALeft, ARight: TFPExprNode);
    procedure Check; override;
    function NodeType: TResultType; override;
    function AsString: string; override;
    property Operation: TTokenType read FOp;
    property Left: TFPExprNode index 0 read GetKid;
    property Right: TFPExprNode index 1 read GetKid;
  end;

  { ttNot or ttMinus }
  TFPUnaryOperator = class(TFPParentNode)
  private
    FOp: TTokenType;
    function GetOperand: TFPExprNode;
  protected
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor Create(AOp: TTokenType; AOperand: TFPExprNode);
    procedure Check; override;
    function NodeType: TResultType; override;
    function AsString: string; override;
    property Operand: TFPExprNode read GetOperand;
  end;

  { a number taken as one of another type }
  TFPConvertNode = class(TFPUnaryOperator)
  private
    FTo: TResultType;
  protected
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor Create(AOperand: TFPExprNode; ATo: TResultType);
    procedure Check; override;
    function NodeType: TResultType; override;
    function AsString: string; override;
  end;

  TIfOperation = class(TFPParentNode)
  protected
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor Create(ACondition, ALeft, ARight: TFPExprNode);
    procedure Check; override;
    function NodeType: TResultType; override;
    function AsString: string; override;
  end;

  { value, default, then label and result by turns }
  TCaseOperation = class(TFPParentNode)
  protected
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor Create(Args: TExprArgumentArray);
    procedure Check; override;
    function NodeType: TResultType; override;
    function AsString: string; override;
  end;

  TFPConstExpression = class(TFPExprNode)
  private
    FValue: TFPExpressionResult;
  protected
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor CreateString(AValue: string);
    constructor CreateInteger(AValue: Int64);
    constructor CreateDateTime(AValue: TDateTime);
    constructor CreateFloat(AValue: TExprFloat);
    constructor CreateBoolean(AValue: Boolean);
    constructor CreateCurrency(AValue: Currency);
    procedure Check; override;
    function NodeType: TResultType; override;
    function AsString: string; override;
    property ConstValue: TFPExpressionResult read FValue;
  end;

  TIdentifierType = (itVariable, itFunctionCallBack, itFunctionHandler, itFunctionNode);
  TFPExprFunctionCallBack = procedure(var Result: TFPExpressionResult; const Args: TExprParameterArray);
  TFPExprFunctionEvent = procedure(var Result: TFPExpressionResult; const Args: TExprParameterArray) of object;
  TFPExprVariableCallBack = procedure(var Result: TFPExpressionResult; constref AName: ShortString);
  TFPExprVariableEvent = procedure(var Result: TFPExpressionResult; constref AName: ShortString) of object;

  TFPExprIdentifierDef = class(TCollectionItem)
  private
    FNodeClass: TFPExprFunctionClass;
    FOnGetVarValue: TFPExprVariableEvent;
    FOnGetVarValueCB: TFPExprVariableCallBack;
    FOnGetValue: TFPExprFunctionEvent;
    FOnGetValueCB: TFPExprFunctionCallBack;
    FValue: TFPExpressionResult;
    FArgumentTypes: string;
    FIDType: TIdentifierType;
    FName: ShortString;
    FVariableArgumentCount: Boolean;
    function GetAsBoolean: Boolean;
    function GetAsDateTime: TDateTime;
    function GetAsFloat: TExprFloat;
    function GetAsCurrency: Currency;
    function GetAsInteger: Int64;
    function GetAsString: string;
    function GetResultType: TResultType;
    function GetValue: string;
    procedure SetArgumentTypes(const AValue: string);
    procedure SetAsBoolean(const AValue: Boolean);
    procedure SetAsDateTime(const AValue: TDateTime);
    procedure SetAsFloat(const AValue: TExprFloat);
    procedure SetAsCurrency(const AValue: Currency);
    procedure SetAsInteger(const AValue: Int64);
    procedure SetAsString(const AValue: string);
    procedure SetName(const AValue: ShortString);
    procedure SetResultType(const AValue: TResultType);
    procedure SetValue(const AValue: string);
  protected
    procedure CheckResultType(const AType: TResultType);
    procedure CheckVariable;
    procedure FetchValue;
  public
    function ArgumentCount: Integer;
    procedure Assign(Source: TPersistent); override;
    function EventBasedVariable: Boolean;
    property AsFloat: TExprFloat read GetAsFloat write SetAsFloat;
    property AsCurrency: Currency read GetAsCurrency write SetAsCurrency;
    property AsInteger: Int64 read GetAsInteger write SetAsInteger;
    property AsString: string read GetAsString write SetAsString;
    property AsBoolean: Boolean read GetAsBoolean write SetAsBoolean;
    property AsDateTime: TDateTime read GetAsDateTime write SetAsDateTime;
    property OnGetFunctionValueCallBack: TFPExprFunctionCallBack read FOnGetValueCB write FOnGetValueCB;
    property OnGetVariableValueCallBack: TFPExprVariableCallBack read FOnGetVarValueCB write FOnGetVarValueCB;
    property NodeType: TFPExprFunctionClass read FNodeClass write FNodeClass;
  published
    property IdentifierType: TIdentifierType read FIDType write FIDType;
    property Name: ShortString read FName write SetName;
    property Value: string read GetValue write SetValue;
    property ParameterTypes: string read FArgumentTypes write SetArgumentTypes;
    property ResultType: TResultType read GetResultType write SetResultType;
    property OnGetFunctionValue: TFPExprFunctionEvent read FOnGetValue write FOnGetValue;
    property OnGetVariableValue: TFPExprVariableEvent read FOnGetVarValue write FOnGetVarValue;
    property VariableArgumentCount: Boolean read FVariableArgumentCount write FVariableArgumentCount;
  end;

  TBuiltInCategory = (bcStrings, bcDateTime, bcMath, bcBoolean, bcConversion, bcData, bcVaria, bcUser, bcAggregate);
  TBuiltInCategories = set of TBuiltInCategory;

  TFPBuiltInExprIdentifierDef = class(TFPExprIdentifierDef)
  private
    FCategory: TBuiltInCategory;
  public
    procedure Assign(Source: TPersistent); override;
  published
    property Category: TBuiltInCategory read FCategory write FCategory;
  end;

  TFPExprIdentifierDefs = class(TCollection)
  private
    FParser: TFPExpressionParser;
    function GetI(AIndex: Integer): TFPExprIdentifierDef;
    procedure SetI(AIndex: Integer; const AValue: TFPExprIdentifierDef);
    function NewDef(const AName: ShortString; AIDType: TIdentifierType; AResultType: TResultType): TFPExprIdentifierDef;
  protected
    property Parser: TFPExpressionParser read FParser;
  public
    function IndexOfIdentifier(const AName: ShortString): Integer;
    function FindIdentifier(const AName: ShortString): TFPExprIdentifierDef;
    function IdentifierByName(const AName: ShortString): TFPExprIdentifierDef;
    function AddVariable(const AName: ShortString; AResultType: TResultType; ACallback: TFPExprVariableCallBack): TFPExprIdentifierDef; overload;
    function AddVariable(const AName: ShortString; AResultType: TResultType; ACallback: TFPExprVariableEvent): TFPExprIdentifierDef; overload;
    function AddVariable(const AName: ShortString; AResultType: TResultType; AValue: string): TFPExprIdentifierDef; overload;
    function AddBooleanVariable(const AName: ShortString; AValue: Boolean): TFPExprIdentifierDef;
    function AddIntegerVariable(const AName: ShortString; AValue: Integer): TFPExprIdentifierDef;
    function AddFloatVariable(const AName: ShortString; AValue: TExprFloat): TFPExprIdentifierDef;
    function AddCurrencyVariable(const AName: ShortString; AValue: Currency): TFPExprIdentifierDef;
    function AddStringVariable(const AName: ShortString; AValue: string): TFPExprIdentifierDef;
    function AddDateTimeVariable(const AName: ShortString; AValue: TDateTime): TFPExprIdentifierDef;
    function AddFunction(const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionCallBack): TFPExprIdentifierDef; overload;
    function AddFunction(const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionEvent): TFPExprIdentifierDef; overload;
    function AddFunction(const AName: ShortString; const AResultType: Char; const AParamTypes: string; ANodeClass: TFPExprFunctionClass): TFPExprIdentifierDef; overload;
    property Identifiers[AIndex: Integer]: TFPExprIdentifierDef read GetI write SetI; default;
  end;

  TFPExprIdentifierNode = class(TFPParentNode)
  private
    FID: TFPExprIdentifierDef;
  public
    function NodeType: TResultType; override;
    property Identifier: TFPExprIdentifierDef read FID;
  end;

  TFPExprVariable = class(TFPExprIdentifierNode)
  protected
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor CreateIdentifier(AID: TFPExprIdentifierDef);
    procedure Check; override;
    function AsString: string; override;
  end;

  { calls the routine of its identifier; descendants compute it themselves }
  TFPExprFunction = class(TFPExprIdentifierNode)
  private
    FArgumentParams: TExprParameterArray;
  protected
    procedure CalcParams;
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    constructor CreateFunction(AID: TFPExprIdentifierDef; const Args: TExprArgumentArray); virtual;
    procedure Check; override;
    function AsString: string; override;
    property ArgumentNodes: TExprArgumentArray read FKids;
    property ArgumentParams: TExprParameterArray read FArgumentParams;
  end;

  TAggregateExpr = class(TFPExprFunction)
  protected
    FResult: TFPExpressionResult;
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    class function IsAggregate: Boolean; override;
    procedure InitAggregate; override;
  end;

  TAggregateMin = class(TAggregateExpr)
  public
    FFirst: Boolean;
    procedure InitAggregate; override;
    procedure UpdateAggregate; override;
  end;

  TAggregateMax = class(TAggregateMin)
  public
    procedure UpdateAggregate; override;
  end;

  TAggregateSum = class(TAggregateExpr)
  public
    procedure UpdateAggregate; override;
  end;

  TAggregateAvg = class(TAggregateSum)
  protected
    FCount: Integer;
    procedure GetNodeValue(var Result: TFPExpressionResult); override;
  public
    procedure InitAggregate; override;
    procedure UpdateAggregate; override;
  end;

  TAggregateCount = class(TAggregateExpr)
  public
    procedure UpdateAggregate; override;
  end;

  TFPExpressionParser = class(TComponent)
  private
    FBuiltIns: TBuiltInCategories;
    FExpression: string;
    FScanner: TFPExpressionScanner;
    FExprNode: TFPExprNode;
    FIdentifiers: TFPExprIdentifierDefs;
    function GetAsBoolean: Boolean;
    function GetAsDateTime: TDateTime;
    function GetAsFloat: TExprFloat;
    function GetAsCurrency: Currency;
    function GetAsInteger: Int64;
    function GetAsString: string;
    procedure SetIdentifiers(const AValue: TFPExprIdentifierDefs);
    procedure Expect(t: TTokenType; const msg: string);
    procedure Match(var l, r: TFPExprNode);
    function Arguments(n: Integer): TExprArgumentArray;
    function Level1: TFPExprNode;
    function Level2: TFPExprNode;
    function Level3: TFPExprNode;
    function Level4: TFPExprNode;
    function Level5: TFPExprNode;
    function Level6: TFPExprNode;
    function Primitive: TFPExprNode;
  protected
    procedure ParserError(Msg: string);
    procedure SetExpression(const AValue: string); virtual;
    procedure CheckResultType(const Res: TFPExpressionResult; AType: TResultType);
    class function BuiltinsManager: TExprBuiltInManager;
    property Scanner: TFPExpressionScanner read FScanner;
    property ExprNode: TFPExprNode read FExprNode;
  public
    constructor Create(AOwner: TComponent); override;
    destructor Destroy; override;
    function IdentifierByName(const AName: ShortString): TFPExprIdentifierDef; virtual;
    procedure Clear;
    procedure EvaluateExpression(out Result: TFPExpressionResult);
    function ExtractNode(var N: TFPExprNode): Boolean;
    function Evaluate: TFPExpressionResult;
    function ResultType: TResultType;
    function HasAggregate: Boolean;
    procedure InitAggregate;
    procedure UpdateAggregate;
    property AsFloat: TExprFloat read GetAsFloat;
    property AsCurrency: Currency read GetAsCurrency;
    property AsInteger: Int64 read GetAsInteger;
    property AsString: string read GetAsString;
    property AsBoolean: Boolean read GetAsBoolean;
    property AsDateTime: TDateTime read GetAsDateTime;
  published
    property Expression: string read FExpression write SetExpression;
    property Identifiers: TFPExprIdentifierDefs read FIdentifiers write SetIdentifiers;
    property BuiltIns: TBuiltInCategories read FBuiltIns write FBuiltIns;
  end;
  TFPExpressionParserClass = class of TFPExpressionParser;

  TExprBuiltInManager = class(TComponent)
  private
    FDefs: TFPExprIdentifierDefs;
    function GetCount: Integer;
    function GetI(AIndex: Integer): TFPBuiltInExprIdentifierDef;
    function Categorized(d: TFPExprIdentifierDef; c: TBuiltInCategory): TFPBuiltInExprIdentifierDef;
  protected
    property Defs: TFPExprIdentifierDefs read FDefs;
  public
    constructor Create(AOwner: TComponent); override;
    destructor Destroy; override;
    function IndexOfIdentifier(const AName: ShortString): Integer;
    function FindIdentifier(const AName: ShortString): TFPBuiltInExprIdentifierDef;
    function IdentifierByName(const AName: ShortString): TFPBuiltInExprIdentifierDef;
    function AddVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AResultType: TResultType; AValue: string): TFPBuiltInExprIdentifierDef;
    function AddBooleanVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: Boolean): TFPBuiltInExprIdentifierDef;
    function AddIntegerVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: Integer): TFPBuiltInExprIdentifierDef;
    function AddFloatVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: TExprFloat): TFPBuiltInExprIdentifierDef;
    function AddCurrencyVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: Currency): TFPBuiltInExprIdentifierDef;
    function AddStringVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: string): TFPBuiltInExprIdentifierDef;
    function AddDateTimeVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: TDateTime): TFPBuiltInExprIdentifierDef;
    function AddFunction(const ACategory: TBuiltInCategory; const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionCallBack): TFPBuiltInExprIdentifierDef; overload;
    function AddFunction(const ACategory: TBuiltInCategory; const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionEvent): TFPBuiltInExprIdentifierDef; overload;
    function AddFunction(const ACategory: TBuiltInCategory; const AName: ShortString; const AResultType: Char; const AParamTypes: string; ANodeClass: TFPExprFunctionClass): TFPBuiltInExprIdentifierDef; overload;
    procedure Delete(AIndex: Integer);
    function Remove(aIdentifier: string): Integer;
    property IdentifierCount: Integer read GetCount;
    property Identifiers[AIndex: Integer]: TFPBuiltInExprIdentifierDef read GetI;
  end;

const
  AllBuiltIns = [bcStrings, bcDateTime, bcMath, bcBoolean, bcConversion, bcData, bcVaria, bcUser, bcAggregate];

function TokenName(AToken: TTokenType): string;
function ResultTypeName(AResult: TResultType): string;
function CharToResultType(C: Char): TResultType;
function BuiltinIdentifiers: TExprBuiltInManager;
procedure RegisterStdBuiltins(AManager: TExprBuiltInManager; Categories: TBuiltInCategories = AllBuiltIns);
function ArgToFloat(Arg: TFPExpressionResult): TExprFloat;

implementation

uses Math;

const
  Blanks = [' ', #9, #10, #13];
  WordEnds = Blanks + ['%', '+', '-', '<', '>', '=', '/', '*', '^', ',', '(', ')'];
  OpText: array[TTokenType] of string = ('+', '-', '<', '>', '=', '/', 'mod', '*', '(', ')', '<=', '>=',
    '<>', '', '', '', ',', 'and', 'or', 'xor', '', '', 'not', 'if', 'case', '^', '');
  ttNames: array[TTokenType] of string = ('ttPlus', 'ttMinus', 'ttLessThan', 'ttLargerThan', 'ttEqual',
    'ttDiv', 'ttMod', 'ttMul', 'ttLeft', 'ttRight', 'ttLessThanEqual', 'ttLargerThanEqual', 'ttunequal',
    'ttNumber', 'ttString', 'ttIdentifier', 'ttComma', 'ttAnd', 'ttOr', 'ttXor', 'ttTrue', 'ttFalse',
    'ttNot', 'ttif', 'ttCase', 'ttPower', 'ttEOF');
  rtNames: array[TResultType] of string = ('rtBoolean', 'rtInteger', 'rtFloat', 'rtDateTime', 'rtString', 'rtCurrency');

resourcestring
  SBadQuotes = 'Unterminated string';
  SErrUnknownCharacter = 'Unknown character at pos %d: "%s"';
  SErrUnexpectedEndOfExpression = 'Unexpected end of expression';
  SErrBracketExpected = 'Expected ) bracket at position %d, but got %s';
  SErrUnknownTokenAtPos = 'Unknown token at pos %d : %s';
  SErrLeftBracketExpected = 'Expected ( bracket at position %d, but got %s';
  SErrInvalidFloat = '%s is not a valid floating-point value';
  SErrUnknownIdentifier = 'Unknown identifier: %s';
  SErrInExpression = 'Cannot evaluate: error in expression';
  SErrInExpressionEmpty = 'Cannot evaluate: empty expression';
  SErrCommaExpected = 'Expected comma (,) at position %d, but got %s';
  SErrInvalidNumberChar = 'Unexpected character in number : %s';
  SErrInvalidNumber = 'Invalid numerical value : %s';
  SErrUnterminatedIdentifier = 'Unterminated quoted identifier: %s';
  SErrNoNegation = 'Cannot negate expression of type %s : %s';
  SErrNoNOTOperation = 'Cannot perform "not" on expression of type %s: %s';
  SErrTypesDoNotMatch = 'Type mismatch: %s<>%s for expressions "%s" and "%s".';
  SInvalidNodeType = 'Node type (%s) not in allowed types (%s) for expression: %s';
  SErrUnterminatedExpression = 'Badly terminated expression. Found token at position %d : %s';
  SErrDuplicateIdentifier = 'An identifier with name "%s" already exists.';
  SErrInvalidResultCharacter = '"%s" is not a valid return type indicator';
  SErrInvalidArgumentCount = 'Invalid argument count for function %s';
  SErrInvalidArgumentType = 'Invalid type for argument %d: Expected %s, got %s';
  SErrInvalidResultType = 'Invalid result type: %s';
  SErrNotVariable = 'Identifier %s is not a variable';
  SErrIFNeedsBoolean = 'First argument to IF must be of type boolean: %s';
  SErrCaseNeeds3 = 'Case statement needs to have at least 4 arguments';
  SErrCaseEvenCount = 'Case statement needs to have an even number of arguments';
  SErrCaseLabelNotAConst = 'Case label %d "%s" is not a constant expression';
  SErrCaseLabelType = 'Case label %d "%s" needs type %s, but has type %s';
  SErrCaseValueType = 'Case value %d "%s" needs type %s, but has type %s';
  SErrDivisionByZero = '%s division by zero';

procedure Fail(const m: string); overload;
begin
  raise EExprParser.Create(m);
end;

procedure Fail(const m: string; const a: array of const); overload;
begin
  raise EExprParser.CreateFmt(m, a);
end;

function TokenName(AToken: TTokenType): string;
begin
  Result := ttNames[AToken];
end;

function ResultTypeName(AResult: TResultType): string;
begin
  Result := rtNames[AResult];
end;

function CharToResultType(C: Char): TResultType;
begin
  Result := rtString;
  case UpCase(C) of
    'S': Result := rtString;
    'D': Result := rtDateTime;
    'B': Result := rtBoolean;
    'I': Result := rtInteger;
    'F': Result := rtFloat;
    'C': Result := rtCurrency;
  else
    Fail(SErrInvalidResultCharacter, [C]);
  end;
end;

function ArgToFloat(Arg: TFPExpressionResult): TExprFloat;
begin
  case Arg.ResultType of
    rtInteger: Result := Arg.ResInteger;
    rtCurrency: Result := Arg.ResCurrency;
    rtFloat: Result := Arg.ResFloat;
  else
    Result := 0;
  end;
end;

{ the text of a float is the same in every country }
function ReadFloat(const s: string; out f: TExprFloat): Boolean;
var code: Integer;
begin
  Val(s, f, code);
  Result := code = 0;
end;

{ --- the scanner --- }

constructor TFPExpressionScanner.Create;
begin
  inherited Create;
  Source := '';
end;

procedure TFPExpressionScanner.SetSource(const AValue: string);
begin
  FSource := AValue;
  FPos := 1;
  FToken := '';
end;

function TFPExpressionScanner.GetCurrentChar: Char;
begin
  if FPos <= Length(FSource) then Result := FSource[FPos] else Result := #0;
end;

procedure TFPExpressionScanner.Number;
var st: Integer; c, prev: Char; ok: TSysCharSet;
begin
  st := FPos;
  ok := ['0'..'9', '.'];
  case FSource[FPos] of
    '$': ok := ['0'..'9', 'a'..'f', 'A'..'F'];
    '&': ok := ['0'..'7'];
    '%': ok := ['0', '1'];
  end;
  if not (FSource[FPos] in ['0'..'9', '.']) then Inc(FPos);
  prev := #0;
  while FPos <= Length(FSource) do
  begin
    c := FSource[FPos];
    if not ((c in ['+', '-']) and (prev in ['e', 'E']) and ('.' in ok)) then
    begin
      if c in WordEnds then Break;
      if not ((c in ok) or ((c in ['e', 'E']) and ('.' in ok))) then
        raise EExprScanner.CreateFmt(SErrInvalidNumberChar, [c]);
    end;
    prev := c;
    Inc(FPos);
  end;
  FToken := Copy(FSource, st, FPos - st);
end;

procedure TFPExpressionScanner.Quoted(q: Char; const msg: string);
var st: Integer;
begin
  st := FPos;
  FToken := '';
  Inc(FPos);
  while FPos <= Length(FSource) do
  begin
    if FSource[FPos] = q then
    begin
      Inc(FPos);
      if CurrentChar <> q then Exit;
    end;
    FToken := FToken + FSource[FPos];
    Inc(FPos);
  end;
  if Pos('%', msg) > 0 then raise EExprScanner.CreateFmt(msg, [Copy(FSource, st, MaxInt)]);
  raise EExprScanner.Create(msg);
end;

function TFPExpressionScanner.GetToken: TTokenType;
var c: Char; st: Integer; f: TExprFloat; n: Int64; ok: Boolean;
begin
  while CurrentChar in Blanks do Inc(FPos);
  FToken := '';
  c := CurrentChar;
  Result := ttEOF;
  if FPos > Length(FSource) then begin FTokenType := ttEOF; Exit; end;
  case c of
    '+': Result := ttPlus;
    '-': Result := ttMinus;
    '=': Result := ttEqual;
    '/': Result := ttDiv;
    '*': Result := ttMul;
    '(': Result := ttLeft;
    ')': Result := ttRight;
    ',': Result := ttComma;
    '^': Result := ttPower;
    '<', '>':
      begin
        if c = '<' then Result := ttLessThan else Result := ttLargerThan;
        if (FPos < Length(FSource)) and (FSource[FPos + 1] = '=') then
          if c = '<' then Result := ttLessThanEqual else Result := ttLargerThanEqual
        else if (c = '<') and (FPos < Length(FSource)) and (FSource[FPos + 1] = '>') then
          Result := ttUnequal;
      end;
    '''':
      begin
        Quoted('''', SBadQuotes);
        Result := ttString;
        FTokenType := Result;
        Exit;
      end;
    '"':
      begin
        Quoted('"', SErrUnterminatedIdentifier);
        Result := ttIdentifier;
        FTokenType := Result;
        Exit;
      end;
    '0'..'9', '.', '$', '&', '%':
      begin
        Number;
        Result := ttNumber;
        FTokenType := Result;
        if c in ['$', '&', '%'] then ok := TryStrToInt64(FToken, n)
        else ok := ReadFloat(FToken, f);
        if not ok then raise EExprScanner.CreateFmt(SErrInvalidNumber, [FToken]);
        Exit;
      end;
    'a'..'z', 'A'..'Z':
      begin
        st := FPos;
        while (FPos <= Length(FSource)) and not (FSource[FPos] in WordEnds) do Inc(FPos);
        FToken := Copy(FSource, st, FPos - st);
        case LowerCase(FToken) of
          'and': Result := ttAnd;
          'or': Result := ttOr;
          'xor': Result := ttXor;
          'not': Result := ttNot;
          'true': Result := ttTrue;
          'false': Result := ttFalse;
          'if': Result := ttIf;
          'case': Result := ttCase;
          'mod': Result := ttMod;
        else
          Result := ttIdentifier;
        end;
        FTokenType := Result;
        Exit;
      end;
  else
    raise EExprScanner.CreateFmt(SErrUnknownCharacter, [FPos, c]);
  end;
  FToken := OpText[Result];
  Inc(FPos, Length(FToken));
  FTokenType := Result;
end;

{ --- nodes --- }

procedure TFPExprNode.CheckNodeType(Anode: TFPExprNode; Allowed: TResultTypes);
var t: TResultType; s: string;
begin
  if Anode.NodeType in Allowed then Exit;
  s := '';
  for t := Low(TResultType) to High(TResultType) do
    if t in Allowed then
    begin
      if s <> '' then s := s + ',';
      s := s + rtNames[t];
    end;
  Fail(SInvalidNodeType, [rtNames[Anode.NodeType], s, Anode.AsString]);
end;

procedure TFPExprNode.InitAggregate;
begin
end;

procedure TFPExprNode.UpdateAggregate;
begin
end;

class function TFPExprNode.IsAggregate: Boolean;
begin
  Result := False;
end;

function TFPExprNode.HasAggregate: Boolean;
begin
  Result := IsAggregate;
end;

function TFPExprNode.NodeValue: TFPExpressionResult;
begin
  Result.ResString := '';
  Result.ResInteger := 0;
  Result.ResultType := NodeType;
  GetNodeValue(Result);
end;

destructor TFPParentNode.Destroy;
var i: Integer;
begin
  for i := 0 to High(FKids) do FKids[i].Free;
  inherited Destroy;
end;

procedure TFPParentNode.Check;
var i: Integer;
begin
  for i := 0 to High(FKids) do FKids[i].Check;
end;

procedure TFPParentNode.InitAggregate;
var i: Integer;
begin
  for i := 0 to High(FKids) do FKids[i].InitAggregate;
end;

procedure TFPParentNode.UpdateAggregate;
var i: Integer;
begin
  for i := 0 to High(FKids) do FKids[i].UpdateAggregate;
end;

function TFPParentNode.HasAggregate: Boolean;
var i: Integer;
begin
  Result := IsAggregate;
  for i := 0 to High(FKids) do
    if FKids[i].HasAggregate then Result := True;
end;

{ binary operations }

constructor TFPBinaryOperation.Create(AOp: TTokenType; ALeft, ARight: TFPExprNode);
begin
  inherited Create;
  FOp := AOp;
  SetLength(FKids, 2);
  FKids[0] := ALeft;
  FKids[1] := ARight;
end;

function TFPBinaryOperation.GetKid(AIndex: Integer): TFPExprNode;
begin
  Result := FKids[AIndex];
end;

procedure TFPBinaryOperation.CheckSameNodeTypes;
begin
  if FKids[0].NodeType <> FKids[1].NodeType then
    Fail(SErrTypesDoNotMatch, [rtNames[FKids[0].NodeType], rtNames[FKids[1].NodeType],
                               FKids[0].AsString, FKids[1].AsString]);
end;

procedure TFPBinaryOperation.Check;
var a: TResultTypes;
begin
  inherited Check;
  a := [Low(TResultType)..High(TResultType)];
  case FOp of
    ttAnd, ttOr, ttXor: a := [rtBoolean, rtInteger];
    ttPlus, ttLessThan, ttLargerThan, ttLessThanEqual, ttLargerThanEqual:
      a := [rtInteger, rtFloat, rtDateTime, rtString, rtCurrency];
    ttMinus: a := [rtInteger, rtFloat, rtDateTime, rtCurrency];
    ttMul, ttPower, ttDiv: a := [rtInteger, rtFloat, rtCurrency];
    ttMod: a := [rtInteger];
  end;
  CheckNodeType(FKids[0], a);
  CheckNodeType(FKids[1], a);
  CheckSameNodeTypes;
end;

function TFPBinaryOperation.NodeType: TResultType;
begin
  case FOp of
    ttEqual, ttUnequal, ttLessThan, ttLargerThan, ttLessThanEqual, ttLargerThanEqual: Result := rtBoolean;
    ttPower: Result := rtFloat;
    ttDiv: if FKids[0].NodeType = rtCurrency then Result := rtCurrency else Result := rtFloat;
  else
    Result := FKids[0].NodeType;
  end;
end;

function TFPBinaryOperation.AsString: string;

  function Side(n: TFPExprNode): string;
  begin
    Result := n.AsString;
    if n is TFPBinaryOperation then Result := '(' + Result + ')';
  end;

begin
  Result := Side(FKids[0]) + ' ' + OpText[FOp] + ' ' + Side(FKids[1]);
end;

procedure TFPBinaryOperation.GetNodeValue(var Result: TFPExpressionResult);
var r: TFPExpressionResult; c: Integer;

  function Order(a, b: Double): Integer;
  begin
    if a < b then Order := -1 else if a > b then Order := 1 else Order := 0;
  end;

begin
  FKids[0].GetNodeValue(Result);
  { the right side only when it matters }
  if (Result.ResultType = rtBoolean) and
     (((FOp = ttAnd) and not Result.ResBoolean) or ((FOp = ttOr) and Result.ResBoolean)) then Exit;
  FKids[1].GetNodeValue(r);
  case FOp of
    ttAnd: if Result.ResultType = rtBoolean then Result.ResBoolean := r.ResBoolean
           else Result.ResInteger := Result.ResInteger and r.ResInteger;
    ttOr: if Result.ResultType = rtBoolean then Result.ResBoolean := r.ResBoolean
          else Result.ResInteger := Result.ResInteger or r.ResInteger;
    ttXor: if Result.ResultType = rtBoolean then Result.ResBoolean := Result.ResBoolean xor r.ResBoolean
           else Result.ResInteger := Result.ResInteger xor r.ResInteger;
    ttPlus:
      case Result.ResultType of
        rtInteger: Result.ResInteger := Result.ResInteger + r.ResInteger;
        rtFloat: Result.ResFloat := Result.ResFloat + r.ResFloat;
        rtCurrency: Result.ResCurrency := Result.ResCurrency + r.ResCurrency;
        rtDateTime: Result.ResDateTime := Result.ResDateTime + r.ResDateTime;
        rtString: Result.ResString := Result.ResString + r.ResString;
      end;
    ttMinus:
      case Result.ResultType of
        rtInteger: Result.ResInteger := Result.ResInteger - r.ResInteger;
        rtFloat: Result.ResFloat := Result.ResFloat - r.ResFloat;
        rtCurrency: Result.ResCurrency := Result.ResCurrency - r.ResCurrency;
        rtDateTime: Result.ResDateTime := Result.ResDateTime - r.ResDateTime;
      end;
    ttMul:
      case Result.ResultType of
        rtInteger: Result.ResInteger := Result.ResInteger * r.ResInteger;
        rtFloat: Result.ResFloat := Result.ResFloat * r.ResFloat;
        rtCurrency: Result.ResCurrency := Result.ResCurrency * r.ResCurrency;
      end;
    ttMod: Result.ResInteger := Result.ResInteger mod r.ResInteger;
    ttDiv:
      begin
        if ArgToFloat(r) = 0 then Fail(SErrDivisionByZero, [rtNames[r.ResultType]]);
        if Result.ResultType = rtCurrency then
          Result.ResCurrency := Result.ResCurrency / r.ResCurrency
        else
        begin
          Result.ResFloat := ArgToFloat(Result) / ArgToFloat(r);
          Result.ResultType := rtFloat;
        end;
      end;
    ttPower:
      begin
        Result.ResFloat := Power(ArgToFloat(Result), ArgToFloat(r));
        Result.ResultType := rtFloat;
      end;
  else
    c := 0;
    case Result.ResultType of
      rtBoolean: c := Ord(Result.ResBoolean) - Ord(r.ResBoolean);
      rtInteger: if Result.ResInteger < r.ResInteger then c := -1
                 else if Result.ResInteger > r.ResInteger then c := 1;
      rtFloat: c := Order(Result.ResFloat, r.ResFloat);
      rtCurrency:
        if Result.ResCurrency < r.ResCurrency then c := -1
        else if Result.ResCurrency > r.ResCurrency then c := 1
        else c := 0;
      rtDateTime: c := Order(Result.ResDateTime, r.ResDateTime);
      rtString: c := CompareStr(Result.ResString, r.ResString);
    end;
    Result.ResultType := rtBoolean;
    case FOp of
      ttEqual: Result.ResBoolean := c = 0;
      ttUnequal: Result.ResBoolean := c <> 0;
      ttLessThan: Result.ResBoolean := c < 0;
      ttLargerThan: Result.ResBoolean := c > 0;
      ttLessThanEqual: Result.ResBoolean := c <= 0;
      ttLargerThanEqual: Result.ResBoolean := c >= 0;
    end;
  end;
end;

{ not, minus, conversions }

constructor TFPUnaryOperator.Create(AOp: TTokenType; AOperand: TFPExprNode);
begin
  inherited Create;
  FOp := AOp;
  SetLength(FKids, 1);
  FKids[0] := AOperand;
end;

function TFPUnaryOperator.GetOperand: TFPExprNode;
begin
  Result := FKids[0];
end;

function TFPUnaryOperator.NodeType: TResultType;
begin
  Result := FKids[0].NodeType;
end;

procedure TFPUnaryOperator.Check;
begin
  inherited Check;
  if FOp = ttNot then
  begin
    if not (NodeType in [rtBoolean, rtInteger]) then
      Fail(SErrNoNOTOperation, [rtNames[NodeType], FKids[0].AsString]);
  end
  else if not (NodeType in [rtInteger, rtFloat, rtCurrency]) then
    Fail(SErrNoNegation, [rtNames[NodeType], FKids[0].AsString]);
end;

function TFPUnaryOperator.AsString: string;
begin
  Result := FKids[0].AsString;
  if FKids[0] is TFPBinaryOperation then Result := '(' + Result + ')';
  if FOp = ttNot then Result := 'not ' + Result else Result := '-' + TrimLeft(Result);
end;

procedure TFPUnaryOperator.GetNodeValue(var Result: TFPExpressionResult);
begin
  FKids[0].GetNodeValue(Result);
  if FOp = ttNot then
    if Result.ResultType = rtBoolean then Result.ResBoolean := not Result.ResBoolean
    else Result.ResInteger := not Result.ResInteger
  else
    case Result.ResultType of
      rtInteger: Result.ResInteger := -Result.ResInteger;
      rtFloat: Result.ResFloat := -Result.ResFloat;
      rtCurrency: Result.ResCurrency := -Result.ResCurrency;
    end;
end;

constructor TFPConvertNode.Create(AOperand: TFPExprNode; ATo: TResultType);
begin
  inherited Create(ttPlus, AOperand);
  FTo := ATo;
end;

procedure TFPConvertNode.Check;
begin
  FKids[0].Check;
end;

function TFPConvertNode.NodeType: TResultType;
begin
  Result := FTo;
end;

function TFPConvertNode.AsString: string;
begin
  Result := FKids[0].AsString;
end;

procedure TFPConvertNode.GetNodeValue(var Result: TFPExpressionResult);
var f: Double;
begin
  FKids[0].GetNodeValue(Result);
  f := ArgToFloat(Result);
  case FTo of
    rtFloat: Result.ResFloat := f;
    rtCurrency: if Result.ResultType = rtInteger then Result.ResCurrency := Result.ResInteger else Result.ResCurrency := f;
    rtDateTime: Result.ResDateTime := f;
  end;
  Result.ResultType := FTo;
end;

function CanConvert(a, b: TResultType): Boolean;
begin
  case a of
    rtInteger: Result := b in [rtFloat, rtCurrency, rtDateTime];
    rtFloat: Result := b in [rtCurrency, rtDateTime];
    rtCurrency: Result := b in [rtFloat, rtDateTime];
  else
    Result := False;
  end;
end;

{ if and case }

constructor TIfOperation.Create(ACondition, ALeft, ARight: TFPExprNode);
begin
  inherited Create;
  SetLength(FKids, 3);
  FKids[0] := ACondition;
  FKids[1] := ALeft;
  FKids[2] := ARight;
end;

procedure TIfOperation.Check;
begin
  inherited Check;
  if FKids[0].NodeType <> rtBoolean then Fail(SErrIFNeedsBoolean, [FKids[0].AsString]);
  if FKids[1].NodeType <> FKids[2].NodeType then
    Fail(SErrTypesDoNotMatch, [rtNames[FKids[1].NodeType], rtNames[FKids[2].NodeType],
                               FKids[1].AsString, FKids[2].AsString]);
end;

function TIfOperation.NodeType: TResultType;
begin
  Result := FKids[1].NodeType;
end;

procedure TIfOperation.GetNodeValue(var Result: TFPExpressionResult);
begin
  FKids[0].GetNodeValue(Result);
  if Result.ResBoolean then FKids[1].GetNodeValue(Result) else FKids[2].GetNodeValue(Result);
end;

function TIfOperation.AsString: string;
begin
  Result := Format('if(%s , %s , %s)', [FKids[0].AsString, FKids[1].AsString, FKids[2].AsString]);
end;

constructor TCaseOperation.Create(Args: TExprArgumentArray);
begin
  inherited Create;
  FKids := Args;
end;

procedure TCaseOperation.Check;
var i, n: Integer; k, v: TFPExprNode;
begin
  if Length(FKids) < 3 then Fail(SErrCaseNeeds3);
  if Odd(Length(FKids)) then Fail(SErrCaseEvenCount);
  inherited Check;
  i := 2;
  while i < Length(FKids) do
  begin
    n := i div 2;
    k := FKids[i];
    v := FKids[i + 1];
    if not (k is TFPConstExpression) then Fail(SErrCaseLabelNotAConst, [n, k.AsString]);
    if k.NodeType <> FKids[0].NodeType then
      Fail(SErrCaseLabelType, [n, k.AsString, rtNames[FKids[0].NodeType], rtNames[k.NodeType]]);
    if v.NodeType <> FKids[1].NodeType then
      Fail(SErrCaseValueType, [n, v.AsString, rtNames[FKids[1].NodeType], rtNames[v.NodeType]]);
    Inc(i, 2);
  end;
end;

function TCaseOperation.NodeType: TResultType;
begin
  Result := FKids[1].NodeType;
end;

procedure TCaseOperation.GetNodeValue(var Result: TFPExpressionResult);
var i: Integer; a, b: TFPExpressionResult; hit: Boolean;
begin
  FKids[0].GetNodeValue(a);
  i := 2;
  while i < Length(FKids) do
  begin
    FKids[i].GetNodeValue(b);
    case a.ResultType of
      rtBoolean: hit := a.ResBoolean = b.ResBoolean;
      rtInteger: hit := a.ResInteger = b.ResInteger;
      rtFloat: hit := a.ResFloat = b.ResFloat;
      rtCurrency: hit := a.ResCurrency = b.ResCurrency;
      rtDateTime: hit := a.ResDateTime = b.ResDateTime;
    else
      hit := a.ResString = b.ResString;
    end;
    if hit then
    begin
      FKids[i + 1].GetNodeValue(Result);
      Exit;
    end;
    Inc(i, 2);
  end;
  FKids[1].GetNodeValue(Result);
end;

function TCaseOperation.AsString: string;
var i: Integer;
begin
  Result := '';
  for i := 0 to High(FKids) do
  begin
    if i > 0 then Result := Result + ', ';
    Result := Result + FKids[i].AsString;
  end;
  Result := 'Case(' + Result + ')';
end;

{ constants }

constructor TFPConstExpression.CreateString(AValue: string);
begin
  inherited Create;
  FValue.ResultType := rtString;
  FValue.ResString := AValue;
end;

constructor TFPConstExpression.CreateInteger(AValue: Int64);
begin
  inherited Create;
  FValue.ResultType := rtInteger;
  FValue.ResInteger := AValue;
end;

constructor TFPConstExpression.CreateDateTime(AValue: TDateTime);
begin
  inherited Create;
  FValue.ResultType := rtDateTime;
  FValue.ResDateTime := AValue;
end;

constructor TFPConstExpression.CreateFloat(AValue: TExprFloat);
begin
  inherited Create;
  FValue.ResultType := rtFloat;
  FValue.ResFloat := AValue;
end;

constructor TFPConstExpression.CreateBoolean(AValue: Boolean);
begin
  inherited Create;
  FValue.ResultType := rtBoolean;
  FValue.ResBoolean := AValue;
end;

constructor TFPConstExpression.CreateCurrency(AValue: Currency);
begin
  inherited Create;
  FValue.ResultType := rtCurrency;
  FValue.ResCurrency := AValue;
end;

procedure TFPConstExpression.Check;
begin
end;

function TFPConstExpression.NodeType: TResultType;
begin
  Result := FValue.ResultType;
end;

procedure TFPConstExpression.GetNodeValue(var Result: TFPExpressionResult);
begin
  Result := FValue;
end;

function TFPConstExpression.AsString: string;
begin
  Result := '';
  case FValue.ResultType of
    rtString: Result := '''' + StringReplace(FValue.ResString, '''', '''''', [rfReplaceAll]) + '''';
    rtInteger: Result := IntToStr(FValue.ResInteger);
    rtDateTime: Result := '''' + FormatDateTime('cccc', FValue.ResDateTime) + '''';
    rtBoolean: if FValue.ResBoolean then Result := 'True' else Result := 'False';
    rtFloat: Str(FValue.ResFloat, Result);
    rtCurrency: Str(FValue.ResCurrency: 0: 4, Result);
  end;
end;

{ --- identifiers --- }

procedure TFPExprIdentifierDef.CheckResultType(const AType: TResultType);
begin
  if FValue.ResultType <> AType then Fail(SErrInvalidResultType, [rtNames[AType]]);
end;

procedure TFPExprIdentifierDef.CheckVariable;
begin
  if FIDType <> itVariable then Fail(SErrNotVariable, [FName]);
  if EventBasedVariable then FetchValue;
end;

function TFPExprIdentifierDef.EventBasedVariable: Boolean;
begin
  Result := Assigned(FOnGetVarValue) or Assigned(FOnGetVarValueCB);
end;

procedure TFPExprIdentifierDef.FetchValue;
var r: TFPExpressionResult;
begin
  r.ResString := '';
  r.ResInteger := 0;
  r.ResultType := FValue.ResultType;
  if Assigned(FOnGetVarValue) then FOnGetVarValue(r, FName) else FOnGetVarValueCB(r, FName);
  if r.ResultType <> FValue.ResultType then Fail(SErrInvalidResultType, [rtNames[r.ResultType]]);
  FValue := r;
end;

function TFPExprIdentifierDef.ArgumentCount: Integer;
begin
  Result := Length(FArgumentTypes);
end;

procedure TFPExprIdentifierDef.Assign(Source: TPersistent);
var d: TFPExprIdentifierDef;
begin
  if not (Source is TFPExprIdentifierDef) then begin inherited Assign(Source); Exit; end;
  d := TFPExprIdentifierDef(Source);
  FValue := d.FValue;
  FArgumentTypes := d.FArgumentTypes;
  FIDType := d.FIDType;
  FName := d.FName;
  FOnGetValue := d.FOnGetValue;
  FOnGetValueCB := d.FOnGetValueCB;
  FOnGetVarValue := d.FOnGetVarValue;
  FOnGetVarValueCB := d.FOnGetVarValueCB;
  FNodeClass := d.FNodeClass;
  FVariableArgumentCount := d.FVariableArgumentCount;
end;

function TFPExprIdentifierDef.GetAsBoolean: Boolean;
begin
  CheckResultType(rtBoolean);
  CheckVariable;
  Result := FValue.ResBoolean;
end;

function TFPExprIdentifierDef.GetAsDateTime: TDateTime;
begin
  CheckResultType(rtDateTime);
  CheckVariable;
  Result := FValue.ResDateTime;
end;

function TFPExprIdentifierDef.GetAsFloat: TExprFloat;
begin
  CheckResultType(rtFloat);
  CheckVariable;
  Result := FValue.ResFloat;
end;

function TFPExprIdentifierDef.GetAsCurrency: Currency;
begin
  CheckResultType(rtCurrency);
  CheckVariable;
  Result := FValue.ResCurrency;
end;

function TFPExprIdentifierDef.GetAsInteger: Int64;
begin
  CheckResultType(rtInteger);
  CheckVariable;
  Result := FValue.ResInteger;
end;

function TFPExprIdentifierDef.GetAsString: string;
begin
  CheckResultType(rtString);
  CheckVariable;
  Result := FValue.ResString;
end;

procedure TFPExprIdentifierDef.SetAsBoolean(const AValue: Boolean);
begin
  CheckVariable;
  CheckResultType(rtBoolean);
  FValue.ResBoolean := AValue;
end;

procedure TFPExprIdentifierDef.SetAsDateTime(const AValue: TDateTime);
begin
  CheckVariable;
  CheckResultType(rtDateTime);
  FValue.ResDateTime := AValue;
end;

procedure TFPExprIdentifierDef.SetAsFloat(const AValue: TExprFloat);
begin
  CheckVariable;
  CheckResultType(rtFloat);
  FValue.ResFloat := AValue;
end;

procedure TFPExprIdentifierDef.SetAsCurrency(const AValue: Currency);
begin
  CheckVariable;
  CheckResultType(rtCurrency);
  FValue.ResCurrency := AValue;
end;

procedure TFPExprIdentifierDef.SetAsInteger(const AValue: Int64);
begin
  CheckVariable;
  CheckResultType(rtInteger);
  FValue.ResInteger := AValue;
end;

procedure TFPExprIdentifierDef.SetAsString(const AValue: string);
begin
  CheckVariable;
  CheckResultType(rtString);
  FValue.ResString := AValue;
end;

function TFPExprIdentifierDef.GetResultType: TResultType;
begin
  Result := FValue.ResultType;
end;

procedure TFPExprIdentifierDef.SetResultType(const AValue: TResultType);
begin
  if AValue = FValue.ResultType then Exit;
  FValue.ResultType := AValue;
  FValue.ResString := '';
  FValue.ResInteger := 0;
end;

function TFPExprIdentifierDef.GetValue: string;
begin
  Result := '';
  case FValue.ResultType of
    rtBoolean: if FValue.ResBoolean then Result := 'True' else Result := 'False';
    rtInteger: Result := IntToStr(FValue.ResInteger);
    rtFloat: Result := FloatToStr(FValue.ResFloat, FormatSettings);
    rtCurrency: Result := CurrToStr(FValue.ResCurrency);
    rtDateTime: Result := FormatDateTime('cccc', FValue.ResDateTime);
    rtString: Result := FValue.ResString;
  end;
end;

procedure TFPExprIdentifierDef.SetValue(const AValue: string);
begin
  if AValue = '' then
  begin
    FValue.ResString := '';
    FValue.ResInteger := 0;
    Exit;
  end;
  case FValue.ResultType of
    rtBoolean:
      begin
        FValue.ResBoolean := SameText(AValue, 'True');
        if not FValue.ResBoolean and not SameText(AValue, 'False') then
          Fail(SErrInvalidArgumentType, [0, 'boolean', AValue]);
      end;
    rtInteger: FValue.ResInteger := StrToInt64(AValue);
    rtFloat: if not ReadFloat(AValue, FValue.ResFloat) then Fail(SErrInvalidFloat, [AValue]);
    rtCurrency: FValue.ResCurrency := StrToCurr(AValue);
    rtDateTime: FValue.ResDateTime := StrToDateTime(AValue);
    rtString: FValue.ResString := AValue;
  end;
end;

procedure TFPExprIdentifierDef.SetArgumentTypes(const AValue: string);
var i: Integer;
begin
  for i := 1 to Length(AValue) do CharToResultType(AValue[i]);
  FArgumentTypes := UpperCase(AValue);
end;

procedure TFPExprIdentifierDef.SetName(const AValue: ShortString);
var c: TFPExprIdentifierDefs; i: Integer;
begin
  if AValue = FName then Exit;
  if Collection is TFPExprIdentifierDefs then
  begin
    c := TFPExprIdentifierDefs(Collection);
    i := c.IndexOfIdentifier(AValue);
    if (i >= 0) and (c[i] <> Self) then Fail(SErrDuplicateIdentifier, [AValue]);
  end;
  FName := AValue;
end;

procedure TFPBuiltInExprIdentifierDef.Assign(Source: TPersistent);
begin
  inherited Assign(Source);
  if Source is TFPBuiltInExprIdentifierDef then FCategory := TFPBuiltInExprIdentifierDef(Source).FCategory;
end;

function TFPExprIdentifierDefs.GetI(AIndex: Integer): TFPExprIdentifierDef;
begin
  Result := TFPExprIdentifierDef(Items[AIndex]);
end;

procedure TFPExprIdentifierDefs.SetI(AIndex: Integer; const AValue: TFPExprIdentifierDef);
begin
  Items[AIndex] := AValue;
end;

function TFPExprIdentifierDefs.IndexOfIdentifier(const AName: ShortString): Integer;
begin
  for Result := 0 to Count - 1 do
    if CompareText(GetI(Result).FName, AName) = 0 then Exit;
  Result := -1;
end;

function TFPExprIdentifierDefs.FindIdentifier(const AName: ShortString): TFPExprIdentifierDef;
var i: Integer;
begin
  i := IndexOfIdentifier(AName);
  if i < 0 then Result := nil else Result := GetI(i);
end;

function TFPExprIdentifierDefs.IdentifierByName(const AName: ShortString): TFPExprIdentifierDef;
begin
  Result := FindIdentifier(AName);
  if Result = nil then Fail(SErrUnknownIdentifier, [AName]);
end;

function TFPExprIdentifierDefs.NewDef(const AName: ShortString; AIDType: TIdentifierType; AResultType: TResultType): TFPExprIdentifierDef;
begin
  if IndexOfIdentifier(AName) >= 0 then Fail(SErrDuplicateIdentifier, [AName]);
  Result := TFPExprIdentifierDef(Add);
  Result.FName := AName;
  Result.FIDType := AIDType;
  Result.FValue.ResultType := AResultType;
end;

function TFPExprIdentifierDefs.AddVariable(const AName: ShortString; AResultType: TResultType; ACallback: TFPExprVariableCallBack): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, AResultType);
  Result.FOnGetVarValueCB := ACallback;
end;

function TFPExprIdentifierDefs.AddVariable(const AName: ShortString; AResultType: TResultType; ACallback: TFPExprVariableEvent): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, AResultType);
  Result.FOnGetVarValue := ACallback;
end;

function TFPExprIdentifierDefs.AddVariable(const AName: ShortString; AResultType: TResultType; AValue: string): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, AResultType);
  Result.Value := AValue;
end;

function TFPExprIdentifierDefs.AddBooleanVariable(const AName: ShortString; AValue: Boolean): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, rtBoolean);
  Result.FValue.ResBoolean := AValue;
end;

function TFPExprIdentifierDefs.AddIntegerVariable(const AName: ShortString; AValue: Integer): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, rtInteger);
  Result.FValue.ResInteger := AValue;
end;

function TFPExprIdentifierDefs.AddFloatVariable(const AName: ShortString; AValue: TExprFloat): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, rtFloat);
  Result.FValue.ResFloat := AValue;
end;

function TFPExprIdentifierDefs.AddCurrencyVariable(const AName: ShortString; AValue: Currency): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, rtCurrency);
  Result.FValue.ResCurrency := AValue;
end;

function TFPExprIdentifierDefs.AddStringVariable(const AName: ShortString; AValue: string): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, rtString);
  Result.FValue.ResString := AValue;
end;

function TFPExprIdentifierDefs.AddDateTimeVariable(const AName: ShortString; AValue: TDateTime): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itVariable, rtDateTime);
  Result.FValue.ResDateTime := AValue;
end;

function TFPExprIdentifierDefs.AddFunction(const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionCallBack): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itFunctionCallBack, CharToResultType(AResultType));
  Result.ParameterTypes := AParamTypes;
  Result.FOnGetValueCB := ACallBack;
end;

function TFPExprIdentifierDefs.AddFunction(const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionEvent): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itFunctionHandler, CharToResultType(AResultType));
  Result.ParameterTypes := AParamTypes;
  Result.FOnGetValue := ACallBack;
end;

function TFPExprIdentifierDefs.AddFunction(const AName: ShortString; const AResultType: Char; const AParamTypes: string; ANodeClass: TFPExprFunctionClass): TFPExprIdentifierDef;
begin
  Result := NewDef(AName, itFunctionNode, CharToResultType(AResultType));
  Result.ParameterTypes := AParamTypes;
  Result.FNodeClass := ANodeClass;
end;

{ --- variables and calls --- }

function TFPExprIdentifierNode.NodeType: TResultType;
begin
  Result := FID.FValue.ResultType;
end;

constructor TFPExprVariable.CreateIdentifier(AID: TFPExprIdentifierDef);
begin
  inherited Create;
  FID := AID;
end;

procedure TFPExprVariable.Check;
begin
end;

function TFPExprVariable.AsString: string;
begin
  Result := FID.FName;
end;

procedure TFPExprVariable.GetNodeValue(var Result: TFPExpressionResult);
begin
  if FID.EventBasedVariable then FID.FetchValue;
  Result := FID.FValue;
end;

constructor TFPExprFunction.CreateFunction(AID: TFPExprIdentifierDef; const Args: TExprArgumentArray);
begin
  inherited Create;
  FID := AID;
  FKids := Args;
  SetLength(FArgumentParams, Length(Args));
end;

procedure TFPExprFunction.Check;
var i, n: Integer; t: TResultType;
begin
  inherited Check;
  n := FID.ArgumentCount;
  if (Length(FKids) <> n) and not (FID.FVariableArgumentCount and (Length(FKids) >= n)) then
    Fail(SErrInvalidArgumentCount, [FID.FName]);
  for i := 0 to High(FKids) do
  begin
    { more arguments than types: the last one goes on }
    if n = 0 then Break;
    if i < n then t := CharToResultType(FID.FArgumentTypes[i + 1])
    else t := CharToResultType(FID.FArgumentTypes[n]);
    if FKids[i].NodeType = t then Continue;
    if not CanConvert(FKids[i].NodeType, t) then
      Fail(SErrInvalidArgumentType, [i + 1, rtNames[t], rtNames[FKids[i].NodeType]]);
    FKids[i] := TFPConvertNode.Create(FKids[i], t);
  end;
end;

procedure TFPExprFunction.CalcParams;
var i: Integer;
begin
  for i := 0 to High(FKids) do FKids[i].GetNodeValue(FArgumentParams[i]);
end;

procedure TFPExprFunction.GetNodeValue(var Result: TFPExpressionResult);
begin
  Result.ResString := '';
  Result.ResultType := NodeType;
  CalcParams;
  if Assigned(FID.FOnGetValueCB) then FID.FOnGetValueCB(Result, FArgumentParams)
  else if Assigned(FID.FOnGetValue) then FID.FOnGetValue(Result, FArgumentParams);
  Result.ResultType := NodeType;
end;

function TFPExprFunction.AsString: string;
var i: Integer;
begin
  Result := '';
  for i := 0 to High(FKids) do
  begin
    if i > 0 then Result := Result + ',';
    Result := Result + FKids[i].AsString;
  end;
  if Result <> '' then Result := '(' + Result + ')';
  Result := FID.FName + Result;
end;

{ --- aggregates --- }

class function TAggregateExpr.IsAggregate: Boolean;
begin
  Result := True;
end;

procedure TAggregateExpr.InitAggregate;
begin
  inherited InitAggregate;
  FResult.ResString := '';
  FResult.ResInteger := 0;
  FResult.ResultType := NodeType;
end;

procedure TAggregateExpr.GetNodeValue(var Result: TFPExpressionResult);
begin
  FResult.ResultType := NodeType;
  Result := FResult;
end;

procedure TAggregateMin.InitAggregate;
begin
  inherited InitAggregate;
  FFirst := True;
end;

procedure TAggregateMin.UpdateAggregate;
begin
  CalcParams;
  if FFirst or (FArgumentParams[0].ResFloat < FResult.ResFloat) then FResult.ResFloat := FArgumentParams[0].ResFloat;
  FFirst := False;
end;

procedure TAggregateMax.UpdateAggregate;
begin
  CalcParams;
  if FFirst or (FArgumentParams[0].ResFloat > FResult.ResFloat) then FResult.ResFloat := FArgumentParams[0].ResFloat;
  FFirst := False;
end;

procedure TAggregateSum.UpdateAggregate;
begin
  CalcParams;
  FResult.ResFloat := FResult.ResFloat + FArgumentParams[0].ResFloat;
end;

procedure TAggregateAvg.InitAggregate;
begin
  inherited InitAggregate;
  FCount := 0;
end;

procedure TAggregateAvg.UpdateAggregate;
begin
  inherited UpdateAggregate;
  Inc(FCount);
end;

procedure TAggregateAvg.GetNodeValue(var Result: TFPExpressionResult);
begin
  inherited GetNodeValue(Result);
  if FCount > 0 then Result.ResFloat := Result.ResFloat / FCount;
end;

procedure TAggregateCount.UpdateAggregate;
begin
  Inc(FResult.ResInteger);
end;

{ --- the parser --- }

constructor TFPExpressionParser.Create(AOwner: TComponent);
begin
  inherited Create(AOwner);
  FIdentifiers := TFPExprIdentifierDefs.Create(TFPExprIdentifierDef);
  FIdentifiers.FParser := Self;
  FScanner := TFPExpressionScanner.Create;
end;

destructor TFPExpressionParser.Destroy;
begin
  FExprNode.Free;
  FIdentifiers.Free;
  FScanner.Free;
  inherited Destroy;
end;

procedure TFPExpressionParser.ParserError(Msg: string);
begin
  Fail(Msg);
end;

class function TFPExpressionParser.BuiltinsManager: TExprBuiltInManager;
begin
  Result := BuiltinIdentifiers;
end;

procedure TFPExpressionParser.SetIdentifiers(const AValue: TFPExprIdentifierDefs);
begin
  FIdentifiers.Assign(AValue);
end;

function TFPExpressionParser.IdentifierByName(const AName: ShortString): TFPExprIdentifierDef;
var b: TFPBuiltInExprIdentifierDef;
begin
  Result := FIdentifiers.FindIdentifier(AName);
  if (Result <> nil) or (FBuiltIns = []) then Exit;
  b := BuiltinsManager.FindIdentifier(AName);
  if (b <> nil) and (b.Category in FBuiltIns) then Result := b;
end;

procedure TFPExpressionParser.Clear;
begin
  FExpression := '';
  FreeAndNil(FExprNode);
end;

procedure TFPExpressionParser.SetExpression(const AValue: string);
var n: TFPExprNode;
begin
  if AValue = FExpression then Exit;
  FreeAndNil(FExprNode);
  FExpression := AValue;
  if AValue = '' then Exit;
  FScanner.Source := AValue;
  FScanner.GetToken;
  n := Level1;
  try
    if FScanner.TokenType <> ttEOF then
      Fail(SErrUnterminatedExpression, [FScanner.Pos, FScanner.Token]);
    n.Check;
  except
    n.Free;
    raise;
  end;
  FExprNode := n;
end;

procedure TFPExpressionParser.Expect(t: TTokenType; const msg: string);
begin
  if FScanner.TokenType <> t then Fail(msg, [FScanner.Pos, FScanner.Token]);
end;

{ the two sides of an operation get one type, when a number can take the other's }
procedure TFPExpressionParser.Match(var l, r: TFPExprNode);
var a, b: TResultType;
begin
  a := l.NodeType;
  b := r.NodeType;
  if a = b then Exit;
  { a currency beside a float is a float }
  if CanConvert(a, b) and not ((a = rtFloat) and (b = rtCurrency)) then l := TFPConvertNode.Create(l, b)
  else if CanConvert(b, a) then r := TFPConvertNode.Create(r, a);
end;

function TFPExpressionParser.Level1: TFPExprNode;
var op: TTokenType; r: TFPExprNode;
begin
  if FScanner.TokenType = ttNot then
  begin
    FScanner.GetToken;
    Result := TFPUnaryOperator.Create(ttNot, Level2);
  end
  else
    Result := Level2;
  try
    while FScanner.TokenType in [ttAnd, ttOr, ttXor] do
    begin
      op := FScanner.TokenType;
      FScanner.GetToken;
      r := Level2;
      Result := TFPBinaryOperation.Create(op, Result, r);
    end;
  except
    Result.Free;
    raise;
  end;
end;

function TFPExpressionParser.Level2: TFPExprNode;
var op: TTokenType; r: TFPExprNode;
begin
  Result := Level3;
  if not (FScanner.TokenType in ttComparisons) then Exit;
  try
    op := FScanner.TokenType;
    FScanner.GetToken;
    r := Level3;
    Match(Result, r);
    Result := TFPBinaryOperation.Create(op, Result, r);
  except
    Result.Free;
    raise;
  end;
end;

function TFPExpressionParser.Level3: TFPExprNode;
var op: TTokenType; r: TFPExprNode;
begin
  Result := Level4;
  try
    while FScanner.TokenType in [ttPlus, ttMinus] do
    begin
      op := FScanner.TokenType;
      FScanner.GetToken;
      r := Level4;
      Match(Result, r);
      Result := TFPBinaryOperation.Create(op, Result, r);
    end;
  except
    Result.Free;
    raise;
  end;
end;

function TFPExpressionParser.Level4: TFPExprNode;
var op: TTokenType; r: TFPExprNode;
begin
  Result := Level5;
  try
    while FScanner.TokenType in [ttMul, ttDiv, ttMod] do
    begin
      op := FScanner.TokenType;
      FScanner.GetToken;
      r := Level5;
      Match(Result, r);
      Result := TFPBinaryOperation.Create(op, Result, r);
    end;
  except
    Result.Free;
    raise;
  end;
end;

{ a sign stands before a power: -2^2 is -4 }
function TFPExpressionParser.Level5: TFPExprNode;
var op: TTokenType;
begin
  op := FScanner.TokenType;
  if op in [ttPlus, ttMinus] then FScanner.GetToken;
  Result := Level6;
  if op = ttMinus then Result := TFPUnaryOperator.Create(ttMinus, Result);
end;

function TFPExpressionParser.Level6: TFPExprNode;
var r: TFPExprNode;
begin
  Result := Primitive;
  if FScanner.TokenType <> ttPower then Exit;
  try
    FScanner.GetToken;
    r := Level5;
    Match(Result, r);
    Result := TFPBinaryOperation.Create(ttPower, Result, r);
  except
    Result.Free;
    raise;
  end;
end;

{ behind the name: ( a, b ). n arguments, or n and more when negative }
function TFPExpressionParser.Arguments(n: Integer): TExprArgumentArray;
var i, least: Integer; open: Boolean;
begin
  Result := nil;
  Expect(ttLeft, SErrLeftBracketExpected);
  open := n < 0;
  least := Abs(n);
  try
    repeat
      FScanner.GetToken;
      i := Length(Result);
      SetLength(Result, i + 1);
      Result[i] := nil;
      Result[i] := Level1;
      if i + 1 < least then Expect(ttComma, SErrCommaExpected)
      else if not open or (FScanner.TokenType <> ttComma) then
      begin
        Expect(ttRight, SErrBracketExpected);
        Break;
      end;
    until False;
    FScanner.GetToken;
  except
    for i := 0 to High(Result) do Result[i].Free;
    raise;
  end;
end;

function TFPExpressionParser.Primitive: TFPExprNode;
var a: TExprArgumentArray; id: TFPExprIdentifierDef; n: Int64; f: TExprFloat; s: string;
begin
  Result := nil;
  s := FScanner.Token;
  case FScanner.TokenType of
    ttLeft:
      begin
        FScanner.GetToken;
        Result := Level1;
        try
          Expect(ttRight, SErrBracketExpected);
          FScanner.GetToken;
        except
          Result.Free;
          raise;
        end;
        Exit;
      end;
    ttNumber:
      if TryStrToInt64(s, n) then Result := TFPConstExpression.CreateInteger(n)
      else if ReadFloat(s, f) then Result := TFPConstExpression.CreateFloat(f)
      else Fail(SErrInvalidFloat, [s]);
    ttString: Result := TFPConstExpression.CreateString(s);
    ttTrue: Result := TFPConstExpression.CreateBoolean(True);
    ttFalse: Result := TFPConstExpression.CreateBoolean(False);
    ttIf:
      begin
        FScanner.GetToken;
        a := Arguments(3);
        Result := TIfOperation.Create(a[0], a[1], a[2]);
        Exit;
      end;
    ttCase:
      begin
        FScanner.GetToken;
        Result := TCaseOperation.Create(Arguments(-3));
        Exit;
      end;
    ttIdentifier:
      begin
        id := IdentifierByName(s);
        if id = nil then Fail(SErrUnknownIdentifier, [s]);
        FScanner.GetToken;
        if id.IdentifierType = itVariable then
        begin
          Result := TFPExprVariable.CreateIdentifier(id);
          Exit;
        end;
        a := nil;
        if id.VariableArgumentCount then a := Arguments(-id.ArgumentCount)
        else if id.ArgumentCount > 0 then a := Arguments(id.ArgumentCount);
        if (id.IdentifierType = itFunctionNode) and (id.NodeType <> nil) then
          Result := id.NodeType.CreateFunction(id, a)
        else
          Result := TFPExprFunction.CreateFunction(id, a);
        Exit;
      end;
    ttEOF: Fail(SErrUnexpectedEndOfExpression);
  else
    Fail(SErrUnknownTokenAtPos, [FScanner.Pos, s]);
  end;
  try
    FScanner.GetToken;
  except
    Result.Free;
    raise;
  end;
end;

procedure TFPExpressionParser.EvaluateExpression(out Result: TFPExpressionResult);
begin
  if FExpression = '' then Fail(SErrInExpressionEmpty);
  if FExprNode = nil then Fail(SErrInExpression);
  Result := FExprNode.NodeValue;
end;

function TFPExpressionParser.Evaluate: TFPExpressionResult;
begin
  EvaluateExpression(Result);
end;

function TFPExpressionParser.ExtractNode(var N: TFPExprNode): Boolean;
begin
  Result := FExprNode <> nil;
  if not Result then Exit;
  N := FExprNode;
  FExprNode := nil;
  FExpression := '';
end;

function TFPExpressionParser.ResultType: TResultType;
begin
  if FExprNode = nil then Fail(SErrInExpression);
  Result := FExprNode.NodeType;
end;

function TFPExpressionParser.HasAggregate: Boolean;
begin
  Result := (FExprNode <> nil) and FExprNode.HasAggregate;
end;

procedure TFPExpressionParser.InitAggregate;
begin
  if FExprNode <> nil then FExprNode.InitAggregate;
end;

procedure TFPExpressionParser.UpdateAggregate;
begin
  if FExprNode <> nil then FExprNode.UpdateAggregate;
end;

procedure TFPExpressionParser.CheckResultType(const Res: TFPExpressionResult; AType: TResultType);
begin
  if Res.ResultType <> AType then Fail(SErrInvalidResultType, [rtNames[Res.ResultType]]);
end;

function TFPExpressionParser.GetAsBoolean: Boolean;
var r: TFPExpressionResult;
begin
  EvaluateExpression(r);
  CheckResultType(r, rtBoolean);
  Result := r.ResBoolean;
end;

function TFPExpressionParser.GetAsDateTime: TDateTime;
var r: TFPExpressionResult;
begin
  EvaluateExpression(r);
  CheckResultType(r, rtDateTime);
  Result := r.ResDateTime;
end;

function TFPExpressionParser.GetAsFloat: TExprFloat;
var r: TFPExpressionResult;
begin
  EvaluateExpression(r);
  if not (r.ResultType in [rtInteger, rtCurrency]) then CheckResultType(r, rtFloat);
  Result := ArgToFloat(r);
end;

function TFPExpressionParser.GetAsCurrency: Currency;
var r: TFPExpressionResult;
begin
  EvaluateExpression(r);
  if not (r.ResultType in [rtInteger, rtFloat]) then CheckResultType(r, rtCurrency);
  Result := ArgToFloat(r);
end;

function TFPExpressionParser.GetAsInteger: Int64;
var r: TFPExpressionResult;
begin
  EvaluateExpression(r);
  CheckResultType(r, rtInteger);
  Result := r.ResInteger;
end;

function TFPExpressionParser.GetAsString: string;
var r: TFPExpressionResult;
begin
  EvaluateExpression(r);
  CheckResultType(r, rtString);
  Result := r.ResString;
end;

{ --- the builtin identifiers --- }

var
  Manager: TExprBuiltInManager = nil;

function BuiltinIdentifiers: TExprBuiltInManager;
begin
  if Manager = nil then
  begin
    Manager := TExprBuiltInManager.Create(nil);
    RegisterStdBuiltins(Manager);
  end;
  Result := Manager;
end;

constructor TExprBuiltInManager.Create(AOwner: TComponent);
begin
  inherited Create(AOwner);
  FDefs := TFPExprIdentifierDefs.Create(TFPBuiltInExprIdentifierDef);
end;

destructor TExprBuiltInManager.Destroy;
begin
  FDefs.Free;
  inherited Destroy;
end;

function TExprBuiltInManager.GetCount: Integer;
begin
  Result := FDefs.Count;
end;

function TExprBuiltInManager.GetI(AIndex: Integer): TFPBuiltInExprIdentifierDef;
begin
  Result := TFPBuiltInExprIdentifierDef(FDefs[AIndex]);
end;

function TExprBuiltInManager.IndexOfIdentifier(const AName: ShortString): Integer;
begin
  Result := FDefs.IndexOfIdentifier(AName);
end;

function TExprBuiltInManager.FindIdentifier(const AName: ShortString): TFPBuiltInExprIdentifierDef;
begin
  Result := TFPBuiltInExprIdentifierDef(FDefs.FindIdentifier(AName));
end;

function TExprBuiltInManager.IdentifierByName(const AName: ShortString): TFPBuiltInExprIdentifierDef;
begin
  Result := TFPBuiltInExprIdentifierDef(FDefs.IdentifierByName(AName));
end;

function TExprBuiltInManager.Categorized(d: TFPExprIdentifierDef; c: TBuiltInCategory): TFPBuiltInExprIdentifierDef;
begin
  Result := TFPBuiltInExprIdentifierDef(d);
  Result.FCategory := c;
end;

function TExprBuiltInManager.AddVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AResultType: TResultType; AValue: string): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddVariable(AName, AResultType, AValue), ACategory);
end;

function TExprBuiltInManager.AddBooleanVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: Boolean): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddBooleanVariable(AName, AValue), ACategory);
end;

function TExprBuiltInManager.AddIntegerVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: Integer): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddIntegerVariable(AName, AValue), ACategory);
end;

function TExprBuiltInManager.AddFloatVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: TExprFloat): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddFloatVariable(AName, AValue), ACategory);
end;

function TExprBuiltInManager.AddCurrencyVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: Currency): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddCurrencyVariable(AName, AValue), ACategory);
end;

function TExprBuiltInManager.AddStringVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: string): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddStringVariable(AName, AValue), ACategory);
end;

function TExprBuiltInManager.AddDateTimeVariable(const ACategory: TBuiltInCategory; const AName: ShortString; AValue: TDateTime): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddDateTimeVariable(AName, AValue), ACategory);
end;

function TExprBuiltInManager.AddFunction(const ACategory: TBuiltInCategory; const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionCallBack): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddFunction(AName, AResultType, AParamTypes, ACallBack), ACategory);
end;

function TExprBuiltInManager.AddFunction(const ACategory: TBuiltInCategory; const AName: ShortString; const AResultType: Char; const AParamTypes: string; ACallBack: TFPExprFunctionEvent): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddFunction(AName, AResultType, AParamTypes, ACallBack), ACategory);
end;

function TExprBuiltInManager.AddFunction(const ACategory: TBuiltInCategory; const AName: ShortString; const AResultType: Char; const AParamTypes: string; ANodeClass: TFPExprFunctionClass): TFPBuiltInExprIdentifierDef;
begin
  Result := Categorized(FDefs.AddFunction(AName, AResultType, AParamTypes, ANodeClass), ACategory);
end;

procedure TExprBuiltInManager.Delete(AIndex: Integer);
begin
  FDefs.Delete(AIndex);
end;

function TExprBuiltInManager.Remove(aIdentifier: string): Integer;
begin
  Result := IndexOfIdentifier(aIdentifier);
  if Result >= 0 then Delete(Result);
end;

{ --- what they do; R is the result, A the arguments --- }

procedure BCos(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Cos(A[0].ResFloat); end;
procedure BSin(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Sin(A[0].ResFloat); end;
procedure BArcTan(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := ArcTan(A[0].ResFloat); end;
procedure BAbs(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Abs(A[0].ResFloat); end;
procedure BSqr(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := A[0].ResFloat * A[0].ResFloat; end;
procedure BSqrt(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Sqrt(A[0].ResFloat); end;
procedure BExp(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Exp(A[0].ResFloat); end;
procedure BLn(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Ln(A[0].ResFloat); end;
procedure BLog(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Log10(A[0].ResFloat); end;
procedure BFrac(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Frac(A[0].ResFloat); end;
procedure BInt(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := Int(A[0].ResFloat); end;
procedure BRound(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := Round(A[0].ResFloat); end;
procedure BTrunc(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := Trunc(A[0].ResFloat); end;

procedure BLength(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := Length(A[0].ResString); end;
procedure BCopy(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := Copy(A[0].ResString, A[1].ResInteger, A[2].ResInteger); end;
procedure BDelete(var R: TFPExpressionResult; const A: TExprParameterArray);
begin
  R.ResString := A[0].ResString;
  Delete(R.ResString, A[1].ResInteger, A[2].ResInteger);
end;
procedure BPos(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := Pos(A[0].ResString, A[1].ResString); end;
procedure BLower(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := LowerCase(A[0].ResString); end;
procedure BUpper(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := UpperCase(A[0].ResString); end;
procedure BReplace(var R: TFPExpressionResult; const A: TExprParameterArray);
var f: TReplaceFlags;
begin
  f := [];
  if A[3].ResBoolean then Include(f, rfReplaceAll);
  if A[4].ResBoolean then Include(f, rfIgnoreCase);
  R.ResString := StringReplace(A[0].ResString, A[1].ResString, A[2].ResString, f);
end;
procedure BCompare(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := CompareText(A[0].ResString, A[1].ResString); end;

procedure BDate(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := Date; end;
procedure BTime(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := Time; end;
procedure BNow(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := Now; end;
procedure BDayOfWeek(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DayOfWeek(A[0].ResDateTime); end;

function DatePart(d: TDateTime; k: Integer): Integer;
var p: array[1..7] of Word;
begin
  DecodeDate(d, p[1], p[2], p[3]);
  DecodeTime(d, p[4], p[5], p[6], p[7]);
  Result := p[k];
end;

procedure BYear(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DatePart(A[0].ResDateTime, 1); end;
procedure BMonth(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DatePart(A[0].ResDateTime, 2); end;
procedure BDay(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DatePart(A[0].ResDateTime, 3); end;
procedure BHour(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DatePart(A[0].ResDateTime, 4); end;
procedure BMin(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DatePart(A[0].ResDateTime, 5); end;
procedure BSec(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DatePart(A[0].ResDateTime, 6); end;
procedure BMSec(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := DatePart(A[0].ResDateTime, 7); end;
procedure BEncDate(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := EncodeDate(A[0].ResInteger, A[1].ResInteger, A[2].ResInteger); end;
procedure BEncTime(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := EncodeTime(A[0].ResInteger, A[1].ResInteger, A[2].ResInteger, A[3].ResInteger); end;
procedure BEncDateTime(var R: TFPExpressionResult; const A: TExprParameterArray);
begin
  R.ResDateTime := EncodeDate(A[0].ResInteger, A[1].ResInteger, A[2].ResInteger) +
    EncodeTime(A[3].ResInteger, A[4].ResInteger, A[5].ResInteger, A[6].ResInteger);
end;
procedure BShortDay(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := FormatSettings.ShortDayNames[A[0].ResInteger]; end;
procedure BShortMonth(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := FormatSettings.ShortMonthNames[A[0].ResInteger]; end;
procedure BLongDay(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := FormatSettings.LongDayNames[A[0].ResInteger]; end;
procedure BLongMonth(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := FormatSettings.LongMonthNames[A[0].ResInteger]; end;

procedure BShl(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := A[0].ResInteger shl A[1].ResInteger; end;
procedure BShr(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := A[0].ResInteger shr A[1].ResInteger; end;
procedure BIfS(var R: TFPExpressionResult; const A: TExprParameterArray); begin if A[0].ResBoolean then R.ResString := A[1].ResString else R.ResString := A[2].ResString; end;
procedure BIfF(var R: TFPExpressionResult; const A: TExprParameterArray); begin if A[0].ResBoolean then R.ResFloat := A[1].ResFloat else R.ResFloat := A[2].ResFloat; end;
procedure BIfD(var R: TFPExpressionResult; const A: TExprParameterArray); begin if A[0].ResBoolean then R.ResDateTime := A[1].ResDateTime else R.ResDateTime := A[2].ResDateTime; end;
procedure BIfI(var R: TFPExpressionResult; const A: TExprParameterArray); begin if A[0].ResBoolean then R.ResInteger := A[1].ResInteger else R.ResInteger := A[2].ResInteger; end;

procedure BIntToStr(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := IntToStr(A[0].ResInteger); end;
procedure BStrToInt(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := StrToInt64(A[0].ResString); end;
procedure BStrToIntDef(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResInteger := StrToInt64Def(A[0].ResString, A[1].ResInteger); end;
procedure BFloatToStr(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := FloatToStr(A[0].ResFloat); end;
procedure BStrToFloat(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := StrToFloat(A[0].ResString); end;
procedure BStrToFloatDef(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResFloat := StrToFloatDef(A[0].ResString, A[1].ResFloat); end;
procedure BBoolToStr(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := BoolToStr(A[0].ResBoolean); end;
procedure BStrToBool(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResBoolean := StrToBool(A[0].ResString); end;
procedure BStrToBoolDef(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResBoolean := StrToBoolDef(A[0].ResString, A[1].ResBoolean); end;
procedure BDateToStr(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := DateToStr(A[0].ResDateTime); end;
procedure BTimeToStr(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := TimeToStr(A[0].ResDateTime); end;
procedure BStrToDate(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := StrToDate(A[0].ResString); end;
procedure BStrToDateDef(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := StrToDateDef(A[0].ResString, A[1].ResDateTime); end;
procedure BStrToTime(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := StrToTime(A[0].ResString); end;
procedure BStrToTimeDef(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := StrToTimeDef(A[0].ResString, A[1].ResDateTime); end;
procedure BStrToDateTime(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := StrToDateTime(A[0].ResString); end;
procedure BStrToDateTimeDef(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResDateTime := StrToDateTimeDef(A[0].ResString, A[1].ResDateTime); end;
procedure BFormatFloat(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := FormatFloat(A[0].ResString, A[1].ResFloat); end;
procedure BFormatDateTime(var R: TFPExpressionResult; const A: TExprParameterArray); begin R.ResString := FormatDateTime(A[0].ResString, A[1].ResDateTime); end;

procedure RegisterStdBuiltins(AManager: TExprBuiltInManager; Categories: TBuiltInCategories);

  procedure F(c: TBuiltInCategory; const n: string; t: Char; const p: string; cb: TFPExprFunctionCallBack);
  begin
    if c in Categories then AManager.AddFunction(c, n, t, p, cb);
  end;

  procedure G(const n: string; t: Char; const p: string; nc: TFPExprFunctionClass);
  begin
    if bcAggregate in Categories then AManager.AddFunction(bcAggregate, n, t, p, nc);
  end;

begin
  if bcMath in Categories then AManager.AddFloatVariable(bcMath, 'pi', Pi);
  F(bcMath, 'cos', 'F', 'F', @BCos);
  F(bcMath, 'sin', 'F', 'F', @BSin);
  F(bcMath, 'arctan', 'F', 'F', @BArcTan);
  F(bcMath, 'abs', 'F', 'F', @BAbs);
  F(bcMath, 'sqr', 'F', 'F', @BSqr);
  F(bcMath, 'sqrt', 'F', 'F', @BSqrt);
  F(bcMath, 'exp', 'F', 'F', @BExp);
  F(bcMath, 'ln', 'F', 'F', @BLn);
  F(bcMath, 'log', 'F', 'F', @BLog);
  F(bcMath, 'frac', 'F', 'F', @BFrac);
  F(bcMath, 'int', 'F', 'F', @BInt);
  F(bcMath, 'round', 'I', 'F', @BRound);
  F(bcMath, 'trunc', 'I', 'F', @BTrunc);
  F(bcStrings, 'length', 'I', 'S', @BLength);
  F(bcStrings, 'copy', 'S', 'SII', @BCopy);
  F(bcStrings, 'delete', 'S', 'SII', @BDelete);
  F(bcStrings, 'pos', 'I', 'SS', @BPos);
  F(bcStrings, 'lowercase', 'S', 'S', @BLower);
  F(bcStrings, 'uppercase', 'S', 'S', @BUpper);
  F(bcStrings, 'stringreplace', 'S', 'SSSBB', @BReplace);
  F(bcStrings, 'comparetext', 'I', 'SS', @BCompare);
  F(bcDateTime, 'date', 'D', '', @BDate);
  F(bcDateTime, 'time', 'D', '', @BTime);
  F(bcDateTime, 'now', 'D', '', @BNow);
  F(bcDateTime, 'dayofweek', 'I', 'D', @BDayOfWeek);
  F(bcDateTime, 'extractyear', 'I', 'D', @BYear);
  F(bcDateTime, 'extractmonth', 'I', 'D', @BMonth);
  F(bcDateTime, 'extractday', 'I', 'D', @BDay);
  F(bcDateTime, 'extracthour', 'I', 'D', @BHour);
  F(bcDateTime, 'extractmin', 'I', 'D', @BMin);
  F(bcDateTime, 'extractsec', 'I', 'D', @BSec);
  F(bcDateTime, 'extractmsec', 'I', 'D', @BMSec);
  F(bcDateTime, 'encodedate', 'D', 'III', @BEncDate);
  F(bcDateTime, 'encodetime', 'D', 'IIII', @BEncTime);
  F(bcDateTime, 'encodedatetime', 'D', 'IIIIIII', @BEncDateTime);
  F(bcDateTime, 'shortdayname', 'S', 'I', @BShortDay);
  F(bcDateTime, 'shortmonthname', 'S', 'I', @BShortMonth);
  F(bcDateTime, 'longdayname', 'S', 'I', @BLongDay);
  F(bcDateTime, 'longmonthname', 'S', 'I', @BLongMonth);
  F(bcBoolean, 'shl', 'I', 'II', @BShl);
  F(bcBoolean, 'shr', 'I', 'II', @BShr);
  F(bcBoolean, 'IFS', 'S', 'BSS', @BIfS);
  F(bcBoolean, 'IFF', 'F', 'BFF', @BIfF);
  F(bcBoolean, 'IFD', 'D', 'BDD', @BIfD);
  F(bcBoolean, 'IFI', 'I', 'BII', @BIfI);
  F(bcConversion, 'inttostr', 'S', 'I', @BIntToStr);
  F(bcConversion, 'strtoint', 'I', 'S', @BStrToInt);
  F(bcConversion, 'strtointdef', 'I', 'SI', @BStrToIntDef);
  F(bcConversion, 'floattostr', 'S', 'F', @BFloatToStr);
  F(bcConversion, 'strtofloat', 'F', 'S', @BStrToFloat);
  F(bcConversion, 'strtofloatdef', 'F', 'SF', @BStrToFloatDef);
  F(bcConversion, 'booltostr', 'S', 'B', @BBoolToStr);
  F(bcConversion, 'strtobool', 'B', 'S', @BStrToBool);
  F(bcConversion, 'strtobooldef', 'B', 'SB', @BStrToBoolDef);
  F(bcConversion, 'datetostr', 'S', 'D', @BDateToStr);
  F(bcConversion, 'timetostr', 'S', 'D', @BTimeToStr);
  F(bcConversion, 'strtodate', 'D', 'S', @BStrToDate);
  F(bcConversion, 'strtodatedef', 'D', 'SD', @BStrToDateDef);
  F(bcConversion, 'strtotime', 'D', 'S', @BStrToTime);
  F(bcConversion, 'strtotimedef', 'D', 'SD', @BStrToTimeDef);
  F(bcConversion, 'strtodatetime', 'D', 'S', @BStrToDateTime);
  F(bcConversion, 'strtodatetimedef', 'D', 'SD', @BStrToDateTimeDef);
  F(bcConversion, 'formatfloat', 'S', 'SF', @BFormatFloat);
  F(bcConversion, 'formatdatetime', 'S', 'SD', @BFormatDateTime);
  G('count', 'I', '', TAggregateCount);
  G('sum', 'F', 'F', TAggregateSum);
  G('avg', 'F', 'F', TAggregateAvg);
  G('min', 'F', 'F', TAggregateMin);
  G('max', 'F', 'F', TAggregateMax);
end;

finalization
  Manager.Free;
end.
