{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxsqlite;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The system's libsqlite3 for lib/rtl/mimic_sqlite3.py, which holds Python's
  `sqlite3` itself: handles whose destructors close them, rows as tuples, values
  bound by what they are, and the library's callbacks as calls of a Python
  function with one list. That function must not raise: an exception cannot pass
  through the C library's frames. }

interface

uses pylib;

const
  SQLITE_OK = 0;
  SQLITE_NOMEM = 7;
  SQLITE_DONE = 101;

type
  TSqDb = class
  public
    H: Pointer;
    Hooks: TPyList;         { the functions the library may still call }
    rc: Integer;            { of the last sq_prepare }
    tail: Integer;          { where its statement ended, in bytes }
    destructor Destroy; override;
  end;

  TSqStmt = class
  public
    H: Pointer;
    ncols: Integer;
    { of its columns, for mimic_sqlite3.py; None again when sqlite prepares it anew }
    names, descr, turn: Variant;
    prepared: Integer;
    dml: Boolean;           { INSERT, UPDATE, DELETE or REPLACE }
    bad: Integer;           { the column whose text is no UTF-8, or -1 }
    destructor Destroy; override;
  end;

  TSqBlob = class
  public
    H: Pointer;
    size: Integer;
    destructor Destroy; override;
  end;

  TSqBackup = class
  public
    H: Pointer;
    destructor Destroy; override;
  end;

function sq_version: AnsiString;
function sq_complete(const sql: AnsiString): Boolean;
function sq_open(const path: AnsiString; flags, timeoutMs: Integer): TSqDb;
procedure sq_close(db: TSqDb);
function sq_errcode(db: TSqDb): Integer;
function sq_errmsg(db: TSqDb): AnsiString;
function sq_errstr(code: Integer): AnsiString;
function sq_changes(db: TSqDb): Int64;
function sq_total_changes(db: TSqDb): Int64;
function sq_rowid(db: TSqDb): Int64;
function sq_in_transaction(db: TSqDb): Boolean;
procedure sq_interrupt(db: TSqDb);
function sq_limit(db: TSqDb; what, value: Integer): Integer;
{ -1 reads. The answer, or -1 for an option there is not }
function sq_config(db: TSqDb; what, value: Integer): Integer;
function sq_enable_extensions(db: TSqDb; enable: Boolean): Integer;
{ '' or what went wrong }
function sq_load_extension(db: TSqDb; const path: AnsiString; const entry: Variant): AnsiString;

{ the statement, or None: db.rc is 0 when sql has none }
function sq_prepare(db: TSqDb; const sql: AnsiString): Variant;
function sq_step(st: TSqStmt): Integer;
procedure sq_reset(st: TSqStmt);
procedure sq_finalize(st: TSqStmt);
function sq_params(st: TSqStmt): Integer;
function sq_param_name(st: TSqStmt; i: Integer): AnsiString;
{ 0; -1: a type sqlite has no place for; -2: an int past 64 bits; or its error }
function sq_bind(st: TSqStmt; i: Integer; const v: Variant): Integer;
{ The row as a tuple. mode is for TEXT: 0 str, 1 bytes, 2 what fn makes of the
  bytes. None when a text is no UTF-8: st.bad says which column. }
function sq_row(st: TSqStmt; mode: Integer; const fn: Variant): Variant;
{ the column's bytes, None for NULL }
function sq_raw(st: TSqStmt; i: Integer): Variant;
function sq_names(st: TSqStmt): TPyList;
function sq_decltypes(st: TSqStmt): TPyList;

{ fn([args]) answers (True, value) or (False, message) }
function sq_function(db: TSqDb; const name: AnsiString; nargs, flags: Integer; const fn: Variant): Integer;
{ fn([what, state, args]) with what 0 step, 1 finalize, 2 value, 3 inverse
  answers the same; the value of step is the state from there on }
function sq_aggregate(db: TSqDb; const name: AnsiString; nargs: Integer; const fn: Variant; window: Boolean): Integer;
{ the rest get and answer plain values; None takes the callback away }
function sq_collation(db: TSqDb; const name: AnsiString; const fn: Variant): Integer;
procedure sq_progress(db: TSqDb; const fn: Variant; n: Integer);
procedure sq_trace(db: TSqDb; const fn: Variant);
function sq_authorizer(db: TSqDb; const fn: Variant): Integer;

function sq_blob_open(db: TSqDb; const schema, table, column: AnsiString; row: Int64; readonly: Boolean): Variant;
function sq_blob_read(b: TSqBlob; at, n: Integer): Variant;
function sq_blob_write(b: TSqBlob; at: Integer; data: TPyBytes): Integer;
procedure sq_blob_close(b: TSqBlob);

function sq_backup(target: TSqDb; source: TSqDb; const schema: AnsiString): Variant;
function sq_backup_step(b: TSqBackup; pages: Integer): Integer;
function sq_backup_left(b: TSqBackup): Integer;
function sq_backup_total(b: TSqBackup): Integer;
function sq_backup_finish(b: TSqBackup): Integer;
procedure sq_sleep(ms: Integer);
function sq_serialize(db: TSqDb; const schema: AnsiString): Variant;
function sq_deserialize(db: TSqDb; const schema: AnsiString; data: TPyBytes): Integer;

implementation

uses pyeval;

function sqlite3_libversion: PChar; cdecl; external 'libsqlite3.so.0';
function sqlite3_complete(sql: PChar): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_open_v2(filename: PChar; var db: Pointer; flags: Integer; vfs: PChar): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_close_v2(db: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_busy_timeout(db: Pointer; ms: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_extended_result_codes(db: Pointer; onoff: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_extended_errcode(db: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_errmsg(db: Pointer): PChar; cdecl; external 'libsqlite3.so.0';
function sqlite3_errstr(code: Integer): PChar; cdecl; external 'libsqlite3.so.0';
function sqlite3_changes(db: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_total_changes(db: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_last_insert_rowid(db: Pointer): Int64; cdecl; external 'libsqlite3.so.0';
function sqlite3_get_autocommit(db: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
procedure sqlite3_interrupt(db: Pointer); cdecl; external 'libsqlite3.so.0';
function sqlite3_limit(db: Pointer; what, value: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_db_config(db: Pointer; op, value: Integer; answer: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_enable_load_extension(db: Pointer; onoff: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_load_extension(db: Pointer; path, entry: PChar; var err: PChar): Integer; cdecl; external 'libsqlite3.so.0';
procedure sqlite3_free(p: Pointer); cdecl; external 'libsqlite3.so.0';
function sqlite3_malloc(n: Integer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_prepare_v2(db: Pointer; sql: Pointer; nByte: Integer; var stmt: Pointer; var tail: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_step(stmt: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_stmt_status(stmt: Pointer; what, reset: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_reset(stmt: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_clear_bindings(stmt: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_finalize(stmt: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_expanded_sql(stmt: Pointer): PChar; cdecl; external 'libsqlite3.so.0';
function sqlite3_bind_parameter_count(stmt: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_bind_parameter_name(stmt: Pointer; i: Integer): PChar; cdecl; external 'libsqlite3.so.0';
function sqlite3_bind_int64(stmt: Pointer; i: Integer; v: Int64): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_bind_double(stmt: Pointer; i: Integer; v: Double): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_bind_null(stmt: Pointer; i: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_bind_text(stmt: Pointer; i: Integer; v: Pointer; n: Integer; dtor: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_bind_blob(stmt: Pointer; i: Integer; v: Pointer; n: Integer; dtor: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_count(stmt: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_name(stmt: Pointer; i: Integer): PChar; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_decltype(stmt: Pointer; i: Integer): PChar; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_type(stmt: Pointer; i: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_int64(stmt: Pointer; i: Integer): Int64; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_double(stmt: Pointer; i: Integer): Double; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_text(stmt: Pointer; i: Integer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_blob(stmt: Pointer; i: Integer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_column_bytes(stmt: Pointer; i: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_create_function_v2(db: Pointer; name: PChar; nargs, flags: Integer; app, func, step, final, dtor: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_create_window_function(db: Pointer; name: PChar; nargs, flags: Integer; app, step, final, value, inverse, dtor: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_create_collation_v2(db: Pointer; name: PChar; flags: Integer; app, cmp, dtor: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
procedure sqlite3_progress_handler(db: Pointer; n: Integer; fn, app: Pointer); cdecl; external 'libsqlite3.so.0';
function sqlite3_trace_v2(db: Pointer; mask: Integer; fn, app: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_set_authorizer(db, fn, app: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_user_data(ctx: Pointer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_aggregate_context(ctx: Pointer; n: Integer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_value_type(v: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_value_int64(v: Pointer): Int64; cdecl; external 'libsqlite3.so.0';
function sqlite3_value_double(v: Pointer): Double; cdecl; external 'libsqlite3.so.0';
function sqlite3_value_text(v: Pointer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_value_blob(v: Pointer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_value_bytes(v: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
procedure sqlite3_result_null(ctx: Pointer); cdecl; external 'libsqlite3.so.0';
procedure sqlite3_result_int64(ctx: Pointer; v: Int64); cdecl; external 'libsqlite3.so.0';
procedure sqlite3_result_double(ctx: Pointer; v: Double); cdecl; external 'libsqlite3.so.0';
procedure sqlite3_result_text(ctx, v: Pointer; n: Integer; dtor: Pointer); cdecl; external 'libsqlite3.so.0';
procedure sqlite3_result_blob(ctx, v: Pointer; n: Integer; dtor: Pointer); cdecl; external 'libsqlite3.so.0';
procedure sqlite3_result_error(ctx, msg: Pointer; n: Integer); cdecl; external 'libsqlite3.so.0';
function sqlite3_blob_open(db: Pointer; schema, table, column: PChar; row: Int64; flags: Integer; var blob: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_blob_close(blob: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_blob_bytes(blob: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_blob_read(blob, p: Pointer; n, at: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_blob_write(blob, p: Pointer; n, at: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_backup_init(target: Pointer; tname: PChar; source: Pointer; sname: PChar): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_backup_step(b: Pointer; n: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_backup_remaining(b: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_backup_pagecount(b: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_backup_finish(b: Pointer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_sleep(ms: Integer): Integer; cdecl; external 'libsqlite3.so.0';
function sqlite3_serialize(db: Pointer; schema: PChar; var size: Int64; flags: Integer): Pointer; cdecl; external 'libsqlite3.so.0';
function sqlite3_deserialize(db: Pointer; schema: PChar; data: Pointer; n, room: Int64; flags: Integer): Integer; cdecl; external 'libsqlite3.so.0';

const
  UTF8 = 1;

type
  { a callback's function: what the library is given to hand back }
  TSqHook = class
  public
    Fn: Variant;
  end;
  { an aggregate's own object, behind the pointer in the library's context }
  TSqState = class
  public
    V: Variant;
  end;
  PPtr = ^Pointer;

{ the library copies at once }
function Transient: Pointer;
begin
  Transient := Pointer(-1);
end;

function Text(p: PChar): AnsiString;
var n: Integer; s: AnsiString;
begin
  n := 0;
  if p <> nil then
    while PByte(NativeInt(p) + n)^ <> 0 do Inc(n);
  SetLength(s, n);
  if n > 0 then Move(p^, s[1], n);
  Text := s;
end;

destructor TSqDb.Destroy;
begin
  sq_close(Self);
  if Hooks <> nil then PXXObjRelease(Pointer(Hooks));
  Hooks := nil;
  inherited Destroy;
end;

destructor TSqStmt.Destroy;
begin
  sq_finalize(Self);
  inherited Destroy;
end;

destructor TSqBlob.Destroy;
begin
  sq_blob_close(Self);
  inherited Destroy;
end;

destructor TSqBackup.Destroy;
var n: Integer;
begin
  n := sq_backup_finish(Self);
  inherited Destroy;
end;

function sq_version: AnsiString;
begin
  sq_version := Text(sqlite3_libversion);
end;

function sq_complete(const sql: AnsiString): Boolean;
begin
  sq_complete := sqlite3_complete(PChar(sql)) <> 0;
end;

function sq_open(const path: AnsiString; flags, timeoutMs: Integer): TSqDb;
var db: TSqDb; n: Integer; p: Pointer;
begin
  db := TSqDb.Create;
  db.Hooks := TPyList.Create;
  p := nil;
  { a failure has a handle too, for the message }
  n := sqlite3_open_v2(PChar(path), p, flags, nil);
  db.H := p;
  if p <> nil then
  begin
    n := sqlite3_extended_result_codes(p, 1);
    n := sqlite3_busy_timeout(p, timeoutMs);
  end;
  sq_open := db;
end;

procedure sq_close(db: TSqDb);
var p: Pointer; n: Integer;
begin
  p := db.H;
  db.H := nil;
  if p <> nil then n := sqlite3_close_v2(p);
end;

function sq_errcode(db: TSqDb): Integer;
begin
  if db.H = nil then sq_errcode := SQLITE_NOMEM
  else sq_errcode := sqlite3_extended_errcode(db.H);
end;

function sq_errmsg(db: TSqDb): AnsiString;
begin
  if db.H = nil then sq_errmsg := 'out of memory'
  else sq_errmsg := Text(sqlite3_errmsg(db.H));
end;

function sq_errstr(code: Integer): AnsiString;
begin
  sq_errstr := Text(sqlite3_errstr(code));
end;

function sq_changes(db: TSqDb): Int64;
begin
  sq_changes := sqlite3_changes(db.H);
end;

function sq_total_changes(db: TSqDb): Int64;
begin
  sq_total_changes := sqlite3_total_changes(db.H);
end;

function sq_rowid(db: TSqDb): Int64;
begin
  sq_rowid := sqlite3_last_insert_rowid(db.H);
end;

function sq_in_transaction(db: TSqDb): Boolean;
begin
  sq_in_transaction := sqlite3_get_autocommit(db.H) = 0;
end;

procedure sq_interrupt(db: TSqDb);
begin
  sqlite3_interrupt(db.H);
end;

function sq_limit(db: TSqDb; what, value: Integer): Integer;
begin
  sq_limit := sqlite3_limit(db.H, what, value);
end;

function sq_config(db: TSqDb; what, value: Integer): Integer;
var answer: Integer;
begin
  answer := 0;
  if sqlite3_db_config(db.H, what, value, @answer) = SQLITE_OK then sq_config := answer
  else sq_config := -1;
end;

function sq_enable_extensions(db: TSqDb; enable: Boolean): Integer;
begin
  sq_enable_extensions := sqlite3_enable_load_extension(db.H, Ord(enable));
end;

function sq_load_extension(db: TSqDb; const path: AnsiString; const entry: Variant): AnsiString;
var err, e: PChar; t: AnsiString;
begin
  Result := '';
  err := nil;
  e := nil;
  if pyvartag(entry) <> 0 then begin t := entry; e := PChar(t); end;
  if sqlite3_load_extension(db.H, PChar(path), e, err) <> SQLITE_OK then
  begin
    Result := Text(err);
    if Result = '' then Result := sq_errmsg(db);
  end;
  if err <> nil then sqlite3_free(Pointer(err));
end;

function sq_prepare(db: TSqDb; const sql: AnsiString): Variant;
var p, rest: Pointer; st: TSqStmt; r: PPyVarRec;
begin
  sq_prepare := pynone;
  p := nil;
  rest := nil;
  db.rc := sqlite3_prepare_v2(db.H, PChar(sql), Length(sql) + 1, p, rest);
  db.tail := Length(sql);
  if (db.rc = SQLITE_OK) and (rest <> nil) and (sql <> '') then
    db.tail := Integer(NativeInt(rest) - NativeInt(@sql[1]));
  if p = nil then Exit;
  st := TSqStmt.Create;
  st.H := p;
  st.bad := -1;
  st.ncols := sqlite3_column_count(p);
  r := @Result;                       { takes the new object over }
  r^.VType := 7;
  r^.Payload := Int64(NativeInt(Pointer(st)));
end;

function sq_step(st: TSqStmt): Integer;
var n: Integer;
begin
  if st.H = nil then sq_step := SQLITE_DONE
  else
  begin
    sq_step := sqlite3_step(st.H);
    n := sqlite3_stmt_status(st.H, 5, 0);     { SQLITE_STMTSTATUS_REPREPARE }
    if n <> st.prepared then
    begin
      st.prepared := n;
      st.names := pynone;
      st.ncols := sqlite3_column_count(st.H);
    end;
  end;
end;

procedure sq_reset(st: TSqStmt);
var n: Integer;
begin
  if st.H = nil then Exit;
  n := sqlite3_reset(st.H);
  n := sqlite3_clear_bindings(st.H);
end;

procedure sq_finalize(st: TSqStmt);
var p: Pointer; n: Integer;
begin
  p := st.H;
  st.H := nil;
  if p <> nil then n := sqlite3_finalize(p);
end;

function sq_params(st: TSqStmt): Integer;
begin
  sq_params := sqlite3_bind_parameter_count(st.H);
end;

function sq_param_name(st: TSqStmt; i: Integer): AnsiString;
begin
  sq_param_name := Text(sqlite3_bind_parameter_name(st.H, i));
end;

{ What a value is to sqlite: 0 none of these, or SQLITE_INTEGER, _FLOAT 2,
  _TEXT 3, _BLOB 4, _NULL 5; -2 an int with no room }
function Shape(const v: Variant; var i: Int64; var d: Double; var s: AnsiString; var p: Pointer; var n: Integer): Integer;
var b: TPyBytes;
begin
  Shape := 0;
  case pyvartag(v) of
    0: Shape := 5;
    1, 2, 4:
      begin
        i := pyvar_to_int(v);
        Shape := 1;
      end;
    3:
      begin
        d := v;
        Shape := 2;
      end;
    5, 6:
      begin
        s := v;
        n := Length(s);
        p := PChar(s);
        Shape := 3;
      end;
    7:
      if TObject(pyvarobj(v)) is TPyBytes then
      begin
        b := TPyBytes(pyvarobj(v));
        n := b.count;
        p := b.FData;
        { nil would be NULL }
        if (p = nil) or (n = 0) then p := PChar('');
        Shape := 4;
      end;
    8193: Shape := -2;
  end;
end;

function sq_bind(st: TSqStmt; i: Integer; const v: Variant): Integer;
var q: Int64; d: Double; s: AnsiString; p: Pointer; n: Integer;
begin
  case Shape(v, q, d, s, p, n) of
    1: sq_bind := sqlite3_bind_int64(st.H, i, q);
    2: sq_bind := sqlite3_bind_double(st.H, i, d);
    3: sq_bind := sqlite3_bind_text(st.H, i, p, n, Transient);
    4: sq_bind := sqlite3_bind_blob(st.H, i, p, n, Transient);
    5: sq_bind := sqlite3_bind_null(st.H, i);
    -2: sq_bind := -2;
  else
    sq_bind := -1;
  end;
end;

function Bytes(p: Pointer; n: Integer): Variant;
var b: TPyBytes; r: PPyVarRec;
begin
  b := TPyBytes.Create(n);
  if (n > 0) and (p <> nil) then Move(p^, b.FData^, n);
  r := @Result;
  r^.VType := 7;
  r^.Payload := Int64(NativeInt(Pointer(b)));
end;

{ False when it is no UTF-8 }
function Str(p: Pointer; n: Integer; var v: Variant): Boolean;
var s: AnsiString; i, k, c, more: Integer;
begin
  Str := False;
  SetLength(s, n);
  if (n > 0) and (p <> nil) then Move(p^, s[1], n);
  i := 1;
  while i <= n do
  begin
    c := Ord(s[i]);
    Inc(i);
    if c < $80 then Continue;
    if (c >= $C2) and (c <= $DF) then more := 1
    else if (c and $F0) = $E0 then more := 2
    else if (c >= $F0) and (c <= $F4) then more := 3
    else Exit;
    if i + more - 1 > n then Exit;
    k := Ord(s[i]);
    if (c = $E0) and (k < $A0) or (c = $ED) and (k > $9F) or
       (c = $F0) and (k < $90) or (c = $F4) and (k > $8F) then Exit;
    for k := i to i + more - 1 do
      if (Ord(s[k]) and $C0) <> $80 then Exit;
    Inc(i, more);
  end;
  v := s;
  Str := True;
end;

function sq_raw(st: TSqStmt; i: Integer): Variant;
var p: Pointer;
begin
  sq_raw := pynone;
  if sqlite3_column_type(st.H, i) = 5 then Exit;
  p := sqlite3_column_blob(st.H, i);
  sq_raw := Bytes(p, sqlite3_column_bytes(st.H, i));
end;

function sq_row(st: TSqStmt; mode: Integer; const fn: Variant): Variant;
var l: TPyList; i: Integer; v: Variant; p: Pointer; r: PPyVarRec;
begin
  l := TPyList.Create;
  for i := 0 to st.ncols - 1 do
    case sqlite3_column_type(st.H, i) of
      1: l.append(pyvar_of_int(sqlite3_column_int64(st.H, i)));
      2: l.append(pyvar_id(sqlite3_column_double(st.H, i)));
      3:
        begin
          p := sqlite3_column_text(st.H, i);
          if mode = 0 then
          begin
            if not Str(p, sqlite3_column_bytes(st.H, i), v) then
            begin
              st.bad := i;
              PXXObjRelease(Pointer(l));
              sq_row := pynone;
              Exit;
            end;
          end
          else
          begin
            v := Bytes(p, sqlite3_column_bytes(st.H, i));
            if mode = 2 then v := pyvar_callv1(fn, v);
          end;
          l.append(v);
        end;
      4:
        begin
          p := sqlite3_column_blob(st.H, i);
          l.append(Bytes(p, sqlite3_column_bytes(st.H, i)));
        end;
    else
      l.append(pynone);
    end;
  pylist_mark_tuple(l);
  r := @Result;                       { takes the new list over }
  r^.VType := 7;
  r^.Payload := Int64(NativeInt(Pointer(l)));
end;

function sq_names(st: TSqStmt): TPyList;
var l: TPyList; i: Integer;
begin
  l := TPyList.Create;
  if st.H <> nil then
    for i := 0 to st.ncols - 1 do l.append(pyvar_id(Text(sqlite3_column_name(st.H, i))));
  sq_names := l;
end;

function sq_decltypes(st: TSqStmt): TPyList;
var l: TPyList; i: Integer;
begin
  l := TPyList.Create;
  for i := 0 to st.ncols - 1 do l.append(pyvar_id(Text(sqlite3_column_decltype(st.H, i))));
  sq_decltypes := l;
end;

{ ---- callbacks }

function Hook(db: TSqDb; const fn: Variant): Pointer;
var h: TSqHook;
begin
  h := TSqHook.Create;
  h.Fn := fn;
  db.Hooks.append(TObject(h));
  Hook := Pointer(h);
  PXXObjRelease(Pointer(h));           { the list has it }
end;

function ArgList(argc: Integer; argv: Pointer): TPyList;
var l: TPyList; i: Integer; a: Pointer; v: Variant; p: Pointer;
begin
  l := TPyList.Create;
  for i := 0 to argc - 1 do
  begin
    a := PPtr(NativeInt(argv) + i * SizeOf(Pointer))^;
    case sqlite3_value_type(a) of
      1: l.append(pyvar_of_int(sqlite3_value_int64(a)));
      2: l.append(pyvar_id(sqlite3_value_double(a)));
      3:
        begin
          p := sqlite3_value_text(a);
          if not Str(p, sqlite3_value_bytes(a), v) then v := Bytes(p, sqlite3_value_bytes(a));
          l.append(v);
        end;
      4:
        begin
          p := sqlite3_value_blob(a);
          l.append(Bytes(p, sqlite3_value_bytes(a)));
        end;
    else
      l.append(pynone);
    end;
  end;
  ArgList := l;
end;

procedure Refuse(ctx: Pointer; const why: AnsiString);
begin
  sqlite3_result_error(ctx, PChar(why), Length(why));
end;

procedure Answer(ctx: Pointer; const v: Variant);
var q: Int64; d: Double; s: AnsiString; p: Pointer; n: Integer;
begin
  case Shape(v, q, d, s, p, n) of
    1: sqlite3_result_int64(ctx, q);
    2: sqlite3_result_double(ctx, d);
    3: sqlite3_result_text(ctx, p, n, Transient);
    4: sqlite3_result_blob(ctx, p, n, Transient);
    5: sqlite3_result_null(ctx);
  else
    Refuse(ctx, 'user-defined function raised exception');
  end;
end;

function CallWith(app: Pointer; l: TPyList): Variant;
var v: Variant;
begin
  v := TObject(l);
  PXXObjRelease(Pointer(l));
  CallWith := pyvar_callv1(TSqHook(app).Fn, v);
end;


procedure OnFunction(ctx: Pointer; argc: Integer; argv: Pointer); cdecl;
var v: Variant; t: TPyList;
begin
  v := CallWith(sqlite3_user_data(ctx), ArgList(argc, argv));
  t := TPyList(pyvarobj(v));
  if pyvar_to_bool(t.at(0)) then Answer(ctx, t.at(1))
  else Refuse(ctx, pystr_of(t.at(1)));
end;

{ one of an aggregate's four; answers with a value unless it is a step }
procedure Aggregate(ctx: Pointer; what, argc: Integer; argv: Pointer);
var v: Variant; l, t: TPyList; slot: PPtr; st: TSqState; room: Integer;
begin
  { finalize without a step before it asks for no memory }
  room := SizeOf(Pointer);
  if what = 1 then room := 0;
  slot := PPtr(sqlite3_aggregate_context(ctx, room));
  st := nil;
  if slot <> nil then st := TSqState(slot^);
  if (st = nil) and (what = 1) then
  begin
    sqlite3_result_null(ctx);
    Exit;
  end;
  t := TPyList.Create;
  t.append(pyvar_of_int(what));
  if st = nil then t.append(pynone) else t.append(st.V);
  l := ArgList(argc, argv);
  t.append(TObject(l));
  PXXObjRelease(Pointer(l));           { t has it }
  v := CallWith(sqlite3_user_data(ctx), t);
  t := TPyList(pyvarobj(v));
  if not pyvar_to_bool(t.at(0)) then Refuse(ctx, pystr_of(t.at(1)))
  else if (what = 0) or (what = 3) then
  begin
    if (st = nil) and (slot <> nil) then
    begin
      st := TSqState.Create;
      slot^ := Pointer(st);
    end;
    if st <> nil then st.V := t.at(1);
  end
  else Answer(ctx, t.at(1));
  if (what = 1) and (st <> nil) then
  begin
    slot^ := nil;
    PXXObjRelease(Pointer(st));
  end;
end;

procedure OnStep(ctx: Pointer; argc: Integer; argv: Pointer); cdecl;
begin
  Aggregate(ctx, 0, argc, argv);
end;

procedure OnFinal(ctx: Pointer); cdecl;
begin
  Aggregate(ctx, 1, 0, nil);
end;

procedure OnValue(ctx: Pointer); cdecl;
begin
  Aggregate(ctx, 2, 0, nil);
end;

procedure OnInverse(ctx: Pointer; argc: Integer; argv: Pointer); cdecl;
begin
  Aggregate(ctx, 3, argc, argv);
end;

function OnCompare(app: Pointer; n1: Integer; p1: Pointer; n2: Integer; p2: Pointer): Integer; cdecl;
var l: TPyList; a: Variant;
begin
  l := TPyList.Create;
  if not Str(p1, n1, a) then a := Bytes(p1, n1);
  l.append(a);
  if not Str(p2, n2, a) then a := Bytes(p2, n2);
  l.append(a);
  OnCompare := Integer(pyvar_to_int(CallWith(app, l)));
end;

function OnProgress(app: Pointer): Integer; cdecl;
begin
  OnProgress := Integer(pyvar_to_int(CallWith(app, TPyList.Create)));
end;

function OnTrace(what: Integer; app, stmt, sql: Pointer): Integer; cdecl;
var l: TPyList; v: Variant; p: PChar;
begin
  OnTrace := 0;
  l := TPyList.Create;
  p := nil;
  { a trigger's part comes as a comment }
  if (sql <> nil) and (PByte(sql)^ = 45) then l.append(pyvar_id(Text(PChar(sql))))
  else
  begin
    p := sqlite3_expanded_sql(stmt);
    if p = nil then l.append(pyvar_id(Text(PChar(sql)))) else l.append(pyvar_id(Text(p)));
  end;
  if p <> nil then sqlite3_free(Pointer(p));
  v := CallWith(app, l);
end;

function OnAuthorize(app: Pointer; what: Integer; a, b, c, d: PChar): Integer; cdecl;
var l: TPyList;

  procedure Add(p: PChar);
  begin
    if p = nil then l.append(pynone) else l.append(pyvar_id(Text(p)));
  end;

begin
  l := TPyList.Create;
  l.append(pyvar_of_int(what));
  Add(a);
  Add(b);
  Add(c);
  Add(d);
  OnAuthorize := Integer(pyvar_to_int(CallWith(app, l)));
end;

function sq_function(db: TSqDb; const name: AnsiString; nargs, flags: Integer; const fn: Variant): Integer;
begin
  if pyvartag(fn) = 0 then
    sq_function := sqlite3_create_function_v2(db.H, PChar(name), nargs, UTF8 or flags, nil, nil, nil, nil, nil)
  else
    sq_function := sqlite3_create_function_v2(db.H, PChar(name), nargs, UTF8 or flags, Hook(db, fn),
                                              @OnFunction, nil, nil, nil);
end;

function sq_aggregate(db: TSqDb; const name: AnsiString; nargs: Integer; const fn: Variant; window: Boolean): Integer;
begin
  if pyvartag(fn) = 0 then
    sq_aggregate := sqlite3_create_function_v2(db.H, PChar(name), nargs, UTF8, nil, nil, nil, nil, nil)
  else if window then
    sq_aggregate := sqlite3_create_window_function(db.H, PChar(name), nargs, UTF8, Hook(db, fn),
                                                   @OnStep, @OnFinal, @OnValue, @OnInverse, nil)
  else
    sq_aggregate := sqlite3_create_function_v2(db.H, PChar(name), nargs, UTF8, Hook(db, fn),
                                               nil, @OnStep, @OnFinal, nil);
end;

function sq_collation(db: TSqDb; const name: AnsiString; const fn: Variant): Integer;
begin
  if pyvartag(fn) = 0 then
    sq_collation := sqlite3_create_collation_v2(db.H, PChar(name), UTF8, nil, nil, nil)
  else
    sq_collation := sqlite3_create_collation_v2(db.H, PChar(name), UTF8, Hook(db, fn), @OnCompare, nil);
end;

procedure sq_progress(db: TSqDb; const fn: Variant; n: Integer);
begin
  if pyvartag(fn) = 0 then sqlite3_progress_handler(db.H, 0, nil, nil)
  else sqlite3_progress_handler(db.H, n, @OnProgress, Hook(db, fn));
end;

procedure sq_trace(db: TSqDb; const fn: Variant);
var n: Integer;
begin
  if pyvartag(fn) = 0 then n := sqlite3_trace_v2(db.H, 0, nil, nil)
  else n := sqlite3_trace_v2(db.H, 1, @OnTrace, Hook(db, fn));
end;

function sq_authorizer(db: TSqDb; const fn: Variant): Integer;
begin
  if pyvartag(fn) = 0 then sq_authorizer := sqlite3_set_authorizer(db.H, nil, nil)
  else sq_authorizer := sqlite3_set_authorizer(db.H, @OnAuthorize, Hook(db, fn));
end;

{ ---- blobs, backup, whole databases }

function sq_blob_open(db: TSqDb; const schema, table, column: AnsiString; row: Int64; readonly: Boolean): Variant;
var p: Pointer; b: TSqBlob; r: PPyVarRec;
begin
  sq_blob_open := pynone;
  p := nil;
  if sqlite3_blob_open(db.H, PChar(schema), PChar(table), PChar(column), row, Ord(not readonly), p) <> SQLITE_OK then
    Exit;
  b := TSqBlob.Create;
  b.H := p;
  b.size := sqlite3_blob_bytes(p);
  r := @Result;
  r^.VType := 7;
  r^.Payload := Int64(NativeInt(Pointer(b)));
end;

{ the bytes, or the error's number }
function sq_blob_read(b: TSqBlob; at, n: Integer): Variant;
var v: Variant; rc: Integer;
begin
  v := Bytes(nil, n);
  rc := SQLITE_OK;
  if n > 0 then rc := sqlite3_blob_read(b.H, TPyBytes(pyvarobj(v)).FData, n, at);
  if rc <> SQLITE_OK then v := pyvar_of_int(rc);
  sq_blob_read := v;
end;

function sq_blob_write(b: TSqBlob; at: Integer; data: TPyBytes): Integer;
begin
  sq_blob_write := SQLITE_OK;
  if data.count > 0 then sq_blob_write := sqlite3_blob_write(b.H, data.FData, data.count, at);
end;

procedure sq_blob_close(b: TSqBlob);
var p: Pointer; n: Integer;
begin
  p := b.H;
  b.H := nil;
  if p <> nil then n := sqlite3_blob_close(p);
end;

function sq_backup(target: TSqDb; source: TSqDb; const schema: AnsiString): Variant;
var p: Pointer; b: TSqBackup; r: PPyVarRec;
begin
  sq_backup := pynone;
  p := sqlite3_backup_init(target.H, 'main', source.H, PChar(schema));
  if p = nil then Exit;
  b := TSqBackup.Create;
  b.H := p;
  r := @Result;
  r^.VType := 7;
  r^.Payload := Int64(NativeInt(Pointer(b)));
end;

function sq_backup_step(b: TSqBackup; pages: Integer): Integer;
begin
  sq_backup_step := sqlite3_backup_step(b.H, pages);
end;

function sq_backup_left(b: TSqBackup): Integer;
begin
  sq_backup_left := sqlite3_backup_remaining(b.H);
end;

function sq_backup_total(b: TSqBackup): Integer;
begin
  sq_backup_total := sqlite3_backup_pagecount(b.H);
end;

function sq_backup_finish(b: TSqBackup): Integer;
var p: Pointer;
begin
  p := b.H;
  b.H := nil;
  sq_backup_finish := SQLITE_OK;
  if p <> nil then sq_backup_finish := sqlite3_backup_finish(p);
end;

procedure sq_sleep(ms: Integer);
var n: Integer;
begin
  n := sqlite3_sleep(ms);
end;

function sq_serialize(db: TSqDb; const schema: AnsiString): Variant;
var p: Pointer; n: Int64;
begin
  sq_serialize := pynone;
  n := 0;
  p := sqlite3_serialize(db.H, PChar(schema), n, 0);
  if p = nil then Exit;
  sq_serialize := Bytes(p, Integer(n));
  sqlite3_free(p);
end;

function sq_deserialize(db: TSqDb; const schema: AnsiString; data: TPyBytes): Integer;
var p: Pointer; n: Integer;
begin
  n := data.count;
  sq_deserialize := SQLITE_NOMEM;
  p := sqlite3_malloc(n + 1);
  if p = nil then Exit;
  if n > 0 then Move(data.FData^, p^, n);
  { the library frees it, and may make it larger }
  sq_deserialize := sqlite3_deserialize(db.H, PChar(schema), p, n, n, 3);
end;

end.
