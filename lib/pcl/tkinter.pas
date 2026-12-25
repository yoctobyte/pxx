{ SPDX-License-Identifier: Zlib }
unit tkinter;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `tkinter` for the Nil-Python frontend — first slice.

  Named `tkinter` so `import tkinter` resolves through the unit resolver, like
  lib/rtl/re.pas and configparser.pas. Backed by lib/pcl/tk.pas, i.e. real Tcl/Tk
  command strings through TkEval — which is exactly how CPython's tkinter works
  underneath, minus tkinter's weight.

  WHAT THIS SLICE IS. The widget types and methods songformatter's settings.py
  and convertrawtext.py actually touch, no more: enough for those modules to
  COMPILE and for simple widget trees to really appear. It is not a complete
  tkinter. Missing pieces fail at their use site as an unresolved name rather
  than silently doing nothing, which is the property that matters while the rest
  is filled in.

  HOW OPTIONS WORK. Python passes widget options as keyword arguments, and any
  subset of them: `Canvas(self, highlightthickness=0)`. So every constructor here
  declares the common options as optional parameters with Tk's own defaults, and
  keyword arguments bind by NAME (that binding is what commit "keyword arguments
  bind by name, any subset" made possible — before it, skipping one was an error).
  An option left out is not emitted, so Tk keeps its default.

  WIDGET IDENTITY. Each widget owns a Tcl path name (`.w3`, `.w3.w7`), allocated
  from a counter, so the object on the Python side and the widget inside Tk stay
  in step. `master` is the parent widget or None for a child of the root window.

  CALLBACKS. `command=` and `bind` take a STRING here, not a function — the Tcl
  script to run. Python passes a function, which needs the dispatch-table work in
  feature-nilpy-tkinter-facade; taking a string keeps this slice honest instead of
  accepting a callable and dropping it. }

interface

{ pylib on purpose. A façade's job is to accept what the APPLICATION writes, and
  real Python passes Python shapes: `create_window((0, 0), window=<widget>)` hands
  over a TUPLE and a widget OBJECT, not two ints and a Tcl path. Reading those
  needs the variant/TPyList runtime. Ruled in deliberately (Track U,
  decide-pcl-may-use-pylib): PCL is ours, and a façade that cannot take the
  argument the app already writes would push the edit into the app — exactly what
  the compile-as-is mission forbids. Pascal-only PCL users who never touch this
  unit never link it. }
uses tk, pylib, pyeval, mimic_tkinter_font;

{$ifdef PXX_PYKW}

{ Tk's option WORDS, which tkinter exposes as module constants and applications
  write as `tk.BOTH` / `tk.LEFT`. They are the literal Tcl strings.

  Names that collide with a Pascal builtin are left out rather than renamed:
  a const called CHAR (the type) or INSERT (the procedure) ends the const
  block, and every constant declared after it silently disappears — which is
  how `tk.CENTER` came back as an undefined variable while `tk.WORD` resolved.
  Add such a name only with a spelling the frontend maps. }
const
  BOTH = 'both';
  X_ = 'x';
  Y_ = 'y';
  LEFT = 'left';
  RIGHT = 'right';
  TOP = 'top';
  BOTTOM = 'bottom';
  HORIZONTAL = 'horizontal';
  VERTICAL = 'vertical';
  WORD = 'word';
  { `END` is what an application writes (`text.delete("1.0", tk.END)`); Pascal
    reserves the word, so the constant is END_ and the frontend maps the
    qualified spelling onto it — the trailing-underscore convention the
    reserved METHOD name `destroy_` also uses. }
  END_ = 'end';
  NW = 'nw';
  NE = 'ne';
  SW = 'sw';
  SE = 'se';
  CENTER = 'center';
  DISABLED = 'disabled';
  NORMAL = 'normal';
  ACTIVE_ = 'active';
  ALL_ = 'all';
  ANCHOR_ = 'anchor';
  ARC_ = 'arc';
  BASELINE_ = 'baseline';
  BEVEL_ = 'bevel';
  BROWSE_ = 'browse';
  BUTT_ = 'butt';
  CASCADE_ = 'cascade';
  CHAR_ = 'char';
  CHECKBUTTON_ = 'checkbutton';
  CHORD_ = 'chord';
  COMMAND_ = 'command';
  CURRENT_ = 'current';
  DOTBOX_ = 'dotbox';
  E_ = 'e';
  EW_ = 'ew';
  EXTENDED_ = 'extended';
  FALSE_ = 0;
  FIRST_ = 'first';
  FLAT_ = 'flat';
  GROOVE_ = 'groove';
  HIDDEN_ = 'hidden';
  INSERT_ = 'insert';
  INSIDE_ = 'inside';
  LAST_ = 'last';
  MITER_ = 'miter';
  MOVETO_ = 'moveto';
  MULTIPLE_ = 'multiple';
  N_ = 'n';
  NO_ = 0;
  NONE_ = 'none';
  NS_ = 'ns';
  NSEW_ = 'nsew';
  NUMERIC_ = 'numeric';
  OFF_ = 0;
  ON_ = 1;
  OUTSIDE_ = 'outside';
  PAGES_ = 'pages';
  PIESLICE_ = 'pieslice';
  PROJECTING_ = 'projecting';
  RADIOBUTTON_ = 'radiobutton';
  RAISED_ = 'raised';
  RIDGE_ = 'ridge';
  ROUND_ = 'round';
  S_ = 's';
  SCROLL_ = 'scroll';
  SEL_ = 'sel';
  SEL_FIRST_ = 'sel.first';
  SEL_LAST_ = 'sel.last';
  SEPARATOR_ = 'separator';
  SINGLE_ = 'single';
  SOLID_ = 'solid';
  SUNKEN_ = 'sunken';
  TRUE_ = 1;
  UNDERLINE_ = 'underline';
  UNITS_ = 'units';
  W_ = 'w';
  YES_ = 1;

type
  { Tk's own error, which an application catches around clipboard and widget
    calls that can fail (`except tk.TclError:`).

    Descends from the PYTHON root, which this unit reaches through `uses pylib`
    — not from sysutils' Pascal `Exception`, which this unit does not import at
    all. Since variant C the Python root is named `Exception` again (a sibling
    of sysutils' class of the same name under a shared `ExceptionBase`), so the
    bare name is unambiguous HERE precisely because this unit's `uses` names
    pylib and not sysutils. It spelled `PyException` only for the short window
    when that rename existed; the rename is gone, and with it the "maps in,
    never maps out" asymmetry that made `repr()` say the internal name.
    feature-a-one-exception-class-in-a-shared-unit. }
  TclError = class(Exception)
  end;

  Widget = class
  public
    path: AnsiString;         { the Tcl path name, e.g. `.w4.w9` }
    kind: AnsiString;         { `frame`, `canvas`, ... — for diagnostics }
    master: Variant;          { the widget it was made in; None for the root }
    constructor Create;

    { geometry managers }
    { `expand=True` is what applications write, so it is a Variant: a bool, a
      number, or absent. }
    procedure pack(const cnf: Variant = 0; const pykw: TPyDict = nil);
    { padx/pady are VARIANT: tkinter takes either a number or a (left, right)
      pair, and applications write both. See TkiOptPad. }
    procedure grid(const cnf: Variant = 0; const pykw: TPyDict = nil);
    procedure grid_columnconfigure(const index: Variant; const pykw: TPyDict = nil);
    procedure grid_rowconfigure(const index: Variant; const pykw: TPyDict = nil);
    { tkinter's other spelling of the same two calls }
    procedure columnconfigure(const index: Variant; const pykw: TPyDict = nil);
    procedure rowconfigure(const index: Variant; const pykw: TPyDict = nil);

    { common configuration. Two spellings on purpose: Python writes
      `w.configure(state="disabled")`, i.e. OPTIONS BY NAME, and NilPy binds
      keyword arguments by name over any subset — so the options an application
      actually sets are declared here as optional parameters. The raw-string form
      stays for anything not yet named (and is what the named form builds).
      An option this façade does not know is a compile error at the call site,
      which is the point: silently dropping a widget option would show up as a
      layout that is subtly wrong rather than as a diagnostic. }
    { yscrollcommand / xscrollcommand are VARIANT because Python passes a
      CALLABLE — `canvas.configure(yscrollcommand=self.scrollbar.set)` is the
      one spelling every scrollable widget uses. See TkiOptScrollCmd. }
    procedure configure(const cnf: Variant = 0; const pykw: TPyDict = nil);
    { `w.config(...)` — tkinter's own short spelling of configure, and what a
      real application writes about as often as the long one. }
    procedure config(const cnf: Variant = 0; const pykw: TPyDict = nil);
    { the raw form, for an option this façade has not named yet }
    procedure configure_raw(const opts: AnsiString);
    function cget(const option: Variant): Variant;
    procedure bind(const sequence, script: AnsiString);
    { the Python spelling: a CALLABLE handler. `self._on_wheel` arrives as a
      bound-method variant and is invoked with an Event; `add="+"` appends to
      the existing binding instead of replacing it, exactly as tkinter's does. }
    procedure bind(const sequence: AnsiString; const callback: Variant;
                   const add: AnsiString = ''); overload;
    { a binding on the `all` tag: every widget in the application, which is how
      a mouse wheel is caught wherever the pointer is. event.widget is None
      there (the binding belongs to no one widget). }
    procedure bind_all(const sequence: AnsiString; const callback: Variant;
                       const add: AnsiString = '');
    procedure unbind_all(const sequence: AnsiString);
    { `wm` commands, written on the root (`root.geometry("1000x700")`) as on a
      Toplevel. Here on Widget so both spell them; Tk refuses them on anything
      that is not a toplevel, as CPython's would not compile them at all. }
    procedure geometry(const spec: AnsiString);
    procedure minsize(width, height: Integer);
    procedure maxsize(width, height: Integer);
    procedure resizable(width, height: Boolean);
    { `root.wait_window(dialog)`: run the event loop until that window is
      destroyed -- how a modal dialog returns its answer. No argument waits for
      this widget itself. }
    procedure wait_window(window: Widget = nil);
    { `side.pack_propagate(False)`: keep the size the widget was GIVEN rather
      than shrinking to its children -- how a fixed-width side bar is made }
    function pack_propagate(const flag: Variant = #1): Variant;
    function grid_propagate(const flag: Variant = #1): Variant;
    { take the widget out of its manager without destroying it; pack() again
      brings it back }
    procedure pack_forget;
    procedure grid_forget;
    { `root.iconphoto(True, img)`: the window icon; True applies it to every
      toplevel created later as well }
    procedure iconphoto(asDefault: Boolean; const image: Variant);
    { a synthetic event, `w.event_generate("<<Refresh>>")` or a click with
      x=/y= -- how one part of an application pokes another through Tk }
    procedure event_generate(const sequence: AnsiString; x: Integer = -1;
                             y: Integer = -1; const when: AnsiString = '');
    { the toplevel window this widget lives in, and its title bar — an editor
      shows the open document's name there }
    function winfo_toplevel: Widget;
    procedure title(const text: AnsiString);
    { `root.protocol("WM_DELETE_WINDOW", on_close)` — the window-manager hook an
      application uses to save its session before the window closes. }
    procedure protocol(const name: AnsiString; const callback: Variant);
    function winfo_width: Integer;
    function winfo_height: Integer;
    { the widget's Tk class (`Frame`, `Label`; the root's is the className=
      it was created with) and whether it is on screen now -- 1 or 0, as
      CPython's }
    function winfo_class: AnsiString;
    function winfo_ismapped: Integer;
    { Python hands back a LIST OF WIDGETS, and applications call methods on the
      elements (`for w in frame.winfo_children(): w.destroy()`). Returning the
      raw Tcl string made those elements strings. }
    function winfo_children: TPyList;
    { tkinter keeps a `children` dict on every widget, keyed by the child's
      name, and an application clears it after destroying the children to drop
      the stale references (`pane.children.clear()`). Built on demand from Tk's
      own answer: clearing the returned dict drops OUR references, which is all
      the application is after — Tk's bookkeeping went with destroy(). }
    function GetChildren: TPyDict;
    property children: TPyDict read GetChildren;
    { the widget that has keyboard focus, or nil — applications compare it to
      themselves (`if self.focus_get() == self`) }
    function focus_get: Widget;
    { `w.focus_set()` — give this widget the keyboard focus; `focus_force` takes
      it even when the window manager has not given the toplevel focus yet, and
      `focus()` is tkinter's short spelling of the same thing. An editor calls
      these every time it opens or switches a document. }
    procedure focus_set;
    procedure focus_force;
    procedure focus;
    { the raw Tcl answer, for a caller that wants the paths }
    function winfo_children_paths: AnsiString;
    { Tk's timer queue. `after(ms, cb)` and `after_idle(cb)` return the Tcl id
      the application stores to cancel with — a debounce (`self._preview_job =
      cv.after(120, redraw)`) re-arms on every keystroke, so the id round trip
      has to work or the registry fills up. The callback slot is ONE-SHOT: it is
      handed back when the timer fires or is cancelled. }
    function after(ms: Integer; const callback: Variant): AnsiString; overload;
    { more arguments go to the callback }
    {$PYSTAR} function after(ms: Integer; const callback: Variant; args: TPyList): AnsiString; overload;
    procedure after(ms: Integer); overload;      { waits }
    function after_idle(const callback: Variant): AnsiString; overload;
    {$PYSTAR} function after_idle(const callback: Variant; args: TPyList): AnsiString; overload;
    { a Tcl command that calls `func`, its answer the command's: what a
      validatecommand with substitutions is made of }
    function register(const func: Variant): AnsiString;
    procedure after_cancel(const id: Variant);
    { the window-stacking and icon-state calls a secondary window needs to be
      brought back up (`analysis_window.deiconify(); analysis_window.lift()`) }
    procedure lift;
    procedure lower;                      { Python's name; PXX parses it contextually }
    procedure deiconify;
    procedure iconify;
    { `withdraw()` unmaps the window entirely (no taskbar entry, unlike
      iconify) -- the hidden-root idiom for a dialog-only app; deiconify()
      brings it back }
    procedure withdraw;
    { `state()`: 'normal', 'iconic', 'withdrawn' (Tk's `wm state`) }
    function state(const newstate: Variant = #1): Variant;
    { the X selection, as tkinter exposes it on every widget }
    function clipboard_get: AnsiString;
    procedure clipboard_clear;
    procedure clipboard_append(const text: AnsiString);
    { NOT `destroy`: Pascal is case-insensitive, so that name is every
      `destructor Destroy` in the RTL and PCL at once, and a dynamically-typed
      `widget.destroy()` then has too many candidate classes to dispatch. The
      frontend maps Python's spelling onto this one (pyparser.inc). }
    procedure destroy_;
    function nametowidget(const path: Variant): Variant;
    { the same through an untyped value }
    function __getitem__(const name: Variant): Variant;
    procedure __setitem__(const name, v: Variant);
    function keys: TPyList;
    { process pending events without entering the main loop — what a test (and
      plenty of real code) uses to make geometry and bindings take effect }
    procedure update;
    procedure update_idletasks;
    { tkinter puts mainloop/quit on EVERY widget, and `root.mainloop()` is how
      an application spells its event loop. Without the method the call fell
      through closed-world dispatch to a nil code pointer — a SIGSEGV the
      instant the loop was entered, with no diagnostic. }
    procedure mainloop;
    procedure quit;
    function winfo_exists: Integer;
    function winfo_viewable: Integer;
    function winfo_x: Integer;
    function winfo_y: Integer;
    function winfo_rootx: Integer;
    function winfo_rooty: Integer;
    function winfo_reqwidth: Integer;
    function winfo_reqheight: Integer;
    function winfo_screenwidth: Integer;
    function winfo_screenheight: Integer;
    function winfo_pointerx: Integer;
    function winfo_pointery: Integer;
    function winfo_depth: Integer;
    function winfo_name: AnsiString;
    function winfo_parent: AnsiString;
    function winfo_geometry: AnsiString;
    function winfo_manager: AnsiString;
    function winfo_rgb(const color: AnsiString): TPyList;
    function winfo_pixels(const distance: Variant): Integer;
    function winfo_fpixels(const distance: Variant): Double;
    function title: AnsiString; overload;
    function geometry: AnsiString; overload;
    procedure bell;
    procedure tkraise;
    procedure unbind(const sequence: AnsiString);
    function selection_get: AnsiString;
    function attributes(const option: AnsiString): Variant; overload;
    procedure attributes(const option: AnsiString; const value: Variant); overload;
    procedure overrideredirect(flag: Boolean);
    procedure wm_title(const text: AnsiString);
    procedure wm_geometry(const spec: AnsiString);
    procedure wm_protocol(const name: AnsiString; const callback: Variant);
    { `w["text"] = "x"`, `bar["value"] += 1`: any option Tk has for the widget }
    function GetOpt(const name: AnsiString): Variant;
    procedure SetOpt(const name: AnsiString; const v: Variant);
    property opts[const name: AnsiString]: Variant read GetOpt write SetOpt; default;
    procedure place(const pykw: TPyDict = nil);
    procedure place_configure(const pykw: TPyDict = nil);
    procedure place_forget;
    function place_info: Variant;
    function place_slaves: TPyList;
    procedure pack_configure(const pykw: TPyDict = nil);
    procedure grid_configure(const pykw: TPyDict = nil);
    function pack_info: Variant;
    function grid_info: Variant;
    function pack_slaves: TPyList;
    procedure grid_remove;
    function grid_size: TPyList;
    function grid_bbox(const column: Variant = #1; const row: Variant = #1; const col2: Variant = #1; const row2: Variant = #1): TPyList;
    function grid_location(const x: Variant; const y: Variant): TPyList;
    procedure grid_anchor(const anchor: Variant = #1);
    function grid_slaves(const pykw: TPyDict = nil): TPyList;
    procedure grab_set;
    procedure grab_set_global;
    procedure grab_release;
    function grab_current: Variant;
    function grab_status: Variant;
    procedure transient(const master: Variant = #1);
    procedure wm_transient(const master: Variant = #1);
    function wm_aspect(const a: Variant = #1; const b: Variant = #1; const c: Variant = #1; const d: Variant = #1): TPyList;
    function aspect(const a: Variant = #1; const b: Variant = #1; const c: Variant = #1; const d: Variant = #1): TPyList;
    function iconbitmap(const bitmap: Variant = #1): AnsiString;
    function wm_iconbitmap(const bitmap: Variant = #1): AnsiString;
    function iconname(const newName: Variant = #1): AnsiString;
    procedure group(const w: Variant = #1);
    procedure wm_deiconify;
    procedure wm_iconify;
    procedure wm_withdraw;
    function wm_state(const newstate: Variant = #1): AnsiString;
    function wm_minsize(const width: Variant = #1; const height: Variant = #1): TPyList;
    function wm_maxsize(const width: Variant = #1; const height: Variant = #1): TPyList;
    function minsize: TPyList; overload;
    function maxsize: TPyList; overload;
    procedure wm_overrideredirect(const flag: Variant);
    {$PYSTAR} function wm_attributes(args: TPyList): Variant;
    function wait_variable(const name: Variant): Variant;
    function waitvar(const name: Variant): Variant;
    procedure wait_visibility;
    function focus_displayof: Variant;
    function focus_lastfor: Variant;
    function tk_focusNext: Variant;
    function tk_focusPrev: Variant;
    function winfo_containing(const x: Variant; const y: Variant): Variant;
    function winfo_id: Integer;
    function winfo_pointerxy: TPyList;
    function winfo_screen: AnsiString;
    function winfo_cells: Integer;
    function winfo_visual: AnsiString;
    function winfo_screendepth: Integer;
    function winfo_screencells: Integer;
    function winfo_screenvisual: AnsiString;
    function winfo_screenmmwidth: Integer;
    function winfo_screenmmheight: Integer;
    function winfo_vrootx: Integer;
    function winfo_vrooty: Integer;
    function winfo_vrootwidth: Integer;
    function winfo_vrootheight: Integer;
    function winfo_server: AnsiString;
    function winfo_pathname(const id: Variant): AnsiString;
    function winfo_atom(const name: Variant): Integer;
    function winfo_atomname(const id: Variant): AnsiString;
    function info_patchlevel_: AnsiString;
    function getvar(const name: Variant = #1): Variant;
    procedure setvar(const name: Variant; const value: Variant);
    procedure option_add(const pattern: Variant; const value: Variant; const priority: Variant = #1);
    procedure option_clear;
    function option_get(const name: Variant; const className: Variant): AnsiString;
    procedure option_readfile(const fileName: Variant; const priority: Variant = #1);
    {$PYSTAR} procedure event_add(const virtual: Variant; sequences: TPyList);
    {$PYSTAR} procedure event_delete(const virtual: Variant; sequences: TPyList);
    function event_info(const virtual: Variant = #1): TPyList;
    procedure unbind_class(const className: Variant; const sequence: Variant);
    function image_names: TPyList;
    function image_types: TPyList;
    {$PYSTAR} procedure tk_setPalette(args: TPyList);
    function bbox(const column: Variant = #1; const row: Variant = #1; const col2: Variant = #1; const row2: Variant = #1): TPyList;
    procedure selection_clear;
    procedure selection_own;
    function wm_resizable(const width: Variant = #1; const height: Variant = #1): TPyList;
    function resizable: TPyList; overload;
    function wm_client(const name: Variant = #1): AnsiString;
    function client(const name: Variant = #1): AnsiString;
    function wm_command(const value: Variant = #1): AnsiString;
    function command(const value: Variant = #1): AnsiString;
    function wm_focusmodel(const model: Variant = #1): AnsiString;
    function focusmodel(const model: Variant = #1): AnsiString;
    function wm_frame: AnsiString;
    function frame: AnsiString;
    function wm_iconposition(const x: Variant = #1; const y: Variant = #1): Variant;
    function iconposition(const x: Variant = #1; const y: Variant = #1): Variant;
    function wm_iconname(const newName: Variant = #1): AnsiString;
    function wm_iconmask(const bitmap: Variant = #1): AnsiString;
    function iconmask(const bitmap: Variant = #1): AnsiString;
    function wm_iconwindow(const pathName: Variant = #1): Variant;
    function iconwindow(const pathName: Variant = #1): Variant;
    function wm_positionfrom(const who: Variant = #1): AnsiString;
    function positionfrom(const who: Variant = #1): AnsiString;
    function wm_sizefrom(const who: Variant = #1): AnsiString;
    function sizefrom(const who: Variant = #1): AnsiString;
    function wm_group(const pathName: Variant = #1): AnsiString;
    procedure wm_forget(const window: Variant);
    procedure wm_manage(const widget: Variant);
    procedure manage(const widget: Variant);
    {$PYSTAR} function wm_colormapwindows(wlist: TPyList): TPyList;
    {$PYSTAR} function colormapwindows(wlist: TPyList): TPyList;
    {$PYSTAR} procedure wm_iconphoto(const default_: Variant; images: TPyList);
    function slaves: TPyList;
    function info: Variant;
    procedure forget;
    function size: TPyList;
    function location(const x: Variant; const y: Variant): TPyList;
    procedure anchor(const anchor_: Variant = #1);
    function winfo_interps: TPyList;
    function winfo_colormapfull: Boolean;
    function winfo_visualid: AnsiString;
    function tk_strictMotif(const flag: Variant = #1): AnsiString;
    procedure tk_bisque;
    procedure tk_focusFollowsMouse;
    function getint(const s: Variant): Int64;
    function getdouble(const s: Variant): Double;
    function getboolean(const s: Variant): Boolean;
    function bindtags(const tagList: Variant = nil): Variant;
    function bind_class(const className: AnsiString; const sequence: Variant = nil; const func: Variant = nil; const add: Variant = nil): Variant;
    function instate(const statespec: Variant): Boolean; overload;
    {$PYSTAR} function instate(const statespec: Variant; const callback: Variant; args: TPyList): Variant; overload;
    function after_info(const id: Variant = nil): TPyList;
    function propagate(const flag: Variant = #1): Variant;
    function __str__: AnsiString;
  end;

  Frame = class(Widget)
  public
    { `padding` is ttk's, and an application writes it as a tuple:
      `ttk.Frame(root, padding=(8, 6))`. }
    constructor Create(master: Widget = nil; highlightthickness: Integer = -1;
                       const background: AnsiString = ''; width: Integer = -1;
                       height: Integer = -1; const padding: Variant = 0;
                       { a ttk style name, `ttk.Frame(style="Card.TFrame")` }
                       const style: AnsiString = '';
                       const bg: AnsiString = '';
                       const cursor: AnsiString = '';
                       { the focus-ring border classic frames draw, used
                         as a 1-pixel card outline (Vloot's cards) }
                       const highlightbackground: AnsiString = '';
                       const highlightcolor: AnsiString = '';
                       borderwidth: Integer = -1;
                       const relief: AnsiString = ''; const pykw: TPyDict = nil);
  end;

  { ttk's PanedWindow — songformatter's editor is a horizontal split. Written
    `ttk.PanedWindow(...)`, and `ttk` resolves onto this unit, so the ttk
    widgets live here beside the classic ones and use the `ttk::` command
    prefix (see lib/pcl/tk.pas's note on why ttk is worth the prefix). }
  PanedWindow = class(Widget)
  public
    constructor Create(master: Widget = nil; const orient: AnsiString = '';
                       width: Integer = -1; height: Integer = -1; const pykw: TPyDict = nil);
    { `paned.add(child, weight=1)` — a pane, optionally with a resize weight }
    procedure add(child: Widget; weight: Integer = -1; const pykw: TPyDict = nil);
    { `paned.sashpos(0, 300)` places the divider; the one-argument form reads
      it. An editor sets this to give the source pane its share on startup. }
    function sashpos(index: Integer): Integer; overload;
    procedure sashpos(index, newpos: Integer); overload;
    procedure remove(const child: Variant);
    procedure forget(const child: Variant);
    procedure insert(const pos: Variant; const child: Variant; const pykw: TPyDict = nil);
    function panes: TPyList;
    function identify(const x: Variant; const y: Variant): AnsiString;
    function panecget(const child: Variant; const option: Variant): Variant;
    procedure paneconfigure(const tagOrId: Variant; const pykw: TPyDict = nil);
    procedure paneconfig(const tagOrId: Variant; const pykw: TPyDict = nil);
    function pane(const child: Variant): TPyList;
    function proxy_coord: TPyList;
    procedure proxy_forget;
    procedure proxy_place(const x: Variant; const y: Variant);
    function sash_coord(const index: Variant): TPyList;
    procedure sash_mark(const index: Variant);
    procedure sash_place(const index: Variant; const x: Variant; const y: Variant);
  end;

  { ttk's Notebook — a tab strip. songformatter's whole multi-document UI is
    this widget: one tab per open song, plus a Settings tab.

    A tab is identified by the CHILD WIDGET in Python (`nb.select(doc)`), and
    Tcl identifies it by the child's PATH, so the two are the same thing once
    `.path` is read. `tabs()` gives those paths back as a Python list of
    strings, and `nametowidget` turns one into the widget again — which is why
    this unit keeps a path -> Widget registry. }
  Notebook = class(Widget)
  public
    constructor Create(master: Widget = nil; width: Integer = -1; height: Integer = -1; const pykw: TPyDict = nil);
    { `nb.add(child, text="Documents")` }
    procedure add(child: Widget; const text: AnsiString = '');
    { `nb.select()` reads the current tab's path; `nb.select(child)` switches;
      `nb.select(2)` switches by INDEX (what a session restore hands back).
      All three are FUNCTIONS returning the path: a receiver whose class is
      only known at run time dispatches by name, and overloads that disagree on
      whether they return anything cannot be given one type — the call then
      failed with "annotate the type / too dynamic". Tk's own `select` answers
      with the path in every form, so this is also what tkinter does. }
    function select: AnsiString; overload;
    function select(child: Widget): AnsiString; overload;
    function select(index: Integer): AnsiString; overload;
    { ...and a VARIANT argument -- an index read back from JSON, or a widget
      out of a list -- decided by its run-time tag. Without this a variant
      tied between the two overloads above, the first declared (Widget) won,
      and `nb.select(idx)` with `idx` from json.loads raised "expected an
      object argument, got int" (songformatter). Only the tag can decide:
      `nb.select(tabs[i])` holding a widget is just as ordinary.
      bug-n-a-variant-argument-picks-the-class-overload-without-a-tag-test }
    function select(const v: Variant): AnsiString; overload;
    { `nb.tab(child, text=...)` renames a tab — how a title follows its
      document. The read form is not modelled. }
    procedure tab(child: Widget; const text: AnsiString);
    { every tab's path, in order }
    function tabs: TPyList;
    { `nb.index("current")` — the selected tab's position, or the count for
      "end". Any other index expression is passed to Tcl as written. }
    function index(const which: Variant): Variant;
    procedure forget(child: Widget);
    { The widget a path names — the inverse of what tabs() yields. VARIANT, not
      Widget: the caller gets back whatever class was added (songformatter's
      tabs hold FormatText editors and it calls their own methods), and only a
      dynamic value can carry that. Typed `Widget` the result answered to the
      base class alone. }
    procedure insert(const pos: Variant; const child: Variant; const pykw: TPyDict = nil);
    procedure hide(const tab_id: Variant);
    function identify(const x: Variant; const y: Variant): AnsiString;
    procedure enable_traversal;
  end;

  { A menu, and the popup an application posts on right-click. }
  Menu = class(Widget)
  public
    constructor Create(master: Widget = nil; tearoff: Integer = -1; const pykw: TPyDict = nil);
    { `label` is what the application writes as a keyword, so that IS the
      parameter name — keyword arguments bind by name. }
    procedure add_command(const pykw: TPyDict = nil);
    procedure add_separator;
    { `menubar.add_cascade(label="File", menu=file_menu)` — a submenu. }
    procedure add_cascade(const pykw: TPyDict = nil);
    { `post(x_root, y_root)` places the popup at a SCREEN coordinate }
    procedure post(x, y: Integer);
    { `tk_popup(x_root, y_root)` — Tk's own popup helper: posts the menu and
      grabs the pointer, so a click elsewhere dismisses it. }
    procedure tk_popup(x, y: Integer);
    { `entryconfigure(index, state=...)` — `index` may be an entry's LABEL,
      which Tk matches as a pattern; that is the spelling apps use. }
    procedure entryconfigure(const index: Variant; const pykw: TPyDict = nil);
    procedure entryconfig(const index: Variant; const pykw: TPyDict = nil);
    procedure invoke(const index: Variant);
    procedure delete(const index1: Variant; const index2: Variant = 0);
    procedure add(const itemType: Variant; const pykw: TPyDict = nil);
    procedure add_checkbutton(const pykw: TPyDict = nil);
    procedure add_radiobutton(const pykw: TPyDict = nil);
    procedure insert(const index: Variant; const itemType: Variant; const pykw: TPyDict = nil);
    procedure insert_command(const index: Variant; const pykw: TPyDict = nil);
    procedure insert_checkbutton(const index: Variant; const pykw: TPyDict = nil);
    procedure insert_radiobutton(const index: Variant; const pykw: TPyDict = nil);
    procedure insert_cascade(const index: Variant; const pykw: TPyDict = nil);
    procedure insert_separator(const index: Variant; const pykw: TPyDict = nil);
    function entrycget(const index: Variant; const option: Variant): Variant;
    function index(const idx: Variant): Variant;
    procedure activate(const index: Variant);
    procedure unpost;
    function &type(const index: Variant): AnsiString;
    function xposition(const index: Variant): Integer;
    function yposition(const index: Variant): Integer;
  end;

  { A multi-line text widget. The subset is what an editor needs: put text in,
    take it out, clear it, and set the options songformatter sets. }
  Text = class(Widget)
  public
    constructor Create(master: Widget = nil; const wrap: AnsiString = '';
                       width: Integer = -1; height: Integer = -1;
                       const background: AnsiString = '';
                       const foreground: AnsiString = '';
                       const bg: AnsiString = ''; const fg: AnsiString = '';
                       const font: Variant = 0; undo: Boolean = False;
                       const state: AnsiString = '';
                       padx: Integer = -1; pady: Integer = -1;
                       borderwidth: Integer = -1;
                       const relief: AnsiString = '';
                       const cursor: AnsiString = '';
                       const yscrollcommand: Variant = 0;
                       const xscrollcommand: Variant = 0; const pykw: TPyDict = nil);
    { Tk indices are strings ("1.0", "end"); an application writes them
      verbatim, so they stay strings here rather than being modelled. }
    { tags= a tag, or a tuple of them, for the text inserted }
    procedure insert(const index: AnsiString; const chars: AnsiString;
                     const tags: Variant = 0);
    procedure delete(const first: AnsiString; const last: AnsiString = '');
    function get(const first: AnsiString; const last: AnsiString = ''): AnsiString;
    procedure tag_add(const tagName, first, last: AnsiString);
    { Style a tag: the options a rendered document needs. A tag is applied to a
      RANGE by tag_add, so text inserted between two `index` reads can be given
      a font, a colour, margins or spacing. }
    procedure tag_configure(const tagName: AnsiString; const pykw: TPyDict = nil);
    { Tk's own index arithmetic, resolved to a concrete `line.char` — the
      caller records where a run STARTED before inserting it. }
    function index(const idx: Variant): Variant;
    { scroll an index into view, and move a MARK (`insert` is the caret) —
      what "paste, then put the caret at the top" is made of }
    procedure see(const idx: AnsiString);
    procedure mark_set(const markName, idx: AnsiString);
    { The other half of the scrollbar wiring. A scrolled Text is written
      `sb.config(command=text.yview)` + `text.configure(yscrollcommand=sb.set)`,
      and Canvas has carried these since it was written — Text never did, so the
      canonical scrolled-TEXT pair raised `'Text' object has no attribute
      'yview'` at the moment Tk first drove the scrollbar. It reached the user as
      `'Scrollbar' object has no attribute 'set'`, which points at the healthy
      half of the pair. Found porting tkhtmlview. }
    procedure yview(const args: AnsiString);
    procedure yview_scroll(n: Integer; const what: AnsiString);
    procedure yview_moveto(fraction: Double);
    procedure xview(const args: AnsiString);
    procedure tag_remove(const tagName, first: AnsiString; const last: AnsiString = '');
    procedure tag_delete(const tagName: AnsiString);
    procedure tag_raise(const tagName: AnsiString);
    procedure tag_lower(const tagName: AnsiString);
    function tag_names(const index: AnsiString = ''): TPyList;
    function tag_ranges(const tagName: AnsiString): TPyList;
    function tag_nextrange(const tagName, index: AnsiString; const stopindex: AnsiString = ''): TPyList;
    function tag_prevrange(const tagName, index: AnsiString; const stopindex: AnsiString = ''): TPyList;
    procedure tag_bind(const tagName, sequence: AnsiString; const callback: Variant; const add: AnsiString = '');
    procedure tag_unbind(const tagName, sequence: AnsiString);
    function search(const pattern, index: AnsiString; const stopindex: AnsiString = ''; forwards: Boolean = False; backwards: Boolean = False; exact: Boolean = False; regexp: Boolean = False; nocase: Boolean = False): AnsiString;
    function compare(const index1, op, index2: AnsiString): Boolean;
    procedure replace(const index1, index2, chars: AnsiString);
    procedure edit_undo;
    procedure edit_redo;
    procedure edit_reset;
    procedure edit_separator;
    function edit_modified: Integer; overload;
    procedure edit_modified(flag: Boolean); overload;
    function mark_names: TPyList;
    procedure mark_unset(const markName: AnsiString);
    procedure mark_gravity(const markName, direction: AnsiString);
    procedure window_create(const index: AnsiString; window: Widget);
    function dlineinfo(const index: Variant): Variant;
    {$PYSTAR} function edit(args: TPyList): Variant;
    function tag_cget(const tagName: Variant; const option: Variant): Variant;
    procedure tag_config(const tagName: Variant; const pykw: TPyDict = nil);
    function mark_next(const index: Variant): Variant;
    function mark_previous(const index: Variant): Variant;
    function image_create(const index: Variant; const pykw: TPyDict = nil): AnsiString;
    function image_cget(const index: Variant; const option: Variant): Variant;
    procedure image_configure(const index: Variant; const pykw: TPyDict = nil);
    function image_names: TPyList;
    function window_cget(const index: Variant; const option: Variant): Variant;
    procedure window_configure(const index: Variant; const pykw: TPyDict = nil);
    procedure window_config(const index: Variant; const pykw: TPyDict = nil);
    function window_names: TPyList;
    procedure xview_moveto(const fraction: Variant);
    procedure xview_scroll(const number: Variant; const what: Variant);
    procedure scan_mark(const x: Variant; const y: Variant);
    procedure scan_dragto(const x: Variant; const y: Variant);
    procedure peer_create(const newPathName: Variant; const pykw: TPyDict = nil);
    function peer_names: TPyList;
    {$PYSTAR} procedure yview_pickplace(what: TPyList);
    function dump(const index1: Variant; const index2: Variant = nil; const command: Variant = nil; const pykw: TPyDict = nil): Variant;
    {$PYSTAR} function count(const index1: Variant; const index2: Variant; options: TPyList): Variant;
    function debug(const flag: Variant = nil): Variant;
  end;

  { What PhotoImage and BitmapImage share. Tk owns the pixels; the image goes
    when the object does, so a program keeps it as long as it shows, as in
    CPython. }
  TkiImage = class
  public
    name: AnsiString;         { the Tcl image name }
    destructor Destroy; override;
    function width: Integer;
    function height: Integer;
    function &type: AnsiString;
    procedure configure(const pykw: TPyDict = nil);
    procedure config(const pykw: TPyDict = nil);
    function __getitem__(const option: Variant): Variant;
    procedure __setitem__(const option, v: Variant);
    function __str__: AnsiString;
  end;

  PhotoImage = class(TkiImage)
  public
    constructor Create(const name: Variant = 0; const cnf: Variant = 0; const master: Variant = 0; const pykw: TPyDict = nil);
    procedure blank;
    function __getitem__(const option: Variant): Variant;
    function cget(const option: Variant): Variant;
    function get(x, y: Integer): Variant;
    procedure put(const data: Variant; const &to: Variant = 0);
    function zoom(const x: Variant; const y: Variant = 0; const from_coords: Variant = 0): PhotoImage;
    function subsample(const x: Variant; const y: Variant = 0; const from_coords: Variant = 0): PhotoImage;
    function copy(const from_coords: Variant = 0; const zoom: Variant = 0; const subsample: Variant = 0): PhotoImage;
    procedure copy_replace(const sourceImage: Variant; const from_coords: Variant = 0; const &to: Variant = 0; const shrink: Variant = 0; const zoom: Variant = 0; const subsample: Variant = 0; const compositingrule: Variant = 0);
    procedure read(const filename: Variant; const format: Variant = 0; const from_coords: Variant = 0; const &to: Variant = 0; const shrink: Variant = 0);
    procedure write(const filename: Variant; const format: Variant = 0; const from_coords: Variant = 0; const background: Variant = 0; const grayscale: Variant = 0);
    function data(const format: Variant = 0; const from_coords: Variant = 0; const background: Variant = 0; const grayscale: Variant = 0): Variant;
    function transparency_get(x, y: Integer): Boolean;
    procedure transparency_set(x, y: Integer; const &boolean: Variant);
  end;

  BitmapImage = class(TkiImage)
  public
    constructor Create(const name: Variant = 0; const cnf: Variant = 0; const master: Variant = 0; const pykw: TPyDict = nil);
  end;

  Canvas = class(Widget)
  public
    constructor Create(master: Widget = nil; highlightthickness: Integer = -1;
                       const background: AnsiString = ''; width: Integer = -1;
                       height: Integer = -1;
                       { a canvas driving a scrollbar reports its position the
                         same way a Text widget does — `yscrollcommand=yscroll.set` }
                       const yscrollcommand: Variant = 0;
                       const xscrollcommand: Variant = 0;
                       const scrollregion: AnsiString = '';
                       const cursor: AnsiString = '';
                       borderwidth: Integer = -1;
                       const bg: AnsiString = ''; const pykw: TPyDict = nil);
    function create_window(x, y: Integer; const window: AnsiString;
                           const anchor: AnsiString): Integer;
    { the Python spellings: a tuple coordinate and/or a widget as the window.
      `create_window((0, 0), window=self.content, anchor="nw")` is what tkinter
      applications actually write. }
    function create_window(const pos: Variant; window: Widget;
                           const anchor: AnsiString = ''): Integer; overload;
    function create_window(x, y: Integer; window: Widget;
                           const anchor: AnsiString = ''): Integer; overload;
    { font is a Variant: apps pass either a name or the (family, size, style)
      tuple _map_font-style helpers build. An AnsiString parameter took the
      tuple's object word as a string pointer and SEGFAULTED. }
    { `tags=` on every create_*: a tag string or a tuple of them -- what
      `delete("graph")` and `itemconfig("dot", ...)` later name. }
    function create_text(x, y: Double; const text: AnsiString;
                         const anchor: AnsiString = ''; const fill: AnsiString = '';
                         const font: Variant = 0; const tags: Variant = 0): Integer;
    { The coordinates are Variants because Python writes them three ways:
      four numbers, one flat list `[x0, y0, x1, y1, ...]`, or a list of
      (x, y) pairs. A sequence in x1 is the whole coordinate list and y1..y2
      are then ignored -- a graph's polyline is the list form. }
    function create_line(const x1: Variant; const y1: Variant = 0;
                         const x2: Variant = 0; const y2: Variant = 0;
                         const fill: AnsiString = '';
                         width: Double = -1; const tags: Variant = 0;
                         const smooth: Variant = 0;
                         const capstyle: AnsiString = '';
                         const joinstyle: AnsiString = ''): Integer;
    { a filled area -- the shaded region under a history graph }
    function create_polygon(const x1: Variant; const y1: Variant = 0;
                            const x2: Variant = 0; const y2: Variant = 0;
                            const fill: AnsiString = '';
                            const outline: AnsiString = '';
                            width: Double = -1; const tags: Variant = 0;
                            const smooth: Variant = 0): Integer;
    function create_rectangle(const x1: Variant; const y1: Variant = 0;
                              const x2: Variant = 0; const y2: Variant = 0;
                              const outline: AnsiString = '';
                              const fill: AnsiString = '';
                              width: Double = -1; const tags: Variant = 0): Integer;
    function create_oval(const x1: Variant; const y1: Variant = 0;
                         const x2: Variant = 0; const y2: Variant = 0;
                         const outline: AnsiString = '';
                         const fill: AnsiString = '';
                         width: Double = -1; const tags: Variant = 0): Integer;
    { `coords(item)` answers the item's coordinates as floats; with more it
      MOVES the item -- a live graph updates its line this way instead of
      deleting and redrawing. The list form `coords(item, pts)` is the one for
      a polyline of any length (a star-unpacked `*pts` needs as many slots as
      points, which a fixed signature cannot have). }
    function coords(const item: Variant): TPyList; overload;
    function coords(const item, x1: Variant; const y1: Variant = 0;
                    const x2: Variant = 0; const y2: Variant = 0): TPyList; overload;
    function itemcget(const item: Variant; const option: AnsiString): AnsiString;
    { item IDs, as CPython's tuple of ints (a list here) }
    function find_all: TPyList;
    function find_withtag(const tagOrId: Variant): TPyList;
    procedure tag_raise(const tagOrId: Variant);
    procedure tag_lower(const tagOrId: Variant);
    procedure yview_moveto(fraction: Double);
    procedure xview_moveto(fraction: Double);
    function create_image(x, y: Double; image: TkiImage;
                          const anchor: AnsiString = ''): Integer;
    { the raw form, mirroring configure_raw: an option this façade has not
      named yet. Kept under a DIFFERENT name — a same-name overload made the
      keyword form ambiguous, and NilPy binds keyword arguments against the
      statically chosen overload. }
    procedure itemconfigure_raw(const item: Variant; const opts: AnsiString);
    { the Python spelling: options BY NAME, like Widget.configure }
    procedure itemconfigure(const item: Variant; width: Double = -1;
                            height: Integer = -1; const state: AnsiString = '';
                            const fill: AnsiString = '';
                            const text: AnsiString = #1;
                            const outline: AnsiString = '';
                            const font: Variant = 0;
                            const anchor: AnsiString = '');
    { CPython's short name for itemconfigure }
    procedure itemconfig(const item: Variant; width: Double = -1;
                         height: Integer = -1; const state: AnsiString = '';
                         const fill: AnsiString = '';
                         const text: AnsiString = #1;
                         const outline: AnsiString = '';
                         const font: Variant = 0;
                         const anchor: AnsiString = '');
    procedure delete_all;
    { tkinter's own spelling: `canvas.delete("all")` / `canvas.delete(item_id)`.
      Only delete_all existed, so the standard call fell through to a dynamic
      attribute that was None and jumped to address 0 — songformatter's preview
      redraw starts with exactly this line. Variant so an item ID works too
      (same reason as bbox below). }
    procedure delete(const item: Variant);
    { An item is named by its ID or by a TAG — `canvas.bbox("all")` is the
      commonest call in the whole widget, so an Integer parameter refused the
      normal spelling. Variant takes both (see TkiItemSpec). }
    { Python gets a 4-TUPLE of integers (x0, y0, x1, y1), or None when the tag
      matches nothing — `bbox[1]` is a coordinate, and applications index it.
      Returned as the raw Tcl string, indexing gave a CHARACTER and comparing it
      to a number raised "comparison of a string with a number" (songformatter's
      scrollregion fit). `bbox_str` keeps the raw form for a caller that wants
      it. }
    function bbox(const item: Variant): Variant;
    function bbox_str(const item: Variant): AnsiString;
    procedure yview(const args: AnsiString);
    procedure yview_scroll(n: Integer; const what: AnsiString);
    procedure xview(const args: AnsiString);
    procedure set_scrollregion(x1, y1, x2, y2: Integer);
    procedure move(const item: Variant; dx, dy: Double);
    procedure moveto(const item: Variant; x, y: Double);
    procedure scale(const item: Variant; xorigin, yorigin, xs, ys: Double);
    function type_(const item: Variant): Variant;
    function canvasx(screenx: Double): Double;
    function canvasy(screeny: Double): Double;
    function find_closest(x, y: Double): TPyList;
    function find_overlapping(x1, y1, x2, y2: Double): TPyList;
    function find_enclosed(x1, y1, x2, y2: Double): TPyList;
    function find_above(const tagOrId: Variant): TPyList;
    function find_below(const tagOrId: Variant): TPyList;
    function gettags(const item: Variant): TPyList;
    procedure addtag_withtag(const newtag: AnsiString; const tagOrId: Variant);
    procedure dtag(const item, tagToDelete: Variant);
    procedure tag_bind(const tagOrId: Variant; const sequence: AnsiString; const callback: Variant; const add: AnsiString = '');
    procedure tag_unbind(const tagOrId: Variant; const sequence: AnsiString);
    procedure xview_scroll(n: Integer; const what: AnsiString);
    function create_arc(const x1: Variant; const y1: Variant = 0; const x2: Variant = 0; const y2: Variant = 0; const start: Variant = 0; const extent: Variant = 0; const fill: AnsiString = ''; const outline: AnsiString = ''; const style: AnsiString = ''; width: Double = -1; const tags: Variant = 0): Integer;
    {$PYSTAR} procedure delete(items: TPyList); overload;
    {$PYSTAR} procedure addtag(args: TPyList);
    procedure addtag_above(const newtag: Variant; const tagOrId: Variant);
    procedure addtag_below(const newtag: Variant; const tagOrId: Variant);
    procedure addtag_all(const newtag: Variant);
    procedure addtag_closest(const newtag: Variant; const x: Variant; const y: Variant; const halo: Variant = #1; const start: Variant = #1);
    procedure addtag_enclosed(const newtag: Variant; const x1: Variant; const y1: Variant; const x2: Variant; const y2: Variant);
    procedure addtag_overlapping(const newtag: Variant; const x1: Variant; const y1: Variant; const x2: Variant; const y2: Variant);
    function create_bitmap(const x: Variant; const y: Variant; const pykw: TPyDict = nil): Integer;
    procedure dchars(const tagOrId: Variant; const first: Variant; const last: Variant = #1);
    {$PYSTAR} function find(args: TPyList): TPyList;
    function focus(const tagOrId: Variant): Variant;
    procedure icursor(const tagOrId: Variant; const index: Variant);
    function index(const tagOrId: Variant; const idx: Variant): Variant;
    procedure insert(const tagOrId: Variant; const beforeThis: Variant; const text: Variant);
    function postscript(const pykw: TPyDict = nil): Variant;
    procedure scan_mark(const x: Variant; const y: Variant);
    procedure scan_dragto(const x: Variant; const y: Variant; const gain: Variant = #1);
    procedure select_adjust(const tagOrId: Variant; const index: Variant);
    procedure select_clear;
    procedure select_from(const tagOrId: Variant; const index: Variant);
    function select_item: Variant;
    procedure select_to(const tagOrId: Variant; const index: Variant);
  end;

  Scrollbar = class(Widget)
  public
    { `command=` takes the scrolled widget's own yview/xview METHOD in Python
      (`tk.Scrollbar(self, orient="vertical", command=self.canvas.yview)`), so
      it is a Variant. See TkiOptScrollCmd for how that is wired. }
    { the orientation it was built with, so a LATER `sb.config(command=...)`
      still knows whether the scrolled widget's yview or xview is meant —
      the callable itself carries only {code, receiver}, not the method name }
    fOrient: AnsiString;
    constructor Create(master: Widget = nil; const orient: AnsiString = '';
                       const command: Variant = 0; const pykw: TPyDict = nil);
    procedure set(const first, last: AnsiString);
    { `yscroll.config(command=cv.yview)` — the other half of the scrollbar
      wiring, written after both widgets exist. }
    
    
    function activate(const index: Variant = #1): AnsiString;
    function delta(const deltax: Variant; const deltay: Variant): Double;
    function fraction(const x: Variant; const y: Variant): Double;
    function identify(const x: Variant; const y: Variant): AnsiString;
    function get: TPyList;
  end;

  { Named exactly as Python names it. The trailing-underscore spelling was a
    symmetry habit, and it cost the mission its whole point: an application
    writes `tk.Label(...)` and must not have to write anything else. }
  Label = class(Widget)
  public
    { `font=` is a Tk font SPEC: a name, or the (family, size, style) tuple
      applications write — `font=("TkDefaultFont", 10, "bold")`. Variant takes
      both; see TkiOptFont. }
    constructor Create(master: Widget = nil; const text: AnsiString = '';
                       const anchor: AnsiString = ''; const font: Variant = 0;
                       { `textvariable=` follows a StringVar — a caption that
                         updates when the variable does, which is how a status
                         line is written. }
                       const textvariable: Variant = 0;
                       const foreground: AnsiString = '';
                       const background: AnsiString = '';
                       const padding: Variant = 0;
                       { a ttk style name, `ttk.Label(style="Header.TLabel")` }
                       const style: AnsiString = '';
                       const bg: AnsiString = ''; const fg: AnsiString = '';
                       const cursor: AnsiString = '';
                       { classic-label layout: multi-line alignment, inner
                         padding, the width at which text wraps (pixels) }
                       const justify: AnsiString = '';
                       padx: Integer = -1; pady: Integer = -1;
                       wraplength: Integer = -1; width: Integer = -1;
                       borderwidth: Integer = -1;
                       const relief: AnsiString = ''; const pykw: TPyDict = nil);
    procedure set_text(const value: AnsiString);
  end;

  Entry = class(Widget)
  public
    { `textvariable=` takes the VARIABLE OBJECT, like Checkbutton's `variable=` }
    constructor Create(master: Widget = nil; const textvariable: Variant = 0;
                       width: Integer = -1; const font: Variant = 0;
                       const background: AnsiString = '';
                       const foreground: AnsiString = '';
                       const bg: AnsiString = ''; const fg: AnsiString = '';
                       const show: AnsiString = '';
                       const state: AnsiString = '';
                       const justify: AnsiString = ''; const pykw: TPyDict = nil);
    function get: AnsiString;
    procedure insert(const index: Variant; const value: AnsiString);
    procedure delete(const first: Variant; const last: Variant = 0);
    procedure icursor(const index: Variant);
    function index(const idx: Variant): Variant;
    procedure select_range(const first, last: Variant);
    procedure selection_range(const first, last: Variant);
    procedure selection_clear;
    function selection_present: Boolean;
    procedure scan_mark(const x: Variant);
    procedure scan_dragto(const x: Variant);
    procedure select_adjust(const index: Variant);
    procedure selection_adjust(const index: Variant);
    procedure select_clear;
    procedure select_from(const index: Variant);
    procedure selection_from(const index: Variant);
    function select_present: Boolean;
    procedure select_to(const index: Variant);
    procedure selection_to(const index: Variant);
    {$PYSTAR} function xview(args: TPyList): TPyList;
    procedure xview_moveto(const fraction: Variant);
    procedure xview_scroll(const number: Variant; const what: Variant);
  end;

  { A push button — `ttk.Button(panel, text="New", command=fn)`. Every toolbar
    in songformatter is these. `textvariable=` follows a StringVar, which is
    how a caption that changes (a BPM readout) is written. }
  Button = class(Widget)
  public
    constructor Create(master: Widget = nil; const text: AnsiString = '';
                       const command: Variant = 0;
                       const textvariable: Variant = 0;
                       const state: AnsiString = '';
                       width: Integer = -1; const pykw: TPyDict = nil);
    procedure invoke;
    procedure flash;
  end;

  { `ttk.Separator(panel, orient="vertical")` — a divider line. }
  Separator = class(Widget)
  public
    constructor Create(master: Widget = nil; const orient: AnsiString = ''; const pykw: TPyDict = nil);
  end;

  Checkbutton = class(Widget)
  public
    { `variable=` takes the VARIABLE OBJECT in Python, and on/offvalue are
      whatever type the variable holds — booleans for a BooleanVar. Variants
      accept all of it; TkiVarName reads a variable object's Tcl name. }
    constructor Create(master: Widget = nil; const text: AnsiString = '';
                       const variable: Variant = 0;
                       const onvalue: Variant = 0;
                       const offvalue: Variant = 0;
                       const anchor: AnsiString = '';
                       const command: Variant = 0; const pykw: TPyDict = nil);
    procedure select;
    procedure deselect;
    procedure toggle;
    procedure invoke;
    procedure flash;
  end;

  { The event object a bound handler receives. Tk substitutes the % codes into
    the callback script and the dispatcher fills these in; the names are
    tkinter's, because handlers read them (`event.delta`, `event.width`). A
    field Tk did not substitute stays -1 / '' rather than guessing. }
  Event = class
  public
    x: Integer;
    y: Integer;
    delta: Integer;
    num: Integer;
    width: Integer;
    height: Integer;
    keysym: AnsiString;
    { the Widget the binding was made on, as in CPython; None for bind_all }
    widget: Variant;
    x_root: Integer;          { on the screen: where a context menu goes }
    y_root: Integer;
    state: Integer;           { the modifier keys }
    char_: AnsiString;
    keycode: Integer;
    constructor Create;
  end;

  { tkinter's variable objects. A Tcl variable by name, which is how the real
    thing works too. }
  StringVar = class
  public
    name: AnsiString;
    { `StringVar(value="x")` — tkinter's initial value, by keyword }
    constructor Create(const master: Variant = nil; const value: Variant = nil; const name: Variant = nil);
    function __str__: AnsiString;
    function get: AnsiString;
    procedure set(const value: AnsiString);
    { the Python spelling of a variable trace: `var.trace_add("write", cb)` }
    function trace_add(const mode: Variant; const callback: Variant): AnsiString;
    procedure trace_remove(const mode, cbname: AnsiString);
    function trace_info: TPyList;
    function trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
    function trace(const mode: AnsiString; const callback: Variant): AnsiString;
    procedure initialize(const value: Variant);
  end;

  BooleanVar = class
  public
    name: AnsiString;
    { `BooleanVar(value=True)`. Variant so an omitted value stays distinct from
      False, which the Tcl variable must not start as when nothing was asked. }
    constructor Create(const master: Variant = nil; const value: Variant = nil; const name: Variant = nil);
    function __str__: AnsiString;
    function get: Boolean;
    procedure set(value: Boolean);
    { the Python spelling of a variable trace: `var.trace_add("write", cb)` }
    function trace_add(const mode: Variant; const callback: Variant): AnsiString;
    procedure trace_remove(const mode, cbname: AnsiString);
    function trace_info: TPyList;
    function trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
    function trace(const mode: AnsiString; const callback: Variant): AnsiString;
    procedure initialize(const value: Variant);
  end;

  IntVar = class
  public
    name: AnsiString;
    constructor Create(const master: Variant = nil; const value: Variant = nil; const name: Variant = nil);
    function __str__: AnsiString;
    function get: Integer;
    procedure set(const value: Variant);
    function trace_add(const mode: Variant; const callback: Variant): AnsiString;
    procedure trace_remove(const mode, cbname: AnsiString);
    function trace_info: TPyList;
    function trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
    function trace(const mode: AnsiString; const callback: Variant): AnsiString;
    procedure initialize(const value: Variant);
  end;

  DoubleVar = class
  public
    name: AnsiString;
    constructor Create(const master: Variant = nil; const value: Variant = nil; const name: Variant = nil);
    function __str__: AnsiString;
    function get: Double;
    procedure set(const value: Variant);
    function trace_add(const mode: Variant; const callback: Variant): AnsiString;
    procedure trace_remove(const mode, cbname: AnsiString);
    function trace_info: TPyList;
    function trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
    function trace(const mode: AnsiString; const callback: Variant): AnsiString;
    procedure initialize(const value: Variant);
  end;

  Radiobutton = class(Widget)
  public
    constructor Create(master: Widget = nil; const text: AnsiString = ''; const variable: Variant = 0; const value: Variant = 0; const command: Variant = 0; const anchor: AnsiString = ''; const state: AnsiString = ''; const font: Variant = 0; width: Integer = -1; const background: AnsiString = ''; const foreground: AnsiString = ''; const bg: AnsiString = ''; const fg: AnsiString = ''; const pykw: TPyDict = nil);
    procedure select;
    procedure deselect;
    procedure invoke;
    procedure flash;
  end;

  LabelFrame = class(Widget)
  public
    constructor Create(master: Widget = nil; const text: AnsiString = ''; const padding: Variant = 0; width: Integer = -1; height: Integer = -1; padx: Integer = -1; pady: Integer = -1; const font: Variant = 0; borderwidth: Integer = -1; const relief: AnsiString = ''; const labelanchor: AnsiString = ''; const background: AnsiString = ''; const foreground: AnsiString = ''; const bg: AnsiString = ''; const fg: AnsiString = ''; const pykw: TPyDict = nil);
  end;

  Listbox = class(Widget)
  public
    constructor Create(master: Widget = nil; width: Integer = -1; height: Integer = -1; const selectmode: AnsiString = ''; const listvariable: Variant = 0; const font: Variant = 0; const exportselection: Variant = 0; const yscrollcommand: Variant = 0; const xscrollcommand: Variant = 0; const background: AnsiString = ''; const foreground: AnsiString = ''; const bg: AnsiString = ''; const fg: AnsiString = ''; const pykw: TPyDict = nil);
    procedure insert(const index: Variant; const i1: Variant; const i2: Variant = 0; const i3: Variant = 0; const i4: Variant = 0; const i5: Variant = 0; const i6: Variant = 0; const i7: Variant = 0; const i8: Variant = 0); overload;
    {$PYSTAR} procedure insert(const index: Variant; elements: TPyList); overload;
    procedure delete(const first: Variant; const last: Variant = 0);
    function get(const first: Variant; const last: Variant = 0): Variant;
    function size: Integer;
    function curselection: TPyList;
    function index(const idx: Variant): Variant;
    function nearest(y: Integer): Integer;
    procedure see(const index: Variant);
    procedure activate(const index: Variant);
    procedure selection_set(const first: Variant; const last: Variant = 0);
    procedure selection_clear(const first: Variant; const last: Variant = 0);
    function selection_includes(const index: Variant): Boolean;
    procedure select_set(const first: Variant; const last: Variant = 0);
    procedure select_clear(const first: Variant; const last: Variant = 0);
    function select_includes(const index: Variant): Boolean;
    procedure yview(const args: AnsiString);
    procedure yview_moveto(fraction: Double);
    procedure yview_scroll(n: Integer; const what: AnsiString);
    procedure xview(const args: AnsiString);
    procedure xview_moveto(fraction: Double);
    procedure xview_scroll(n: Integer; const what: AnsiString);
    function itemcget(const index: Variant; const option: Variant): Variant;
    procedure itemconfigure(const index: Variant; const pykw: TPyDict = nil);
    procedure itemconfig(const index: Variant; const pykw: TPyDict = nil);
    procedure scan_mark(const x: Variant; const y: Variant);
    procedure scan_dragto(const x: Variant; const y: Variant);
    procedure select_anchor(const index: Variant);
    procedure selection_anchor(const index: Variant);
  end;

  Scale = class(Widget)
  public
    constructor Create(master: Widget = nil; const from_: Variant = 0; const &to: Variant = 100; const orient: AnsiString = ''; const length: Variant = 0; const resolution: Variant = 0; const variable: Variant = 0; const command: Variant = 0; const label: AnsiString = ''; const showvalue: Variant = 0; const tickinterval: Variant = 0; width: Integer = -1; const state: AnsiString = ''; const background: AnsiString = ''; const foreground: AnsiString = ''; const bg: AnsiString = ''; const fg: AnsiString = ''; const pykw: TPyDict = nil);
    function get: Variant;
    procedure set(const value: Variant);
    function coords(const value: Variant = #1): TPyList;
    function identify(const x: Variant; const y: Variant): AnsiString;
  end;

  Spinbox = class(Entry)
  public
    constructor Create(master: Widget = nil; const from_: Variant = 0; const &to: Variant = 0; const increment: Variant = 0; const values: Variant = 0; const textvariable: Variant = 0; width: Integer = -1; const command: Variant = 0; const wrap: Variant = 0; const state: AnsiString = ''; const format: AnsiString = ''; const font: Variant = 0; const justify: AnsiString = ''; const background: AnsiString = ''; const foreground: AnsiString = ''; const bg: AnsiString = ''; const fg: AnsiString = ''; const pykw: TPyDict = nil);
    procedure invoke(const element: AnsiString);
    function identify(const x: Variant; const y: Variant): AnsiString;
  end;

  Combobox = class(Entry)
  public
    constructor Create(master: Widget = nil; const values: Variant = 0; const textvariable: Variant = 0; const state: AnsiString = ''; width: Integer = -1; height: Integer = -1; const postcommand: Variant = 0; const font: Variant = 0; const justify: AnsiString = ''; const style: AnsiString = ''; const pykw: TPyDict = nil);
    function current: Integer; overload;
    procedure current(newindex: Integer); overload;
    procedure set(const value: Variant);
  end;

  { every option by its own name }
  Message = class(Widget)
  public
    constructor Create(master: Widget = nil; const pykw: TPyDict = nil);
  end;

  Sizegrip = class(Widget)
  public
    constructor Create(master: Widget = nil; const pykw: TPyDict = nil);
  end;

  Menubutton = class(Widget)
  public
    constructor Create(master: Widget = nil; const pykw: TPyDict = nil);
  end;

  { `OptionMenu(root, var, "a", "b", command=f)`: a button showing the
    variable, whose menu sets it; f gets the choice }
  OptionMenu = class(Menubutton)
  private
    fMenu: Menu;
  public
    {$PYSTAR} constructor Create(master: Widget; const variable: Variant; const value: Variant; values: TPyList; const pykw: TPyDict = nil);
  end;

  Progressbar = class(Widget)
  public
    constructor Create(master: Widget = nil; const orient: AnsiString = ''; const length: Variant = 0; const mode: AnsiString = ''; const maximum: Variant = 0; const value: Variant = 0; const variable: Variant = 0; const style: AnsiString = ''; const pykw: TPyDict = nil);
    procedure start(interval: Integer = 50);
    procedure stop;
    procedure step(amount: Double = 1);
  end;

  { rows are named by their id, which insert() answers }
  Treeview = class(Widget)
  public
    constructor Create(master: Widget = nil; const columns: Variant = 0; const show: Variant = 0; height: Integer = -1; const selectmode: AnsiString = ''; const displaycolumns: Variant = 0; const padding: Variant = 0; const yscrollcommand: Variant = 0; const xscrollcommand: Variant = 0; const style: AnsiString = ''; const pykw: TPyDict = nil);
    function insert(const parent, index: Variant; const iid: Variant = 0; const text: Variant = 0; const values: Variant = 0; const open: Variant = 0; const tags: Variant = 0): AnsiString;
    function item(const id: Variant; const option: Variant = 0; const text: Variant = 0; const values: Variant = 0; const open: Variant = 0; const tags: Variant = 0; const image: Variant = 0): Variant;
    function heading(const id: Variant; const option: Variant = 0; const text: Variant = 0; const anchor: Variant = 0; const command: Variant = 0; const image: Variant = 0): Variant;
    function column(const id: Variant; const option: Variant = 0; const width: Variant = 0; const minwidth: Variant = 0; const anchor: Variant = 0; const stretch: Variant = 0): Variant;
    procedure tag_configure(const tagname: AnsiString; const background: AnsiString = ''; const foreground: AnsiString = ''; const font: Variant = 0);
    procedure tag_bind(const tagname, sequence: AnsiString; const callback: Variant);
    function set(const id: Variant; const column: Variant = 0; const value: Variant = 0): Variant;
    function get_children(const item: Variant = 0): TPyList;
    procedure delete(const i1: Variant; const i2: Variant = 0; const i3: Variant = 0; const i4: Variant = 0; const i5: Variant = 0; const i6: Variant = 0; const i7: Variant = 0; const i8: Variant = 0); overload;
    {$PYSTAR} procedure delete(items: TPyList); overload;
    procedure detach(const i1: Variant; const i2: Variant = 0; const i3: Variant = 0; const i4: Variant = 0; const i5: Variant = 0; const i6: Variant = 0; const i7: Variant = 0; const i8: Variant = 0); overload;
    {$PYSTAR} procedure detach(items: TPyList); overload;
    procedure selection_set(const i1: Variant; const i2: Variant = 0; const i3: Variant = 0; const i4: Variant = 0; const i5: Variant = 0; const i6: Variant = 0; const i7: Variant = 0; const i8: Variant = 0); overload;
    {$PYSTAR} procedure selection_set(items: TPyList); overload;
    procedure selection_add(const i1: Variant; const i2: Variant = 0; const i3: Variant = 0; const i4: Variant = 0; const i5: Variant = 0; const i6: Variant = 0; const i7: Variant = 0; const i8: Variant = 0); overload;
    {$PYSTAR} procedure selection_add(items: TPyList); overload;
    procedure selection_remove(const i1: Variant; const i2: Variant = 0; const i3: Variant = 0; const i4: Variant = 0; const i5: Variant = 0; const i6: Variant = 0; const i7: Variant = 0; const i8: Variant = 0); overload;
    {$PYSTAR} procedure selection_remove(items: TPyList); overload;
    procedure selection_toggle(const i1: Variant; const i2: Variant = 0; const i3: Variant = 0; const i4: Variant = 0; const i5: Variant = 0; const i6: Variant = 0; const i7: Variant = 0; const i8: Variant = 0); overload;
    {$PYSTAR} procedure selection_toggle(items: TPyList); overload;
    function selection: TPyList;
    function focus(const item: Variant = 0): AnsiString;
    procedure see(const item: Variant);
    function exists(const item: Variant): Boolean;
    function index(const item: Variant): Variant;
    function parent(const item: Variant): AnsiString;
    function next(const item: Variant): AnsiString;
    function prev(const item: Variant): AnsiString;
    procedure move(const item, parent, index: Variant);
    function identify_row(y: Integer): AnsiString;
    function identify_column(x: Integer): AnsiString;
    function identify_region(x, y: Integer): AnsiString;
    procedure yview(const args: AnsiString);
    procedure yview_moveto(fraction: Double);
    procedure yview_scroll(n: Integer; const what: AnsiString);
    procedure xview(const args: AnsiString);
    procedure xview_moveto(fraction: Double);
    procedure xview_scroll(n: Integer; const what: AnsiString);
    function identify(const component: Variant; const x: Variant; const y: Variant): AnsiString;
    function identify_element(const x: Variant; const y: Variant): AnsiString;
    procedure reattach(const item: Variant; const parent: Variant; const index: Variant);
    {$PYSTAR} procedure set_children(const item: Variant; newchildren: TPyList);
    function tag_has(const tagname: Variant; const item: Variant): Boolean; overload;
    function tag_has(const tagname: Variant): TPyList; overload;
  end;

  { `tk.Toplevel(root)` — a second window: a help viewer, a dialog, an analysis
    panel. Tcl's `toplevel`, so it takes the same window operations as the root
    (title, geometry) and the same widget operations as any other container. }
  Toplevel = class(Widget)
  public
    constructor Create(master: Widget = nil; const background: AnsiString = '';
                       const bg: AnsiString = ''; const pykw: TPyDict = nil);
    { `transient(parent)` / `grab_set()` are what a modal dialog writes. }
    procedure transient(parent: Widget);
    procedure grab_set;
    procedure grab_release;
  end;

  { The root window as Python spells it: `root = tk.Tk()`. Tcl's root is a
    process-wide singleton, so every construction hands back the same '.' path;
    the class exists so the application's own spelling compiles. }
  Tk = class(Widget)
  public
    { className= names the application class (WM_CLASS), as CPython's;
      only the first Tk() can set it, since Tk starts once }
    constructor Create(const className: AnsiString = '');
  end;

  { `ttk.Style()`: the theme and the named styles ttk widgets take with
    `style=`. One `ttk::style` command per call, as CPython's does. Options
    are the ones a themed application sets; `ttk::style configure` takes them
    for any style name, so an option a given element ignores is harmless. }
  Style = class
  public
    constructor Create;
    { `style.theme_use('clam')`; with no name it answers the current theme }
    function theme_use(const themename: AnsiString = ''): AnsiString;
    function theme_names: TPyList;
    function configure(const style: AnsiString; const query_opt: Variant = nil; const pykw: TPyDict = nil): Variant;
    { `style.map("Tile.TFrame", background=[("active", "#333"),
      ("selected", "#444")])`: per-STATE values, which is how a themed
      widget changes colour on hover or selection without the application
      reconfiguring it. Each pair is (state..., value); a compound state like
      ("!disabled", "active", value) is every element but the last. }
    function map(const style: AnsiString; const query_opt: Variant = nil; const pykw: TPyDict = nil): Variant;
    function lookup(const style: Variant; const option: Variant; const state: Variant = #1; const default_: Variant = #1): Variant;
    {$PYSTAR} procedure element_create(const elementname: Variant; const etype: Variant; args: TPyList);
    function element_names: TPyList;
    function element_options(const elementname: Variant): TPyList;
    function layout(const style: AnsiString; const layoutspec: Variant = nil): Variant;
    procedure theme_settings(const themename: AnsiString; const settings: Variant);
    procedure theme_create(const themename: AnsiString; const parent: Variant = nil; const settings: Variant = nil);
  end;

{ The Text class under a name that does NOT collide with the RTL's `Text`
  record, so another unit can declare a field of this type at all. }
type
  TkTextWidget = Text;

{ A Text widget built from ANOTHER unit. `Text` is also the RTL's file record,
  and an unqualified lookup outside this unit finds that one — so a sibling
  PASCAL unit cannot write `Text.Create(...)` at all. Inside this unit the name
  resolves to the class, so the construction lives here. (The unit this was
  written for, lib/pcl/tkhtmlview, is now NilPy and reaches `tk.Text` directly —
  qualified lookup was fixed under
  [[bug-nilpy-text-class-name-binds-the-rtl-file-record]]. The pair stays for
  the next Pascal caller, which still has the problem.)
  See [[decide-class-namespace-scoping]] / [[bug-pascal-uses-is-transitive]]:
  this is a workaround for the flat namespace, and it goes away when that does. }
function NewText(master: Widget; const wrap: AnsiString = '';
                 width: Integer = -1; height: Integer = -1;
                 const background: AnsiString = ''): Text;

{ The older function spelling, kept for the example and any caller that used it. }
function Tk_: Widget;
procedure mainloop;

{ ---- tkinter.messagebox / tkinter.filedialog / tkinter.simpledialog ----

  Python writes `from tkinter import messagebox` and then
  `messagebox.showwarning(title, text)`. NilPy resolves the qualified member in
  the unit the `from` named, so these live in `tkinter` itself under their
  Python names rather than in submodule units of their own.

  All of them are the real Tcl dialogs (`tk_messageBox`, `tk_getOpenFile`,
  `tk_getSaveFile`), not stubs — the same commands CPython's tkinter sends. }
procedure showinfo(const title, message: AnsiString);
procedure showwarning(const title, message: AnsiString);
procedure showerror(const title, message: AnsiString);
function askyesno(const title, message: AnsiString): Boolean;
function askokcancel(const title, message: AnsiString): Boolean;
{ `askyesnocancel` answers three ways, so it returns a VARIANT: True, False or
  None — exactly what CPython returns, and what a caller testing `is None`
  needs. }
function askyesnocancel(const title, message: AnsiString): Variant;

{ filedialog. `filetypes` is a Python list of (label, pattern) pairs; the
  Variant form takes that list as written. An empty result means the user
  cancelled, which is CPython's '' too. }
function askopenfilename(const title: AnsiString = '';
                         const filetypes: Variant = 0;
                         const initialdir: AnsiString = '';
                         const initialfile: AnsiString = '';
                         const defaultextension: AnsiString = ''): AnsiString;
function asksaveasfilename(const title: AnsiString = '';
                           const filetypes: Variant = 0;
                           const initialdir: AnsiString = '';
                           const initialfile: AnsiString = '';
                           const defaultextension: AnsiString = ''): AnsiString;
function askdirectory(const title: AnsiString = '';
                      const initialdir: AnsiString = ''): AnsiString;

{ tkinter.simpledialog: one entry in a modal window; None when cancelled. A
  number is asked for again until it is one. }
function askstring(const title, prompt: AnsiString; const initialvalue: Variant = 0;
                   const show: AnsiString = ''; parent: Widget = nil): Variant;
function askinteger(const title, prompt: AnsiString; const initialvalue: Variant = 0;
                    parent: Widget = nil): Variant;
function askfloat(const title, prompt: AnsiString; const initialvalue: Variant = 0;
                  parent: Widget = nil): Variant;

function getint(const s: Variant): Int64;
function getdouble(const s: Variant): Double;
function getboolean(const s: Variant): Boolean;

const
  TkVersion = 8.6;
  TclVersion = 8.6;

implementation

var
  gTkWidgetSeq: Integer;
  gTkNames: TPyDict = nil;      { how many of a name a master has had }
  gTkNextName: AnsiString;      { the next widget's own name, when it is given }
  gTkVarSeq: Integer;
  gTkStarted: Boolean;

{ tk's TkEval, with a Tcl error raised as TclError. It came back as the RESULT:
  an `except tk.TclError` never ran, and the message was taken for a value. }
function TkEval(const cmd: AnsiString): AnsiString;
begin
  Result := TkEvalRaw(cmd);
  if TkEvalFailed then raise TclError.Create(Result);
end;

function TkiIntStr(n: Integer): AnsiString; forward;
function TkiNumStr(d: Double): AnsiString; forward;
procedure TkiKeep(w: Widget); forward;
procedure TkiForget(const path: AnsiString); forward;
function TkiWidget(const path: AnsiString): Widget; forward;
function TkiWidgets(const paths: AnsiString): TPyList; forward;
function TkiOptNum(const name: AnsiString; d: Double): AnsiString; forward;
function TkiStrInt(const s: AnsiString): Integer; forward;
function TkiOptFont(const f: Variant): AnsiString; forward;

function TkiNextVar: AnsiString; forward;
function TkiMakeVar(const master, value, name: Variant; const first, given: AnsiString): AnsiString; forward;
{ `v.trace_add("write", f)`: f gets the variable's name, the index and the
  operation. The answer is the command's name, for trace_remove. The old
  one-letter modes work too. }
function TkiTrace(const vname: AnsiString; const mode, callback: Variant): AnsiString; forward;
function TkiVarName(const v: Variant): AnsiString; forward;
function TkiArg(const v: Variant): AnsiString; forward;
function TkiPack(const i1, i2, i3, i4, i5, i6, i7, i8: Variant): TPyList; forward;
function TkiStrList(const cmd: AnsiString): TPyList; forward;
function TkiOptPadding(const p: Variant): AnsiString; forward;
function TkiOptScrollCmd(const name: AnsiString; const v: Variant;
                         const subcmd: AnsiString): AnsiString; forward;

function TkiNextPath(w: TObject; master: Widget): AnsiString;
{ .!frame.!label2: the class in lower case, counted in each master }
var base, k, n: AnsiString; c: Integer;
begin
  gTkWidgetSeq := gTkWidgetSeq + 1;
  if master = nil then base := '' else base := master.path;
  { the root window's path IS '.', so a child of it must not become '..!label' }
  if base = '.' then base := '';
  k := 'toplevel';
  if w <> nil then k := pystr_lower(w.ClassName);
  k := base + '.!' + k;
  if gTkNextName <> '' then
  begin
    Result := base + '.' + gTkNextName;
    gTkNextName := '';
    Exit;
  end;
  if gTkNames = nil then gTkNames := TPyDict.Create;
  c := 1;
  if gTkNames.indexof(k) >= 0 then c := pyvar_to_int(gTkNames.get(k)) + 1;
  gTkNames.setitem(k, c);
  n := '';
  if c > 1 then n := TkiIntStr(c);
  Result := k + n;
end;

function TkiIntStr(n: Integer): AnsiString;
var neg: Boolean; r: AnsiString; v: Integer;
begin
  if n = 0 then
  begin
    TkiIntStr := '0';
    exit;
  end;
  neg := n < 0;
  if neg then v := -n else v := n;
  r := '';
  while v > 0 do
  begin
    r := Chr(Ord('0') + (v mod 10)) + r;
    v := v div 10;
  end;
  if neg then r := '-' + r;
  TkiIntStr := r;
end;

{ Canvas coordinates and line widths are REAL in Python — reportlab points
  scaled by a zoom factor land on x.5 constantly, and rounding them to whole
  pixels made the on-screen preview drift from the PDF. Tcl takes a decimal
  string happily, so two decimals are printed by hand rather than pulling
  sysutils into this unit. }
function TkiNumStr(d: Double): AnsiString;
var whole: Integer; frac: Integer; neg: Boolean; v: Double;
begin
  neg := d < 0;
  if neg then v := -d else v := d;
  whole := Trunc(v);
  frac := Trunc((v - whole) * 100 + 0.5);
  if frac >= 100 then
  begin
    Inc(whole);
    frac := frac - 100;
  end;
  TkiNumStr := TkiIntStr(whole);
  if frac > 0 then
  begin
    if frac < 10 then TkiNumStr := TkiNumStr + '.0' + TkiIntStr(frac)
    else
    begin
      while (frac mod 10) = 0 do frac := frac div 10;
      TkiNumStr := TkiNumStr + '.' + TkiIntStr(frac);
    end;
  end;
  if neg then TkiNumStr := '-' + TkiNumStr;
end;

{ Sentinel for an omitted numeric option is a NEGATIVE value: Tk's -width is
  never negative, and 0 is meaningful (a hairline / hidden outline). }
function TkiOptNum(const name: AnsiString; d: Double): AnsiString;
begin
  if d < 0 then TkiOptNum := ''
  else TkiOptNum := ' -' + name + ' ' + TkiNumStr(d);
end;

procedure TkiEnsureCbCommand; forward;

procedure TkiEnsureStarted;
begin
  if not gTkStarted then
  begin
    { CPython's tk.Tk() raises TclError when Tk cannot start (no display), and
      an application's console fallback is an `except tk.TclError` around it.
      Not started, so a later Tk() tries again, as CPython's does. }
    if not TkInit then
      raise TclError.Create(TkInitError);
    gTkStarted := True;
    { the callback command must exist from the moment the interpreter does: a
      binding created later names `pxxcb`, and any event that reaches Tcl before
      the command is defined raises "invalid command name" in the background }
    TkiEnsureCbCommand;
  end;
end;

{ Append ` -name value` only when the caller supplied the option. The sentinel
  for "not given" is '' for strings and -1 for the integer options Tk defaults
  itself. }
{ The long option name wins when both spellings are given (`background=` and
  `bg=` are one Tk option). }
function TkiEither(const long, short: AnsiString): AnsiString;
begin
  if long <> '' then Result := long else Result := short;
end;

function TkiOptStr(const name, value: AnsiString): AnsiString;
{ A MULTI-WORD value must be braced: Tcl splits on spaces, so
  `-scrollregion 0 0 500 1026` reached Tk as the option value `0` plus three
  stray arguments — the canvas kept a one-element scrollregion and nothing
  said so. Values without a space are left bare, which keeps every existing
  command string byte-identical. }
begin
  if value = '' then begin TkiOptStr := ''; Exit; end;
  TkiOptStr := ' -' + name + ' ' + TkQuote(value);
end;

{ -text, where '' is a value: `label.configure(text="")` clears it. #1 is the
  default, for not given. }
function TkiOptText(const text: AnsiString): AnsiString;
begin
  if text = #1 then Result := '' else Result := ' -text ' + TkQuote(text);
end;

function TkiOptInt(const name: AnsiString; value: Integer): AnsiString;
begin
  if value < 0 then TkiOptInt := ''
  else TkiOptInt := ' -' + name + ' ' + TkiIntStr(value);
end;

{ A SCROLL-WIRING option: `-yscrollcommand`, `-xscrollcommand`, and a
  scrollbar's `-command`. Python hands each of them a BOUND METHOD of the other
  widget (`self.scrollbar.set`, `self.canvas.yview`), and CPython's tkinter does
  not call back into Python for these at all — it wires Tcl straight to the
  other widget's own subcommand, which is why scrolling stays smooth. Same here:
  the receiver gives the widget PATH and the option decides the subcommand, so
  Tk drives both ends itself.

  The receiver's METHOD NAME is not recoverable from a bound-method value, and
  the option name determines it anyway — a scrollbar's command is the scrolled
  widget's yview/xview, a widget's yscrollcommand is the scrollbar's set. A
  callable that is NOT a widget method (a plain def, a lambda) needs the
  callback registry to receive Tcl's own arguments, which the dispatcher cannot
  do yet: it is refused loudly rather than wired to something wrong
  (feature-lib-tkinter-callable-options-with-args). A STRING still passes
  through verbatim, which is the raw Tcl form this unit has always taken. }
function TkiRegisterRawCallback(const cb: Variant): Integer; forward;
procedure TkiReportCallbackError(e: BaseException); forward;
function TkiOptOf(const name: AnsiString; const v: Variant): AnsiString; forward;
function TkiGiven(const v: Variant): Boolean; forward;
function TkiWord(const v: Variant): AnsiString; forward;

function TkiIsCallable(const v: Variant): Boolean;
{ The same four-way test pycall_value makes, as a QUESTION rather than a call:
  a bound method and a plain def both arrive as a {code, receiver} pair (the def
  with a nil receiver), and a lambda's closure and a lifted bound-fn are pyeval
  objects. Asked here so an option can tell "callable" from "a number someone
  passed by mistake" before wiring it to Tk. }
var p: Pointer;
begin
  TkiIsCallable := False;
  if pycallback_is(v) then begin TkiIsCallable := True; Exit; end;
  p := Pointer(NativeInt(PPyVarRec(@v)^.Payload));
  if p = nil then Exit;
  case pyvartag(v) of
    8: TkiIsCallable := True;               { {code, receiver} pair }
    { 7 is the raw pointer box; 9 (VT_PYCLOSURE) and 10 (VT_BOUNDFN) are the
      OWNING box pyvar_of_callable stamps -- what a lambda or bound-fn bound to
      a name carries, and, since a lambda passed straight as an argument is
      boxed the same way so it is released, what every such argument carries.
      Accepting only 7 refused `f = obj.cb; configure(yscrollcommand=f)`. }
    7, 9, 10: TkiIsCallable := pyclosure_is(p) or pyboundfn_is(p);
    { A plain compiled def arrives as tag 2 — its code ADDRESS boxed as an
      integer, which is exactly what pycall_value falls through to ("the value
      IS its code address"). MEASURED, not assumed: pylib's comment says a def
      reaches pycallback_is as a pair with a nil receiver, and in this position
      it does not — tag 2, pycallback_is False.

      Which means a def and a plain integer are the SAME representation here, so
      `yscrollcommand=5` cannot be told apart from a callable and would jump to
      address 5. The façade cannot diagnose that; only the representation can
      fix it, and CPython raises TypeError precisely because it keeps the two
      distinct. Left as-is rather than papered over with a range check, which
      would reject valid low code addresses and still accept high integers.

      RESOLVED since VT_CALLABLE (12) landed: a callable in a variant slot is
      now stamped off its SOURCE IR NODE rather than its type kind, so a code
      address and an integer no longer wear one tag and `yscrollcommand=5` IS
      refused. Tag 2 stays accepted only because a callable BOXED IN A POSITION
      the stamping does not reach can still arrive as one; it is the residue,
      not the representation. }
    2: TkiIsCallable := True;
    { VT_CALLABLE — a plain compiled code address with a tag of its own. The
      façade never saw it before the tag existed, so a bound method of a NILPY
      class in a scroll option (`self.scrolled.configure(
      yscrollcommand=self.on_scroll)`) stopped being recognised the moment the
      pin carried the new tag in: it fell past every arm of TkiOptScrollCmd's
      case, TkiIsCallable answered False for a value that is a callable by
      construction, and configure() Halt(1)'d with "takes a callable or a Tcl
      script" on a program that worked one pin earlier.

      Kept as its own arm rather than folded into 2: they mean different things
      (12 is "the compiler proved this is code", 2 is "we could not tell"), and
      the day the residue closes, 2 goes and this stays. }
    12: TkiIsCallable := True;
  end;
end;

function TkiOptRawCallback(const name: AnsiString; const v: Variant): AnsiString;
{ Wire an option to a RAW slot: Tk appends its own arguments to the command
  prefix, so the script is just `pxxcb <idx>` with no % substitutions. }
var idx: Integer;
begin
  idx := TkiRegisterRawCallback(v);
  if idx < 0 then
  begin
    WriteLn('tkinter: -', name, ': the callback registry is full');
    Halt(1);
  end;
  TkiOptRawCallback := ' -' + name + ' {pxxcb ' + TkiIntStr(idx) + '}';
end;

function TkiOptScrollCmd(const name: AnsiString; const v: Variant;
                         const subcmd: AnsiString): AnsiString;
var o: TObject;
begin
  Result := '';
  case pyvartag(v) of
    0: Exit;                                  { omitted }
    6: begin                                  { a raw Tcl script }
         if pystr_of(v) = '' then Exit;
         Result := ' -' + name + ' {' + pystr_of(v) + '}';
       end;
    8: begin                                  { a bound method: {code, receiver} }
         o := TObject(pybound_recv(v));
         { A WIDGET method stays wired Tcl-to-Tcl. That is not an optimisation,
           it is what CPython's tkinter does: `yscrollcommand=sb.set` never
           calls back into Python, it hands Tk the other widget's subcommand.
           Keeping that path means the common case has no Python in the loop. }
         if (o <> nil) and (o is Widget) then
           Result := ' -' + name + ' {' + Widget(o).path + ' ' + subcmd + '}'
         else
           Result := TkiOptRawCallback(name, v);
       end;
  else
    { Any other callable — a plain def, a lambda, a closure, a bound method of a
      non-widget object — now goes through the raw dispatcher and receives Tk's
      own arguments. This used to Halt(1). }
    if TkiIsCallable(v) then
      Result := TkiOptRawCallback(name, v)
    else
    begin
      WriteLn('tkinter: -', name, ' takes a callable or a Tcl script');
      Halt(1);
    end;
  end;
end;

{ A canvas ITEM SPEC: the integer id create_* handed back, or a TAG name —
  `canvas.bbox("all")`, `canvas.itemconfigure("chords", state="hidden")`. Tk
  takes either in the same position, so the façade must too. }
function TkiItemSpec(const item: Variant): AnsiString;
begin
  if (pyvartag(item) = 5) or (pyvartag(item) = 6) then Result := TkQuote(pystr_of(item))
  else Result := TkiIntStr(Integer(pyvar_to_int(item)));
end;

{ the options no parameter names, as Tk's own words: `activebackground="red"`.
  None is not given, as in tkinter; `class_` is Tk's -class. }
function TkiKw(kw: TPyDict): AnsiString; forward;

{ one option of a widget: a scrollbar's command is the scrolled widget's view }
function TkiWOpt(w: Widget; const name: AnsiString; const v: Variant): AnsiString;
begin
  if (name = 'command') and (w <> nil) and (w is Scrollbar) then
  begin
    if Scrollbar(w).fOrient = 'horizontal' then Result := TkiOptScrollCmd(name, v, 'xview')
    else Result := TkiOptScrollCmd(name, v, 'yview');
  end
  else Result := TkiOptOf(name, v);
end;

{ the options of `configure({"text": "x"}, bg="red")` }
function TkiWOpts(w: Widget; const cnf: Variant; kw: TPyDict): AnsiString;
var d: TPyDict; ks: TPyList; i, pass: Integer; k: AnsiString; v: Variant;
begin
  Result := '';
  for pass := 1 to 2 do
  begin
    d := nil;
    if pass = 2 then d := kw
    else if (pyvartag(cnf) = 7) and (TObject(pyvarobj(cnf)) is TPyDict) then d := TPyDict(pyvarobj(cnf));
    if (d = nil) or (d.count = 0) then Continue;
    ks := d.keylist;
    for i := 0 to ks.count - 1 do
    begin
      k := pystr_of(ks.at(i));
      v := d.fetch(ks.at(i));
      if pyvartag(v) = 0 then Continue;
      if (k <> '') and (k[Length(k)] = '_') then SetLength(k, Length(k) - 1);
      Result := Result + TkiWOpt(w, k, v);
    end;
    PXXObjRelease(Pointer(ks));
  end;
end;

function TkiKw(kw: TPyDict): AnsiString;
begin
  Result := TkiWOpts(nil, pynone, kw);
end;

function TkiKwHas(kw: TPyDict; const names: AnsiString): Boolean;
{ one of the names, each between spaces }
var ks: TPyList; i: Integer;
begin
  Result := False;
  if (kw = nil) or (kw.count = 0) then Exit;
  ks := kw.keylist;
  for i := 0 to ks.count - 1 do
    if Pos(' ' + pystr_of(ks.at(i)) + ' ', names) > 0 then Result := True;
  PXXObjRelease(Pointer(ks));
end;

{ tk.X and ttk.X are one class here: an option only the themed widget has asks
  for that one }
function TkiTtk(const cmd: AnsiString; kw: TPyDict): AnsiString;
begin
  if TkiKwHas(kw, ' style padding ') then Result := 'ttk::' + cmd else Result := cmd;
end;

{ ...and a button is the themed one until an option asks for the classic }
function TkiButtonCmd(kw: TPyDict): AnsiString;
begin
  if TkiKwHas(kw, ' bg background fg foreground font relief bd borderwidth padx pady height anchor justify ' +
                  'activebackground activeforeground disabledforeground highlightthickness highlightbackground ' +
                  'highlightcolor overrelief wraplength bitmap repeatdelay repeatinterval ') then
    Result := 'button '
  else Result := 'ttk::button ';
end;

{ ---- Widget -------------------------------------------------------------- }

constructor Widget.Create;
begin
  master := pynone;
  path := '';
  kind := '';
end;

procedure Widget.pack(const cnf: Variant; const pykw: TPyDict);
begin
  TkEval('pack configure ' + path + TkiWOpts(nil, cnf, pykw));
end;

function TkiOptPad(const name: AnsiString; const p: Variant): AnsiString;
{ A padding option: absent (None), a NUMBER, or a (left, right) PAIR — Tk spells
  the pair `-padx {8 6}`. The pair is what a tkinter application writes when the
  two sides differ, and it arrives here as a TPyList. }
var l: TPyList; i: Integer; body: AnsiString;
begin
  Result := '';
  case pyvartag(p) of
    0: Exit;                                   { None / omitted }
    7:
      begin
        l := TPyList(pyvarobj(p));
        if (l = nil) or (l.count = 0) then Exit;
        body := '';
        for i := 0 to l.count - 1 do
        begin
          if i > 0 then body := body + ' ';
          body := body + TkiIntStr(pyvar_to_int(l.at(i)));
        end;
        Result := ' -' + name + ' {' + body + '}';
      end;
  else
    Result := ' -' + name + ' ' + TkiIntStr(pyvar_to_int(p));
  end;
end;

procedure Widget.grid(const cnf: Variant; const pykw: TPyDict);
begin
  TkEval('grid configure ' + path + TkiWOpts(nil, cnf, pykw));
end;

procedure Widget.grid_columnconfigure(const index: Variant; const pykw: TPyDict);
begin
  TkEval('grid columnconfigure ' + path + ' ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Widget.grid_rowconfigure(const index: Variant; const pykw: TPyDict);
begin
  TkEval('grid rowconfigure ' + path + ' ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Widget.columnconfigure(const index: Variant; const pykw: TPyDict);
begin
  TkEval('grid columnconfigure ' + path + ' ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Widget.rowconfigure(const index: Variant; const pykw: TPyDict);
begin
  TkEval('grid rowconfigure ' + path + ' ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Widget.config(const cnf: Variant; const pykw: TPyDict);
begin
  configure(cnf, pykw);
end;

procedure Widget.protocol(const name: AnsiString; const callback: Variant);
var idx: Integer;
begin
  idx := TkiRegisterCallback(callback);
  if idx >= 0 then
    TkEval('wm protocol ' + path + ' ' + name + ' {pxxcb ' + TkiIntStr(idx) + '}');
end;

procedure Widget.configure_raw(const opts: AnsiString);
begin
  TkEval(path + ' configure ' + opts);
end;

procedure Widget.configure(const cnf: Variant; const pykw: TPyDict);
var o: AnsiString;
begin
  o := TkiWOpts(Self, cnf, pykw);
  if o <> '' then TkEval(path + ' configure' + o);
end;

function Widget.cget(const option: Variant): Variant;
begin
  Result := opts[pystr_of(option)];
end;

{ ===== callbacks =====

  One Tcl command, `pxxcb`, dispatches every Python callable the application
  registered. The script Tk evaluates carries the registry index and the %
  substitutions the binding asked for:  `{pxxcb 3 %x %y %D %b %w %h %K %W}`.
  A `-command` option has no event, so it registers `{pxxcb 3}` and the handler
  is called with no argument. }
const
  TKI_MAX_CALLBACKS = 4096;

type
  TTkiFn0 = function: Int64;
  TTkiFn1 = function(const a0: Variant): Int64;

var
  gTkCb: array[0..TKI_MAX_CALLBACKS - 1] of Variant;
  { A ONE-SHOT slot (an `after` timer) is handed back when it fires or is
    cancelled. Without that a 300ms re-arming timer walked the registry to its
    end in minutes and every later binding silently failed to register. }
  gTkCbOnce: array[0..TKI_MAX_CALLBACKS - 1] of Boolean;
  { the Tcl `after` id a one-shot slot is armed under, so after_cancel can find
    the slot again; '' when the slot is not a timer }
  gTkCbAfterId: array[0..TKI_MAX_CALLBACKS - 1] of AnsiString;
  { RAW slot: Tk calls this option with arguments of its OWN, and the handler
    wants them as they came rather than as an Event. `-yscrollcommand` is called
    with `first last`, a scrollbar's `-command` with `moveto <frac>` or
    `scroll <n> units|pages`, `-validatecommand` and a variable trace with their
    own sets. They arrive as strings, which is what Tcl has — a handler wanting
    numbers converts, exactly as under CPython's tkinter. }
  gTkCbRaw: array[0..TKI_MAX_CALLBACKS - 1] of Boolean;
  gTkListDepth: Integer = 0;
  gTkW: TPyDict;       { path -> the widget, while it exists: tkinter's `children` hold them too }
  gTkCbArgs: array[0..TKI_MAX_CALLBACKS - 1] of Variant;   { after(ms, f, *args): the list }
  { the widget a `bind` was made on, for event.widget: Tk's %W names a PATH and
    the application expects the object (`e.widget.configure(bg=...)`). None
    for a binding that is not one widget's (bind_all, a -command). }
  gTkCbW: array[0..TKI_MAX_CALLBACKS - 1] of Variant;
  gTkCbFree: array[0..TKI_MAX_CALLBACKS - 1] of Integer;
  gTkCbFreeCount: Integer;
  gTkCbCount: Integer;
  gTkCbReady: Boolean;

procedure TkiCallValue(const cb: Variant; const arg: Variant; withArg: Boolean);
{ Every Python callable shape a façade meets: a BOUND METHOD (tag 8, {code,
  receiver}), a pyeval CLOSURE, a lifted bound-fn, and a plain compiled def
  (its code ADDRESS). The dispatch itself lives in pyeval as pycall_value —
  two of those four kinds are pyeval's own objects, and every library that
  takes a callable needs the same four-way test (atexit does too). }
begin
  pycall_value(cb, arg, withArg);
end;

function TkiCbArgInt(argc: Integer; argv: PPAnsiChar; i: Integer): Integer;
{ A % substitution Tk could not fill arrives as '??'. Report it as -1 rather
  than as a number the handler would believe. }
var s: AnsiString;
begin
  s := TkCmdArg(argc, argv, i);
  if (s = '') or (s = '??') then TkiCbArgInt := -1
  else TkiCbArgInt := TkiStrInt(s);
end;

procedure TkiReleaseCb(idx: Integer); forward;

function TkiCallRaw(const cb: Variant; argc: Integer; argv: PPAnsiChar): Variant;
{ Call a RAW slot with the arguments Tk appended, as strings. pyvar_callv0..3
  cover every callable shape; more arguments -- -validatecommand has eight
  substitutions -- go as a list. }
var a0, a1, a2: Variant; n, i: Integer; l, none1, none2: TPyList;
begin
  n := argc - 2;
  if n < 0 then n := 0;
  if n > 3 then
  begin
    l := TPyList.Create; none1 := TPyList.Create; none2 := TPyList.Create;
    for i := 0 to n - 1 do l.append(TkCmdArg(argc, argv, i + 2));
    Result := pyvar_callv_kw_star(cb, l, none1, none2);
    PXXObjRelease(Pointer(l)); PXXObjRelease(Pointer(none1)); PXXObjRelease(Pointer(none2));
    Exit;
  end;
  if n > 0 then a0 := TkCmdArg(argc, argv, 2);
  if n > 1 then a1 := TkCmdArg(argc, argv, 3);
  if n > 2 then a2 := TkCmdArg(argc, argv, 4);
  case n of
    0: Result := pyvar_callv0(cb);
    1: Result := pyvar_callv1(cb, a0);
    2: Result := pyvar_callv2(cb, a0, a1);
  else Result := pyvar_callv3(cb, a0, a1, a2);
  end;
end;

procedure TkiCbRun(interp: Pointer; argc: Integer; argv: PPAnsiChar);
var idx: Integer; ev: Event; evv, none: Variant; al, nk, nv: TPyList;
begin
  idx := TkiStrInt(TkCmdArg(argc, argv, 1));
  if (idx < 0) or (idx >= gTkCbCount) then Exit;
  if gTkCbRaw[idx] then
  begin
    { Tk appended its own arguments to the registered command prefix. Hand them
      over as they came instead of forcing them through Event, whose fields are
      the % substitutions of a BINDING and mean nothing here. }
    { and what it answers goes back: a -validatecommand asks yes or no }
    none := TkiCallRaw(gTkCb[idx], argc, argv);
    TkSetResult(interp, pystr_of(none));
    TkiReleaseCb(idx);
    Exit;
  end;
  if argc <= 2 then
  begin
    { a `-command` callback (or a fired `after` timer): no event argument.
      The slot is released AFTER the call — clearing it first drops the last
      reference to the callable that is about to run. }
    if pyvartag(gTkCbArgs[idx]) = 7 then
    begin
      al := TPyList(pyvarobj(gTkCbArgs[idx]));
      nk := TPyList.Create; nv := TPyList.Create;
      none := pyvar_callv_kw_star(gTkCb[idx], al, nk, nv);
      PXXObjRelease(Pointer(nk)); PXXObjRelease(Pointer(nv));
    end
    else none := pyvar_callv0(gTkCb[idx]);
    TkiReleaseCb(idx);
    Exit;
  end;
  ev := Event.Create;
  ev.x := TkiCbArgInt(argc, argv, 2);
  ev.y := TkiCbArgInt(argc, argv, 3);
  ev.delta := TkiCbArgInt(argc, argv, 4);
  ev.num := TkiCbArgInt(argc, argv, 5);
  ev.width := TkiCbArgInt(argc, argv, 6);
  ev.height := TkiCbArgInt(argc, argv, 7);
  ev.keysym := TkCmdArg(argc, argv, 8);
  ev.widget := gTkCbW[idx];
  ev.x_root := TkiCbArgInt(argc, argv, 10);
  ev.y_root := TkiCbArgInt(argc, argv, 11);
  ev.state := TkiCbArgInt(argc, argv, 12);
  ev.char_ := TkCmdArg(argc, argv, 13);
  if ev.char_ = '??' then ev.char_ := '';
  ev.keycode := TkiCbArgInt(argc, argv, 14);
  PPyVarRec(@evv)^.VType := 7;              { VT_OBJECT }
  PPyVarRec(@evv)^.Payload := Int64(NativeInt(Pointer(ev)));
  { evv owns Create's reference and its finalization releases it; a retain
    here leaked the Event and its strings on every event. }
  TkiCallValue(gTkCb[idx], evv, True);
  TkiReleaseCb(idx);
end;

function TkiCbDispatch(clientData: Pointer; interp: Pointer;
                       argc: Integer; argv: PPAnsiChar): Integer; cdecl;
{ An exception in a callback is reported and the event loop goes on, as in
  CPython: one failing click must not end the program. SystemExit does. }
var n: Integer;
begin
  TkiCbDispatch := 0;                       { TCL_OK }
  try
    TkiCbRun(interp, argc, argv);
  except
    on x: SystemExit do raise;
    on e: BaseException do
    begin
      TkiReportCallbackError(e);
    end;
  end;
end;

procedure TkiEnsureCbCommand;
begin
  if gTkCbReady then Exit;
  TkRegisterCommand('pxxcb', @TkiCbDispatch);
  gTkCbReady := True;
  { CPython's tkinter reports a callback error by printing the traceback to
    stderr; Tk's default handler pops a modal dialog instead, which in a
    compiled app is both wrong and unreadable. Match CPython. }
  TkEval('proc bgerror {m} { puts stderr "Exception in Tk callback: $m"; ' +
         'puts stderr $::errorInfo }');
end;

function TkiRegisterCallbackEx(const cb: Variant; once: Boolean): Integer;
{ Store the callable and return its index. A PERMANENT slot holds the value for
  the process's lifetime — a widget's binding outlives every local that built
  it. A ONE-SHOT slot (an `after` timer) returns to the free list once it has
  fired or been cancelled.
  TkiEnsureStarted first: registering `pxxcb` needs a live interpreter, and
  TkRegisterCommand is a silent no-op without one — which would leave every
  binding pointing at a command Tcl does not have. }
begin
  TkiEnsureStarted;
  if gTkCbFreeCount > 0 then
  begin
    gTkCbFreeCount := gTkCbFreeCount - 1;
    TkiRegisterCallbackEx := gTkCbFree[gTkCbFreeCount];
  end
  else
  begin
    if gTkCbCount >= TKI_MAX_CALLBACKS then
    begin
      TkiRegisterCallbackEx := -1;
      Exit;
    end;
    TkiRegisterCallbackEx := gTkCbCount;
    gTkCbCount := gTkCbCount + 1;
  end;
  gTkCb[TkiRegisterCallbackEx] := cb;
  gTkCbOnce[TkiRegisterCallbackEx] := once;
  gTkCbAfterId[TkiRegisterCallbackEx] := '';
  gTkCbRaw[TkiRegisterCallbackEx] := False;
  gTkCbArgs[TkiRegisterCallbackEx] := pynone;
  gTkCbW[TkiRegisterCallbackEx] := pynone;
end;

function TkiRegisterCallback(const cb: Variant): Integer;
begin
  TkiRegisterCallback := TkiRegisterCallbackEx(cb, False);
end;

function TkiRegisterRawCallback(const cb: Variant): Integer;
{ A permanent slot whose handler receives Tcl's own arguments. Separate from
  TkiRegisterCallback because the difference is in how the slot is DISPATCHED,
  not in how it is stored — see gTkCbRaw. }
begin
  TkiRegisterRawCallback := TkiRegisterCallbackEx(cb, False);
  if TkiRegisterRawCallback >= 0 then
    gTkCbRaw[TkiRegisterRawCallback] := True;
end;

procedure TkiReleaseCb(idx: Integer);
{ Hand a one-shot slot back. Permanent slots are left alone. }
begin
  if (idx < 0) or (idx >= gTkCbCount) then Exit;
  if not gTkCbOnce[idx] then Exit;
  gTkCbOnce[idx] := False;
  gTkCbArgs[idx] := pynone;
  gTkCbAfterId[idx] := '';
  gTkCb[idx] := pynone;
  gTkCbW[idx] := pynone;
  if gTkCbFreeCount < TKI_MAX_CALLBACKS then
  begin
    gTkCbFree[gTkCbFreeCount] := idx;
    gTkCbFreeCount := gTkCbFreeCount + 1;
  end;
end;

{ The script Tk runs for a BOUND event: index plus the substitutions the event
  object exposes. }
function TkiCbScript(idx: Integer): AnsiString;
begin
  TkiCbScript := 'pxxcb ' + TkiIntStr(idx) +
                 ' %x %y %D %b %w %h %K %W %X %Y %s %A %k';
end;

procedure Widget.mainloop;
begin
  TkiEnsureStarted;
  TkMainLoop;
end;

procedure Widget.quit;
{ leaves the loop and keeps the windows: `root.quit()` is usually followed by
  the program's own destroy() }
begin
  TkQuitLoop;
end;

{ ---- timers -------------------------------------------------------------

  Tk's `after` queue. The slot is one-shot, and the Tcl id it was armed under is
  recorded so after_cancel can hand the slot back — an editor debounces its
  redraw by cancelling and re-arming on every keystroke. }

function Widget.after(ms: Integer; const callback: Variant): AnsiString;
var idx: Integer;
begin
  after := '';
  if pyvartag(callback) = 0 then Exit;
  idx := TkiRegisterCallbackEx(callback, True);
  if idx < 0 then Exit;
  after := TkEval('after ' + TkiIntStr(ms) + ' {pxxcb ' + TkiIntStr(idx) + '}');
  gTkCbAfterId[idx] := after;
end;

function Widget.after(ms: Integer; const callback: Variant; args: TPyList): AnsiString;
var idx: Integer; l: Variant;
begin
  after := '';
  if pyvartag(callback) = 0 then Exit;
  idx := TkiRegisterCallbackEx(callback, True);
  if idx < 0 then Exit;
  if args.count > 0 then begin l := args; gTkCbArgs[idx] := l; end;
  after := TkEval('after ' + TkiIntStr(ms) + ' {pxxcb ' + TkiIntStr(idx) + '}');
  gTkCbAfterId[idx] := after;
end;

procedure Widget.after(ms: Integer);
begin
  TkEval('after ' + TkiIntStr(ms));
end;

function Widget.after_idle(const callback: Variant; args: TPyList): AnsiString;
var idx: Integer; l: Variant;
begin
  after_idle := '';
  if pyvartag(callback) = 0 then Exit;
  idx := TkiRegisterCallbackEx(callback, True);
  if idx < 0 then Exit;
  if args.count > 0 then begin l := args; gTkCbArgs[idx] := l; end;
  after_idle := TkEval('after idle {pxxcb ' + TkiIntStr(idx) + '}');
  gTkCbAfterId[idx] := after_idle;
end;

function Widget.register(const func: Variant): AnsiString;
var idx: Integer;
begin
  idx := TkiRegisterRawCallback(func);
  register := 'pxxcb_' + TkiIntStr(idx);
  TkEval('interp alias {} pxxcb_' + TkiIntStr(idx) + ' {} pxxcb ' + TkiIntStr(idx));
end;

function Widget.after_idle(const callback: Variant): AnsiString;
var idx: Integer;
begin
  after_idle := '';
  if pyvartag(callback) = 0 then Exit;
  idx := TkiRegisterCallbackEx(callback, True);
  if idx < 0 then Exit;
  after_idle := TkEval('after idle {pxxcb ' + TkiIntStr(idx) + '}');
  gTkCbAfterId[idx] := after_idle;
end;

procedure Widget.after_cancel(const id: Variant);
var s: AnsiString; i: Integer;
begin
  if pyvartag(id) = 0 then Exit;
  s := pystr_of(id);
  if s = '' then Exit;
  TkEval('after cancel ' + s);
  for i := 0 to gTkCbCount - 1 do
    if gTkCbAfterId[i] = s then
    begin
      TkiReleaseCb(i);
      Exit;
    end;
end;

{ ---- stacking, icon state, selection ------------------------------------- }

procedure Widget.lift;
begin
  TkEval('raise ' + path);
end;

procedure Widget.lower;
begin
  TkEval('lower ' + path);
end;

procedure Widget.deiconify;
begin
  TkEval('wm deiconify ' + path);
end;

procedure Widget.withdraw;
begin
  TkEval('wm withdraw ' + path);
end;

function Widget.state(const newstate: Variant): Variant;
{ a window's is the window manager's; a ttk widget has a set of flags }
var ask: Boolean;
begin
  ask := (pyvartag(newstate) in [5, 6]) and (pystr_of(newstate) = #1);
  if TkEval('winfo toplevel ' + path) = path then
    Result := TkEval('wm state ' + path + TkiArg1(newstate))
  else if ask then Result := TkiStrList(path + ' state')
  else if (pyvartag(newstate) = 7) and (TObject(pyvarobj(newstate)) is TPyList) then
    Result := TkiStrList(path + ' state {' + TkiWordsOf(TPyList(pyvarobj(newstate))) + '}')
  else Result := TkiStrList(path + ' state ' + TkQuote(pystr_of(newstate)));
end;

procedure Widget.iconify;
begin
  TkEval('wm iconify ' + path);
end;

function Widget.clipboard_get: AnsiString;
{ Tk raises when the selection is empty or holds a type we did not ask for;
  that is a TclError, as in Python. }
begin
  clipboard_get := TkEval('clipboard get');
end;

procedure Widget.clipboard_clear;
begin
  TkEval('clipboard clear -displayof ' + path);
end;

procedure Widget.clipboard_append(const text: AnsiString);
begin
  TkEval('clipboard append -displayof ' + path + ' -- ' + TkQuote(text));
end;

constructor Event.Create;
begin
  x := -1; y := -1; delta := -1; num := -1; width := -1; height := -1;
  keysym := ''; widget := pynone;
  x_root := -1; y_root := -1; state := -1; char_ := ''; keycode := -1;
end;

procedure Widget.bind(const sequence: AnsiString; const callback: Variant;
                      const add: AnsiString);
var idx: Integer; op: AnsiString;
begin
  idx := TkiRegisterCallback(callback);
  if idx < 0 then Exit;
  gTkCbW[idx] := Self;          { event.widget; the slot's Variant holds a reference }
  if add = '' then op := '' else op := '+';
  TkEval('bind ' + path + ' ' + sequence + ' {' + op + TkiCbScript(idx) + '}');
end;

procedure Widget.bind_all(const sequence: AnsiString; const callback: Variant;
                          const add: AnsiString);
var idx: Integer; op: AnsiString;
begin
  idx := TkiRegisterCallback(callback);
  if idx < 0 then Exit;
  if add = '' then op := '' else op := '+';
  TkEval('bind all ' + sequence + ' {' + op + TkiCbScript(idx) + '}');
end;

procedure Widget.unbind_all(const sequence: AnsiString);
begin
  TkiEnsureStarted;
  TkEval('bind all ' + sequence + ' {}');
end;

function Widget.winfo_toplevel: Widget;
var w: Widget;
begin
  w := TkiWidget(TkEval('winfo toplevel ' + path));
  winfo_toplevel := w;
end;

procedure Widget.title(const text: AnsiString);
begin
  TkEval('wm title ' + path + ' ' + TkQuote(text));
end;

procedure Widget.update;
begin
  TkEval('update');
end;

procedure Widget.update_idletasks;
begin
  TkEval('update idletasks');
end;

procedure Widget.bind(const sequence, script: AnsiString);
begin
  TkEval('bind ' + path + ' ' + sequence + ' {' + script + '}');
end;

function Widget.winfo_class: AnsiString;
begin
  winfo_class := TkEval('winfo class ' + path);
end;

function Widget.winfo_ismapped: Integer;
begin
  winfo_ismapped := TkiStrInt(TkEval('winfo ismapped ' + path));
end;

function Widget.winfo_width: Integer;
begin
  winfo_width := TkiStrInt(TkEval('winfo width ' + path));
end;

function Widget.winfo_height: Integer;
begin
  winfo_height := TkiStrInt(TkEval('winfo height ' + path));
end;

procedure Widget.focus_set;
begin
  TkEval('focus ' + path);
end;

procedure Widget.focus_force;
begin
  TkEval('focus -force ' + path);
end;

procedure Widget.focus;
begin
  focus_set;
end;

function Widget.focus_get: Widget;
var p: AnsiString;
begin
  Result := nil;
  p := TkEval('focus');
  if p <> '' then Result := TkiWidget(p);
end;

function Widget.winfo_children_paths: AnsiString;
begin
  winfo_children_paths := TkEval('winfo children ' + path);
end;

function Widget.GetChildren: TPyDict;
var kids: TPyList; i: Integer; d: TPyDict; k: AnsiString; v: Variant;
begin
  d := TPyDict.Create;
  kids := winfo_children;
  for i := 0 to kids.count - 1 do
  begin
    v := kids.at(i);
    k := pystr_of(v);
    d.store(k, v);
  end;
  GetChildren := d;
end;

function Widget.winfo_children: TPyList;
begin
  Result := TkiWidgets(TkEval('winfo children ' + path));
end;

procedure Widget.destroy_;
begin
  TkEval('destroy ' + path);
  TkiForget(path);
end;

function TkiStrInt(const s: AnsiString): Integer;
var i, r: Integer; neg: Boolean;
begin
  r := 0;
  neg := False;
  i := 1;
  while (i <= Length(s)) and ((s[i] = ' ') or (s[i] = #9)) do i := i + 1;
  if (i <= Length(s)) and (s[i] = '-') then
  begin
    neg := True;
    i := i + 1;
  end;
  while (i <= Length(s)) and (s[i] >= '0') and (s[i] <= '9') do
  begin
    r := r * 10 + (Ord(s[i]) - Ord('0'));
    i := i + 1;
  end;
  if neg then r := -r;
  TkiStrInt := r;
end;

{ ---- Frame --------------------------------------------------------------- }

constructor Frame.Create(master: Widget; highlightthickness: Integer;
                        const background: AnsiString; width: Integer;
                        height: Integer; const padding: Variant;
                        const style, bg, cursor: AnsiString;
                        const highlightbackground, highlightcolor: AnsiString;
                        borderwidth: Integer; const relief: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'frame';
  { `padding` is a ttk option and the classic `frame` rejects it, so a frame
    that asks for one IS a ttk::frame — which is what the application wrote
    (`ttk.Frame(root, padding=(8, 6))`). Without padding the classic widget is
    kept, so every frame that already worked is byte-identical. }
  { A STYLE is ttk-only too, and it is how a ttk frame gets a colour (ttk has
    no -background; CPython's ttk.Frame refuses one). }
  if (pyvartag(padding) <> 0) or (style <> '') then
    TkEval('ttk::frame ' + path + TkiOptPadding(padding) +
           TkiOptStr('style', style) +
           TkiOptInt('width', width) + TkiOptInt('height', height) +
           TkiOptStr('cursor', cursor) + TkiKw(pykw))
  else
    TkEval('frame ' + path + TkiOptInt('highlightthickness', highlightthickness) +
           TkiOptStr('background', TkiEither(background, bg)) + TkiOptInt('width', width) +
           TkiOptInt('height', height) + TkiOptStr('cursor', cursor) +
           TkiOptStr('highlightbackground', highlightbackground) +
           TkiOptStr('highlightcolor', highlightcolor) +
           TkiOptInt('borderwidth', borderwidth) + TkiOptStr('relief', relief) + TkiKw(pykw));
end;

{ ---- PhotoImage ---------------------------------------------------------- }




{ ---- PanedWindow (ttk) ---------------------------------------------------- }

constructor PanedWindow.Create(master: Widget; const orient: AnsiString;
                               width: Integer; height: Integer; const pykw: TPyDict);
{ tk.PanedWindow and ttk.PanedWindow are one class here: an option only the
  classic one has asks for that one }
var cmd: AnsiString;
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'panedwindow';
  if TkiKwHas(pykw, ' sashwidth sashrelief sashpad sashcursor showhandle handlesize handlepad opaqueresize bd borderwidth bg background relief ') then
    cmd := 'panedwindow ' else cmd := 'ttk::panedwindow ';
  TkEval(cmd + path + TkiOptStr('orient', orient) +
         TkiOptInt('width', width) + TkiOptInt('height', height) + TkiKw(pykw));
end;

procedure PanedWindow.add(child: Widget; weight: Integer; const pykw: TPyDict);
begin
  if child = nil then Exit;
  { the themed one has only weight: `minsize=` and the like need the classic }
  if (pykw <> nil) and (TkEval('winfo class ' + path) = 'Panedwindow') then
  begin
    TkEval(path + ' add ' + child.path + TkiKw(pykw));
    Exit;
  end;
  TkEval(path + ' add ' + child.path + TkiOptInt('weight', weight));
end;

{ ---- Menu ---------------------------------------------------------------- }

function PanedWindow.sashpos(index: Integer): Integer;
begin
  sashpos := TkiStrInt(TkEval(path + ' sashpos ' + TkiIntStr(index)));
end;

procedure PanedWindow.sashpos(index, newpos: Integer);
begin
  TkEval(path + ' sashpos ' + TkiIntStr(index) + ' ' + TkiIntStr(newpos));
end;

constructor Menu.Create(master: Widget; tearoff: Integer; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'menu';
  TkEval('menu ' + path + TkiOptInt('tearoff', tearoff) + TkiKw(pykw));
end;

procedure Menu.add_command(const pykw: TPyDict);
begin
  TkEval(path + ' add command' + TkiKw(pykw));
end;

procedure Menu.add_cascade(const pykw: TPyDict);
begin
  TkEval(path + ' add cascade' + TkiKw(pykw));
end;



procedure Menu.add_separator;
begin
  TkEval(path + ' add separator');
end;

procedure Menu.post(x, y: Integer);
begin
  TkEval(path + ' post ' + TkiIntStr(x) + ' ' + TkiIntStr(y));
end;

procedure Menu.entryconfigure(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' entryconfigure ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Menu.entryconfig(const index: Variant; const pykw: TPyDict);
begin
  entryconfigure(index, pykw);
end;

procedure Menu.invoke(const index: Variant);
begin
  TkEval(path + ' invoke ' + TkQuote(pystr_of(index)));
end;

procedure Menu.delete(const index1, index2: Variant);
begin
  TkEval(path + ' delete ' + TkQuote(pystr_of(index1)) + TkiArg(index2));
end;

procedure Menu.tk_popup(x, y: Integer);
begin
  TkEval('tk_popup ' + path + ' ' + TkiIntStr(x) + ' ' + TkiIntStr(y));
end;

{ ---- Text ---------------------------------------------------------------- }

constructor Text.Create(master: Widget; const wrap: AnsiString;
                        width: Integer; height: Integer;
                        const background, foreground, bg, fg: AnsiString;
                        const font: Variant; undo: Boolean;
                        const state: AnsiString; padx, pady,
                        borderwidth: Integer; const relief, cursor: AnsiString;
                        const yscrollcommand, xscrollcommand: Variant; const pykw: TPyDict);
var u: AnsiString;
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'text';
  if undo then u := ' -undo 1' else u := '';
  TkEval('text ' + path + TkiOptStr('wrap', wrap) + TkiOptInt('width', width) +
         TkiOptInt('height', height) + TkiOptStr('background', TkiEither(background, bg)) +
         TkiOptStr('foreground', TkiEither(foreground, fg)) + TkiOptFont(font) + u +
         TkiOptStr('state', state) + TkiOptInt('padx', padx) + TkiOptInt('pady', pady) +
         TkiOptInt('borderwidth', borderwidth) + TkiOptStr('relief', relief) +
         TkiOptStr('cursor', cursor) +
         TkiOptScrollCmd('yscrollcommand', yscrollcommand, 'set') +
         TkiOptScrollCmd('xscrollcommand', xscrollcommand, 'set') + TkiKw(pykw));
end;

procedure Text.insert(const index: AnsiString; const chars: AnsiString;
                      const tags: Variant);
var t: AnsiString;
begin
  t := TkiOptTags(tags);                    { ` -tags <list>` }
  if t <> '' then t := Copy(t, 7, Length(t) - 6);
  TkEval(path + ' insert ' + TkQuote(index) + ' ' + TkQuote(chars) + t);
end;

procedure Text.delete(const first: AnsiString; const last: AnsiString);
begin
  if last = '' then TkEval(path + ' delete ' + TkQuote(first))
  else TkEval(path + ' delete ' + TkQuote(first) + ' ' + TkQuote(last));
end;

function Text.get(const first: AnsiString; const last: AnsiString): AnsiString;
begin
  if last = '' then get := TkEval(path + ' get ' + TkQuote(first))
  else get := TkEval(path + ' get ' + TkQuote(first) + ' ' + TkQuote(last));
end;

procedure Text.tag_add(const tagName, first, last: AnsiString);
begin
  TkEval(path + ' tag add ' + TkQuote(tagName) + ' ' + TkQuote(first) + ' ' + TkQuote(last));
end;

procedure Text.tag_configure(const tagName: AnsiString; const pykw: TPyDict);
begin
  TkEval(path + ' tag configure ' + TkQuote(tagName) + TkiKw(pykw));
end;

function Text.index(const idx: Variant): Variant;
begin
  Result := TkEval(path + ' index ' + TkQuote(pystr_of(idx)));
end;

procedure Text.see(const idx: AnsiString);
begin
  TkEval(path + ' see ' + TkQuote(idx));
end;

procedure Text.mark_set(const markName, idx: AnsiString);
begin
  TkEval(path + ' mark set ' + TkQuote(markName) + ' ' + TkQuote(idx));
end;

procedure Widget.event_generate(const sequence: AnsiString; x, y: Integer;
                                const when: AnsiString);
var o: AnsiString;
begin
  o := '';
  if x <> -1 then o := o + ' -x ' + TkiIntStr(x);
  if y <> -1 then o := o + ' -y ' + TkiIntStr(y);
  o := o + TkiOptStr('when', when);
  TkEval('event generate ' + path + ' ' + sequence + o);
end;

procedure Text.yview(const args: AnsiString);
begin
  TkEval(path + ' yview ' + args);
end;

procedure Text.yview_scroll(n: Integer; const what: AnsiString);
begin
  TkEval(path + ' yview scroll ' + TkiIntStr(n) + ' ' + what);
end;

procedure Text.xview(const args: AnsiString);
begin
  TkEval(path + ' xview ' + args);
end;

{ ---- Canvas -------------------------------------------------------------- }

constructor Canvas.Create(master: Widget; highlightthickness: Integer;
                         const background: AnsiString; width: Integer;
                         height: Integer;
                         const yscrollcommand, xscrollcommand: Variant;
                         const scrollregion, cursor: AnsiString;
                         borderwidth: Integer; const bg: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'canvas';
  TkEval('canvas ' + path + TkiOptInt('highlightthickness', highlightthickness) +
         TkiOptStr('background', TkiEither(background, bg)) + TkiOptInt('width', width) +
         TkiOptInt('height', height) +
         TkiOptScrollCmd('yscrollcommand', yscrollcommand, 'set') +
         TkiOptScrollCmd('xscrollcommand', xscrollcommand, 'set') +
         TkiOptStr('scrollregion', scrollregion) +
         TkiOptStr('cursor', cursor) +
         TkiOptInt('borderwidth', borderwidth) + TkiKw(pykw));
end;

function Canvas.create_window(x, y: Integer; const window: AnsiString;
                              const anchor: AnsiString): Integer;
begin
  create_window := TkiStrInt(TkEval(path + ' create window ' + TkiIntStr(x) +
                   ' ' + TkiIntStr(y) + TkiOptStr('window', window) +
                   TkiOptStr('anchor', anchor)));
end;

function Canvas.create_window(const pos: Variant; window: Widget;
                              const anchor: AnsiString): Integer;
{ `pos` is a 2-sequence (Python tuple or list — both are a TPyList here). }
var px, py: Integer;
begin
  px := pyvar_to_int(pyvar_getitem(pos, 0));
  py := pyvar_to_int(pyvar_getitem(pos, 1));
  create_window := create_window(px, py, window, anchor);
end;

function Canvas.create_window(x, y: Integer; window: Widget;
                              const anchor: AnsiString): Integer;
begin
  if window = nil then
    create_window := create_window(x, y, '', anchor)
  else
    create_window := create_window(x, y, window.path, anchor);
end;

function TkiCoordWords(const v: Variant): AnsiString;
{ One coordinate value as Tcl words: a number, or a sequence of numbers and/or
  (x, y) pairs, flattened -- the three shapes Python's canvas takes. }
var l: TPyList; i: Integer; w: AnsiString;
begin
  Result := '';
  if pyvartag(v) = 7 then
  begin
    l := TPyList(pyvarobj(v));
    if l = nil then Exit;
    for i := 0 to l.count - 1 do
    begin
      w := TkiCoordWords(l.at(i));
      if w = '' then Continue;
      if Result <> '' then Result := Result + ' ';
      Result := Result + w;
    end;
  end
  else
    Result := TkiNumStr(pyvar_to_float(v));
end;

function TkiCoords4(const x1, y1, x2, y2: Variant): AnsiString;
begin
  if pyvartag(x1) = 7 then Result := TkiCoordWords(x1)
  else Result := TkiCoordWords(x1) + ' ' + TkiCoordWords(y1) + ' ' +
                 TkiCoordWords(x2) + ' ' + TkiCoordWords(y2);
end;

function TkiOptTags(const tags: Variant): AnsiString;
{ `tags="graph"` or `tags=("graph", "cpu")` -> ` -tags {{graph} {cpu}}` }
var l: TPyList; i: Integer; body: AnsiString;
begin
  Result := '';
  case pyvartag(tags) of
    5, 6: Result := ' -tags ' + TkQuote(pystr_of(tags));
    7:
      begin
        l := TPyList(pyvarobj(tags));
        if l = nil then Exit;
        body := '';
        for i := 0 to l.count - 1 do
        begin
          if i > 0 then body := body + ' ';
          body := body + TkQuote(pystr_of(l.at(i)));
        end;
        Result := ' -tags {' + body + '}';
      end;
  end;
end;

function TkiOptBool(const name: AnsiString; const v: Variant): AnsiString;
begin
  if (pyvartag(v) = 0) or (pyvar_to_int(v) = 0) then Result := ''
  else Result := ' -' + name + ' 1';
end;

function TkiIdList(const raw: AnsiString): TPyList;
var one: AnsiString; i: Integer;
begin
  Result := TPyList.Create;
  Result.FKind := PYSEQ_TUPLE;     { CPython's find_* answer a tuple }
  one := '';
  for i := 1 to Length(raw) + 1 do
    if (i > Length(raw)) or (raw[i] = ' ') then
    begin
      if one <> '' then Result.append(TkiStrInt(one));
      one := '';
    end
    else one := one + raw[i];
end;

function Canvas.create_text(x, y: Double; const text, anchor, fill: AnsiString;
                            const font, tags: Variant): Integer;
begin
  create_text := TkiStrInt(TkEval(path + ' create text ' + TkiNumStr(x) + ' ' +
                 TkiNumStr(y) + ' -text ' + TkQuote(text) +
                 TkiOptStr('anchor', anchor) + TkiOptStr('fill', fill) +
                 TkiOptFont(font) + TkiOptTags(tags)));
end;

function Canvas.create_line(const x1, y1, x2, y2: Variant;
                            const fill: AnsiString; width: Double;
                            const tags, smooth: Variant;
                            const capstyle, joinstyle: AnsiString): Integer;
begin
  create_line := TkiStrInt(TkEval(path + ' create line ' +
                 TkiCoords4(x1, y1, x2, y2) +
                 TkiOptStr('fill', fill) + TkiOptNum('width', width) +
                 TkiOptTags(tags) + TkiOptBool('smooth', smooth) +
                 TkiOptStr('capstyle', capstyle) + TkiOptStr('joinstyle', joinstyle)));
end;

function Canvas.create_polygon(const x1, y1, x2, y2: Variant;
                               const fill, outline: AnsiString; width: Double;
                               const tags, smooth: Variant): Integer;
begin
  create_polygon := TkiStrInt(TkEval(path + ' create polygon ' +
                    TkiCoords4(x1, y1, x2, y2) +
                    TkiOptStr('fill', fill) + TkiOptStr('outline', outline) +
                    TkiOptNum('width', width) + TkiOptTags(tags) +
                    TkiOptBool('smooth', smooth)));
end;

function Canvas.create_rectangle(const x1, y1, x2, y2: Variant;
                                 const outline, fill: AnsiString;
                                 width: Double; const tags: Variant): Integer;
begin
  create_rectangle := TkiStrInt(TkEval(path + ' create rectangle ' +
                      TkiCoords4(x1, y1, x2, y2) +
                      TkiOptStr('outline', outline) + TkiOptStr('fill', fill) +
                      TkiOptNum('width', width) + TkiOptTags(tags)));
end;

function Canvas.create_oval(const x1, y1, x2, y2: Variant;
                            const outline, fill: AnsiString;
                            width: Double; const tags: Variant): Integer;
begin
  create_oval := TkiStrInt(TkEval(path + ' create oval ' +
                 TkiCoords4(x1, y1, x2, y2) +
                 TkiOptStr('outline', outline) + TkiOptStr('fill', fill) +
                 TkiOptNum('width', width) + TkiOptTags(tags)));
end;

function Canvas.coords(const item: Variant): TPyList;
var raw, one: AnsiString; i: Integer;
begin
  raw := TkEval(path + ' coords ' + TkiItemSpec(item));
  Result := TPyList.Create;
  one := '';
  for i := 1 to Length(raw) + 1 do
    if (i > Length(raw)) or (raw[i] = ' ') then
    begin
      if one <> '' then Result.append(pyfloat_parse(one));
      one := '';
    end
    else one := one + raw[i];
end;

function Canvas.coords(const item, x1, y1, x2, y2: Variant): TPyList;
begin
  TkEval(path + ' coords ' + TkiItemSpec(item) + ' ' + TkiCoords4(x1, y1, x2, y2));
  Result := TPyList.Create;
end;

function Canvas.itemcget(const item: Variant; const option: AnsiString): AnsiString;
begin
  itemcget := TkEval(path + ' itemcget ' + TkiItemSpec(item) + ' -' + option);
end;

function Canvas.find_all: TPyList;
begin
  find_all := TkiIdList(TkEval(path + ' find all'));
end;

function Canvas.find_withtag(const tagOrId: Variant): TPyList;
begin
  find_withtag := TkiIdList(TkEval(path + ' find withtag ' + TkiItemSpec(tagOrId)));
end;

procedure Canvas.tag_raise(const tagOrId: Variant);
begin
  TkEval(path + ' raise ' + TkiItemSpec(tagOrId));
end;

procedure Canvas.tag_lower(const tagOrId: Variant);
begin
  TkEval(path + ' lower ' + TkiItemSpec(tagOrId));
end;

procedure Canvas.yview_moveto(fraction: Double);
begin
  TkEval(path + ' yview moveto ' + TkiNumStr(fraction));
end;

procedure Canvas.xview_moveto(fraction: Double);
begin
  TkEval(path + ' xview moveto ' + TkiNumStr(fraction));
end;

procedure Text.yview_moveto(fraction: Double);
begin
  TkEval(path + ' yview moveto ' + TkiNumStr(fraction));
end;

{ An image item takes the PhotoImage's Tk NAME, not a path — the photo must
  outlive the item or Tk draws nothing (CPython has the same rule; the app
  keeps its own reference for exactly this reason). }
function Canvas.create_image(x, y: Double; image: TkiImage;
                             const anchor: AnsiString): Integer;
var nm: AnsiString;
begin
  nm := '';
  if image <> nil then nm := image.name;
  create_image := TkiStrInt(TkEval(path + ' create image ' + TkiNumStr(x) +
                  ' ' + TkiNumStr(y) + TkiOptStr('image', nm) +
                  TkiOptStr('anchor', anchor)));
end;

procedure Canvas.itemconfigure(const item: Variant; width: Double;
                               height: Integer;
                               const state, fill, text, outline: AnsiString;
                               const font: Variant; const anchor: AnsiString);
var o: AnsiString;
begin
  o := TkiOptNum('width', width) + TkiOptInt('height', height) +
       TkiOptStr('state', state) + TkiOptStr('fill', fill) +
       TkiOptStr('outline', outline) + TkiOptFont(font) +
       TkiOptStr('anchor', anchor) + TkiOptText(text);
  if o <> '' then itemconfigure_raw(item, o);
end;

procedure Canvas.itemconfig(const item: Variant; width: Double;
                            height: Integer;
                            const state, fill, text, outline: AnsiString;
                            const font: Variant; const anchor: AnsiString);
begin
  itemconfigure(item, width, height, state, fill, text, outline, font, anchor);
end;

procedure Canvas.itemconfigure_raw(const item: Variant; const opts: AnsiString);
begin
  TkEval(path + ' itemconfigure ' + TkiItemSpec(item) + ' ' + opts);
end;

procedure Canvas.delete(const item: Variant);
{ a TAG (`"all"`, a 1-char tag) or a numeric item ID — never coerce a string
  through pyvar_to_int, which raises "expected a number, got str" }
var t: Int64;
begin
  t := pyvartag(item);
  if (t = 5) or (t = 6) then TkEval(path + ' delete ' + TkQuote(pystr_of(item)))
  else TkEval(path + ' delete ' + TkiIntStr(Integer(pyvar_to_int(item))));
end;

procedure Canvas.delete_all;
begin
  TkEval(path + ' delete all');
end;

function Canvas.bbox_str(const item: Variant): AnsiString;
begin
  bbox_str := TkEval(path + ' bbox ' + TkiItemSpec(item));
end;

function Canvas.bbox(const item: Variant): Variant;
var raw, one: AnsiString; i: Integer; l: TPyList;
begin
  raw := TkEval(path + ' bbox ' + TkiItemSpec(item));
  if raw = '' then
  begin
    bbox := pynone;          { Tk answers empty when nothing matches }
    exit;
  end;
  l := TPyList.Create;
  one := '';
  for i := 1 to Length(raw) + 1 do
  begin
    if (i > Length(raw)) or (raw[i] = ' ') then
    begin
      if one <> '' then l.append(TkiStrInt(one));
      one := '';
    end
    else one := one + raw[i];
  end;
  { a TUPLE, as the comment on the declaration says and CPython returns:
    print(canvas.bbox(...)) showed [0, 0, 11, 11] where python3 shows
    (0, 0, 11, 11). Same tag mimic_struct's unpack uses. }
  l.FKind := PYSEQ_TUPLE;
  bbox := l;
end;

procedure Canvas.yview(const args: AnsiString);
begin
  TkEval(path + ' yview ' + args);
end;

procedure Canvas.yview_scroll(n: Integer; const what: AnsiString);
begin
  TkEval(path + ' yview scroll ' + TkiIntStr(n) + ' ' + what);
end;

procedure Canvas.xview(const args: AnsiString);
begin
  TkEval(path + ' xview ' + args);
end;

procedure Canvas.set_scrollregion(x1, y1, x2, y2: Integer);
begin
  TkEval(path + ' configure -scrollregion {' + TkiIntStr(x1) + ' ' +
         TkiIntStr(y1) + ' ' + TkiIntStr(x2) + ' ' + TkiIntStr(y2) + '}');
end;

{ ---- Scrollbar ----------------------------------------------------------- }

constructor Scrollbar.Create(master: Widget; const orient: AnsiString;
                            const command: Variant; const pykw: TPyDict);
var sub: AnsiString;
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'scrollbar';
  { a vertical scrollbar drives the widget's yview, a horizontal one its xview }
  if orient = 'horizontal' then sub := 'xview' else sub := 'yview';
  fOrient := orient;
  TkEval(TkiTtk('scrollbar ', pykw) + path + TkiOptStr('orient', orient) +
         TkiOptScrollCmd('command', command, sub) + TkiKw(pykw));
end;



procedure Scrollbar.set(const first, last: AnsiString);
begin
  TkEval(path + ' set ' + first + ' ' + last);
end;

{ ---- Label / Entry / Checkbutton ---------------------------------------- }

{ ttk's `-padding`: one number, or the (left, top[, right, bottom]) tuple an
  application writes. Tcl takes both spellings as a list. }
{ `scrollregion=` takes the Tcl string "x0 y0 x1 y1" — and an application
  writes the 4-TUPLE tkinter accepts (`cv.configure(scrollregion=(0, 0, w,
  h))`). Declared AnsiString, the tuple arrived as a list handle reinterpreted
  as text and the widget command was built from garbage. }
function TkiOptRegion(const name: AnsiString; const v: Variant): AnsiString;
var i, n: Integer; r: AnsiString;
begin
  r := '';
  case pyvartag(v) of
    0: ;                                    { omitted }
    7:
      begin
        n := pylen_v(v);
        for i := 0 to n - 1 do
          r := r + ' ' + pystr_of(pyvar_getitem(v, i));
        if r <> '' then r := ' -' + name + ' {' + Copy(r, 2, Length(r) - 1) + '}';
      end;
  else
    begin
      r := pystr_of(v);
      if r <> '' then r := ' -' + name + ' {' + r + '}' else r := '';
    end;
  end;
  TkiOptRegion := r;
end;

function TkiOptPadding(const p: Variant): AnsiString;
var i, n: Integer; r: AnsiString;
begin
  r := '';
  case pyvartag(p) of
    0: ;                                   { omitted }
    7:
      begin
        n := pylen_v(p);
        for i := 0 to n - 1 do
          r := r + ' ' + pystr_of(pyvar_getitem(p, i));
        if r <> '' then r := ' -padding {' + Copy(r, 2, Length(r) - 1) + '}';
      end;
  else
    r := ' -padding ' + pystr_of(p);       { a bare number }
  end;
  TkiOptPadding := r;
end;

function TkiOptFont(const f: Variant): AnsiString;
{ A font option: absent, a NAME, the (family, size, style) tuple, or a
  tkinter.font.Font. Tk spells the tuple as a braced list,
  `-font {{DejaVu Sans} 10 bold}` -- each name braced so a family with a space
  stays one word (see TkFontSpecOf). }
var spec: AnsiString;
begin
  Result := '';
  spec := TkFontSpecOf(f);
  if spec <> '' then Result := ' -font {' + spec + '}';
end;

constructor Label.Create(master: Widget; const text, anchor: AnsiString;
                        const font: Variant; const textvariable: Variant;
                        const foreground, background: AnsiString;
                        const padding: Variant;
                        const style, bg, fg, cursor, justify: AnsiString;
                        padx, pady, wraplength, width, borderwidth: Integer;
                        const relief: AnsiString; const pykw: TPyDict);
var vn, fgc, bgc: AnsiString;
begin
  fgc := TkiEither(foreground, fg);
  bgc := TkiEither(background, bg);
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'label';
  vn := TkiVarName(textvariable);
  { ttk options (padding) and a ttk look go with ttk::label; the classic label
    is kept otherwise so existing callers emit the same command as before }
  if (pyvartag(padding) <> 0) or (style <> '') then
    TkEval('ttk::label ' + path + ' -text ' + TkQuote(text) +
           TkiOptStr('anchor', anchor) + TkiOptFont(font) +
           TkiOptStr('textvariable', vn) + TkiOptStr('foreground', fgc) +
           TkiOptStr('background', bgc) + TkiOptPadding(padding) +
           TkiOptStr('style', style) + TkiOptStr('cursor', cursor) +
           TkiOptStr('justify', justify) + TkiOptInt('wraplength', wraplength) +
           TkiOptInt('width', width) + TkiKw(pykw))
  else
    TkEval('label ' + path + ' -text ' + TkQuote(text) + TkiOptStr('anchor', anchor) +
           TkiOptFont(font) + TkiOptStr('textvariable', vn) +
           TkiOptStr('foreground', fgc) +
           TkiOptStr('background', bgc) + TkiOptStr('cursor', cursor) +
           TkiOptStr('justify', justify) + TkiOptInt('padx', padx) +
           TkiOptInt('pady', pady) + TkiOptInt('wraplength', wraplength) +
           TkiOptInt('width', width) + TkiOptInt('borderwidth', borderwidth) +
           TkiOptStr('relief', relief) + TkiKw(pykw));
end;

procedure Label.set_text(const value: AnsiString);
begin
  TkEval(path + ' configure -text ' + TkQuote(value));
end;

constructor Entry.Create(master: Widget; const textvariable: Variant;
                        width: Integer; const font: Variant;
                        const background, foreground, bg, fg, show, state,
                         justify: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'entry';
  TkEval(TkiTtk('entry ', pykw) + path + TkiOptStr('textvariable', TkiVarName(textvariable)) +
         TkiOptInt('width', width) + TkiOptFont(font) +
         TkiOptStr('background', TkiEither(background, bg)) +
         TkiOptStr('foreground', TkiEither(foreground, fg)) +
         TkiOptStr('show', show) + TkiOptStr('state', state) +
         TkiOptStr('justify', justify) + TkiKw(pykw));
end;

function Entry.get: AnsiString;
begin
  get := TkEval(path + ' get');
end;

procedure Entry.insert(const index: Variant; const value: AnsiString);
begin
  TkEval(path + ' insert ' + TkQuote(pystr_of(index)) + ' ' + TkQuote(value));
end;

function TkiVarName(const v: Variant): AnsiString;
{ The Tcl name behind a variable OBJECT (StringVar / BooleanVar), or the string
  itself when a caller passed the name directly. Absent yields ''. }
var o: TObject;
begin
  Result := '';
  case pyvartag(v) of
    0: Exit;
    7:
      begin
        o := TObject(pyvarobj(v));
        if o is StringVar then Result := StringVar(o).name
        else if o is BooleanVar then Result := BooleanVar(o).name
        else if o is IntVar then Result := IntVar(o).name
        else if o is DoubleVar then Result := DoubleVar(o).name;
      end;
    5, 6: Result := VariantToStr(v);
  end;
end;

function TkiOptVar(const name: AnsiString; const v: Variant): AnsiString;
{ An option whose value may be a number, a bool, a string or None. }
begin
  Result := '';
  case pyvartag(v) of
    0: Exit;
    4: if bool(v) then Result := ' -' + name + ' 1' else Result := ' -' + name + ' 0';
    5, 6: Result := ' -' + name + ' ' + TkQuote(VariantToStr(v));
  else
    Result := ' -' + name + ' ' + TkiIntStr(pyvar_to_int(v));
  end;
end;

constructor Button.Create(master: Widget; const text: AnsiString;
                         const command, textvariable: Variant;
                         const state: AnsiString; width: Integer; const pykw: TPyDict);
var idx: Integer; vn: AnsiString;
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'button';
  vn := TkiVarName(textvariable);
  TkEval(TkiButtonCmd(pykw) + path + TkiOptText(text) +
         TkiOptStr('textvariable', vn) + TkiOptStr('state', state) +
         TkiOptInt('width', width) + TkiKw(pykw));
  if pyvartag(command) <> 0 then
  begin
    idx := TkiRegisterCallback(command);
    if idx >= 0 then
      TkEval(path + ' configure -command {pxxcb ' + TkiIntStr(idx) + '}');
  end;
end;

procedure Button.invoke;
begin
  TkEval(path + ' invoke');
end;

constructor Separator.Create(master: Widget; const orient: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'separator';
  TkEval('ttk::separator ' + path + TkiOptStr('orient', orient) + TkiKw(pykw));
end;

constructor Checkbutton.Create(master: Widget; const text: AnsiString;
                              const variable, onvalue, offvalue: Variant;
                              const anchor: AnsiString;
                              const command: Variant; const pykw: TPyDict);
var vn: AnsiString; idx: Integer;
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'checkbutton';
  vn := TkiVarName(variable);
  TkEval(TkiTtk('checkbutton ', pykw) + path + ' -text ' + TkQuote(text) +
         TkiOptStr('variable', vn) + TkiOptVar('onvalue', onvalue) +
         TkiOptVar('offvalue', offvalue) + TkiOptStr('anchor', anchor) + TkiKw(pykw));
  if pyvartag(command) <> 0 then
  begin
    idx := TkiRegisterCallback(command);
    if idx >= 0 then
      TkEval(path + ' configure -command {pxxcb ' + TkiIntStr(idx) + '}');
  end;
end;

{ ---- variables ----------------------------------------------------------- }

function TkiNextVar: AnsiString;
begin
  gTkVarSeq := gTkVarSeq + 1;
  TkiNextVar := 'pyvar' + TkiIntStr(gTkVarSeq);
end;

function TkiMakeVar(const master, value, name: Variant; const first, given: AnsiString): AnsiString;
{ a value of None is no value; a named variable that exists keeps what it has }
begin
  if (pyvartag(master) <> 0) and (pyvartag(master) <> 7) then
    raise AttributeError.Create(#39 + pytype_name_v(master) + #39' object has no attribute '#39'_root'#39);
  TkiEnsureStarted;
  if pyvartag(name) = 0 then Result := TkiNextVar else Result := pystr_of(name);
  if pyvartag(value) <> 0 then TkEval('set ' + TkQuote(Result) + ' ' + TkQuote(given))
  else if TkEval('info exists ' + TkQuote(Result)) <> '1' then TkEval('set ' + TkQuote(Result) + ' ' + TkQuote(first));
end;

function StringVar.__str__: AnsiString;
begin
  __str__ := name;
end;

constructor StringVar.Create(const master, value, name: Variant);
begin
  Self.name := TkiMakeVar(master, value, name, '', pystr_of(value));
end;

function StringVar.get: AnsiString;
begin
  get := TkEval('set ' + TkQuote(name));
end;

procedure StringVar.set(const value: AnsiString);
begin
  TkEval('set ' + TkQuote(name) + ' ' + TkQuote(value));
end;

function StringVar.trace_add(const mode: Variant; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

function BooleanVar.__str__: AnsiString;
begin
  __str__ := name;
end;

constructor BooleanVar.Create(const master, value, name: Variant);
begin
  Self.name := TkiMakeVar(master, value, name, '0', TkiNum(bool(value)));
end;

function BooleanVar.trace_add(const mode: Variant; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

function BooleanVar.get: Boolean;
begin
  get := TkEval('set ' + TkQuote(name)) = '1';
end;

procedure BooleanVar.set(value: Boolean);
begin
  if value then TkEval('set ' + TkQuote(name) + ' 1')
  else TkEval('set ' + TkQuote(name) + ' 0');
end;

{ ---- root --------------------------------------------------------------- }

{ ---- ttk.Style ------------------------------------------------------------- }

constructor Style.Create;
begin
  TkiEnsureStarted;
end;

function Style.theme_use(const themename: AnsiString): AnsiString;
begin
  if themename = '' then
    Result := TkEval('ttk::style theme use')
  else
  begin
    TkEval('ttk::style theme use ' + themename);
    Result := '';
  end;
end;

function TkiOptStateMap(const name: AnsiString; const v: Variant): AnsiString;
var l, pair: TPyList; i, k: Integer; states, body: AnsiString;
begin
  Result := '';
  if pyvartag(v) <> 7 then Exit;
  l := TPyList(pyvarobj(v));
  if l = nil then Exit;
  body := '';
  for i := 0 to l.count - 1 do
  begin
    if pyvartag(l.at(i)) <> 7 then Continue;
    pair := TPyList(pyvarobj(l.at(i)));
    if (pair = nil) or (pair.count < 2) then Continue;
    states := '';
    for k := 0 to pair.count - 2 do
    begin
      if k > 0 then states := states + ' ';
      states := states + pystr_of(pair.at(k));
    end;
    if body <> '' then body := body + ' ';
    body := body + '{' + states + '} ' + TkQuote(pystr_of(pair.at(pair.count - 1)));
  end;
  if body <> '' then Result := ' -' + name + ' {' + body + '}';
end;

function TkiVarEither(const long, short: Variant): Variant;
begin
  if pyvartag(long) = 7 then Result := long else Result := short;
end;

{ [("active", "green"), ("!disabled", "active", "red")]: one option's map, or
  a dict of all of them }
function TkiStateMapOf(const style: AnsiString; const opt: Variant): Variant;
var w, st, r, one: TPyList; d: TPyDict; i, k: Integer; n: AnsiString;
begin
  if pyvartag(opt) = 0 then
  begin
    d := TPyDict.Create;
    w := TkiStrList('ttk::style map ' + style);
    i := 0;
    while i + 1 < w.count do
    begin
      n := pystr_of(w.at(i));
      n := Copy(n, 2, Length(n) - 1);
      d.setitem(n, TkiStateMapOf(style, n));
      i := i + 2;
    end;
    PXXObjRelease(Pointer(w));
    begin Result := d; PXXObjRelease(Pointer(d)); end;
    Exit;
  end;
  r := TPyList.Create;
  w := TkiStrList('ttk::style map ' + style + ' -' + pystr_of(opt));
  i := 0;
  while i + 1 < w.count do
  begin
    one := TPyList.Create;
    one.FKind := PYSEQ_TUPLE;
    st := TkiStrList('list ' + pystr_of(w.at(i)));
    for k := 0 to st.count - 1 do one.append(st.at(k));
    one.append(TkiValue('', pystr_of(w.at(i + 1))));
    r.append(one);
    PXXObjRelease(Pointer(st)); PXXObjRelease(Pointer(one));
    i := i + 2;
  end;
  PXXObjRelease(Pointer(w));
  begin Result := r; PXXObjRelease(Pointer(r)); end;
end;

function Style.map(const style: AnsiString; const query_opt: Variant; const pykw: TPyDict): Variant;
begin
  Result := pynone;
  if (pykw = nil) or (pykw.count = 0) then Result := TkiStateMapOf(style, query_opt)
  else TkiStyleMap(style, pykw);
end;

function Style.theme_names: TPyList;
var l: TPyList; names, w: AnsiString; i: Integer;
begin
  l := TPyList.Create;
  names := TkEval('ttk::style theme names') + ' ';
  w := '';
  for i := 1 to Length(names) do
    if names[i] = ' ' then
    begin
      if w <> '' then l.append(w);
      w := '';
    end
    else
      w := w + names[i];
  Result := l;
end;

procedure TkiStyleSet(const style: AnsiString; kw: TPyDict);
begin
  if (kw <> nil) and (kw.count > 0) then TkEval('ttk::style configure ' + style + TkiKw(kw));
end;

procedure TkiStyleMap(const style: AnsiString; kw: TPyDict);
var ks: TPyList; i: Integer; o: AnsiString;
begin
  if kw = nil then Exit;
  o := '';
  ks := kw.keylist;
  for i := 0 to ks.count - 1 do o := o + TkiOptStateMap(pystr_of(ks.at(i)), kw.fetch(ks.at(i)));
  PXXObjRelease(Pointer(ks));
  if o <> '' then TkEval('ttk::style map ' + style + o);
end;

function Style.configure(const style: AnsiString; const query_opt: Variant; const pykw: TPyDict): Variant;
begin
  Result := pynone;
  if (pykw <> nil) and (pykw.count > 0) then TkiStyleSet(style, pykw)
  else if pyvartag(query_opt) in [5, 6] then
    Result := TkiValue('', TkEval('ttk::style configure ' + style + ' -' + pystr_of(query_opt)))
  else
  begin
    Result := TkiPairs('ttk::style configure ' + style, True);
    if TPyDict(pyvarobj(Result)).count = 0 then Result := pynone;
  end;
end;

constructor Tk.Create(const className: AnsiString);
begin
  if className <> '' then TkSetClassName(className);
  { after its root window an application is gone: the next Tk() is a new one }
  if gTkStarted and not TkAlive then
  begin
    gTkStarted := False;
    gTkCbReady := False;
    TkiForget('.');
    if gTkNames <> nil then begin PXXObjRelease(Pointer(gTkNames)); gTkNames := nil; end;
  end;
  TkiEnsureStarted;
  path := '.'; TkiKeep(Self);
  kind := 'toplevel';
end;

function Tk_: Widget;
var w: Widget;
begin
  TkiEnsureStarted;
  w := Widget.Create;
  w.path := '.';
  w.kind := 'toplevel';
  Tk_ := w;
end;

constructor Toplevel.Create(master: Widget; const background, bg: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'toplevel';
  TkEval('toplevel ' + path + TkiOptStr('background', TkiEither(background, bg)) + TkiKw(pykw));
end;

procedure Widget.geometry(const spec: AnsiString);
begin
  TkEval('wm geometry ' + path + ' ' + spec);
end;

procedure Widget.minsize(width, height: Integer);
begin
  TkEval('wm minsize ' + path + ' ' + TkiIntStr(width) + ' ' + TkiIntStr(height));
end;

procedure Widget.maxsize(width, height: Integer);
begin
  TkEval('wm maxsize ' + path + ' ' + TkiIntStr(width) + ' ' + TkiIntStr(height));
end;

procedure Widget.resizable(width, height: Boolean);
begin
  TkEval('wm resizable ' + path + ' ' + TkiIntStr(Ord(width)) + ' ' +
         TkiIntStr(Ord(height)));
end;



procedure Widget.pack_forget;
begin
  TkEval('pack forget ' + path);
end;

procedure Widget.grid_forget;
begin
  TkEval('grid forget ' + path);
end;

procedure Widget.iconphoto(asDefault: Boolean; const image: Variant);
{ image is a Variant only because PhotoImage is declared after Widget }
var img: TkiImage;
begin
  if pyvartag(image) <> 7 then Exit;
  if not (TObject(pyvarobj(image)) is TkiImage) then Exit;
  img := TkiImage(pyvarobj(image));
  if asDefault then TkEval('wm iconphoto ' + path + ' -default ' + img.name)
  else TkEval('wm iconphoto ' + path + ' ' + img.name);
end;

procedure Widget.wait_window(window: Widget);
begin
  if window = nil then window := Self;
  TkEval('tkwait window ' + window.path);
end;

procedure Toplevel.transient(parent: Widget);
begin
  if parent <> nil then TkEval('wm transient ' + path + ' ' + parent.path);
end;

procedure Toplevel.grab_set;
begin
  TkEval('grab set ' + path);
end;

procedure Toplevel.grab_release;
begin
  TkEval('grab release ' + path);
end;

{ ---- Notebook ----------------------------------------------------------- }

constructor Notebook.Create(master: Widget; width, height: Integer; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'notebook';
  TkEval('ttk::notebook ' + path + TkiOptInt('width', width) +
         TkiOptInt('height', height) + TkiKw(pykw));
end;

procedure Notebook.add(child: Widget; const text: AnsiString);
begin
  if child = nil then exit;
  TkEval(path + ' add ' + child.path + TkiOptText(text));
end;

function Notebook.select: AnsiString;
begin
  select := TkEval(path + ' select');
end;

function Notebook.select(child: Widget): AnsiString;
begin
  select := '';
  if child <> nil then select := TkEval(path + ' select ' + child.path);
end;

function Notebook.select(index: Integer): AnsiString;
begin
  select := TkEval(path + ' select ' + TkiIntStr(index));
end;

function Notebook.select(const v: Variant): AnsiString;
begin
  if pyvar_is_inttag(v) then
    select := select(Integer(pyvar_to_int(v)))
  else
    select := select(Widget(pyvarobj_arg(v)));
end;

procedure Notebook.tab(child: Widget; const text: AnsiString);
begin
  if child <> nil then
    TkEval(path + ' tab ' + child.path + TkiOptText(text));
end;

function Notebook.tabs: TPyList;
var raw, one: AnsiString; i: Integer; l: TPyList;
begin
  { Tcl returns a space-separated list of paths; no path contains a space, so
    splitting on the space is exact here. }
  l := TPyList.Create;
  raw := TkEval(path + ' tabs');
  one := '';
  for i := 1 to Length(raw) do
  begin
    if raw[i] = ' ' then
    begin
      if one <> '' then l.append(one);
      one := '';
    end
    else one := one + raw[i];
  end;
  if one <> '' then l.append(one);
  tabs := l;
end;

function Notebook.index(const which: Variant): Variant;
begin
  Result := TkiStrInt(TkEval(path + ' index ' + TkiWord(which)));
end;

procedure Notebook.forget(child: Widget);
begin
  if child <> nil then TkEval(path + ' forget ' + child.path);
end;


procedure mainloop;
begin
  TkiEnsureStarted;
  TkMainLoop;
end;

function NewText(master: Widget; const wrap: AnsiString;
                 width, height: Integer;
                 const background: AnsiString): Text;
begin
  NewText := Text.Create(master, wrap, width, height, background);
end;

{ ---- dialogs ---- }

function TkiMsgBox(const title, message, icon, boxType: AnsiString): AnsiString;
begin
  TkiEnsureStarted;
  TkiMsgBox := TkEval('tk_messageBox -title ' + TkQuote(title) + ' -message ' +
               TkQuote(message) + ' -icon ' + icon + ' -type ' + boxType);
end;

procedure showinfo(const title, message: AnsiString);
begin
  TkiMsgBox(title, message, 'info', 'ok');
end;

procedure showwarning(const title, message: AnsiString);
begin
  TkiMsgBox(title, message, 'warning', 'ok');
end;

procedure showerror(const title, message: AnsiString);
begin
  TkiMsgBox(title, message, 'error', 'ok');
end;

function askyesno(const title, message: AnsiString): Boolean;
begin
  askyesno := TkiMsgBox(title, message, 'question', 'yesno') = 'yes';
end;

function askokcancel(const title, message: AnsiString): Boolean;
begin
  askokcancel := TkiMsgBox(title, message, 'question', 'okcancel') = 'ok';
end;

function askyesnocancel(const title, message: AnsiString): Variant;
var r: AnsiString;
begin
  r := TkiMsgBox(title, message, 'question', 'yesnocancel');
  if r = 'yes' then askyesnocancel := True
  else if r = 'no' then askyesnocancel := False
  else askyesnocancel := pynone;    { cancelled — CPython returns None }
end;

{ `[("PNG images", "*.png"), ("All files", "*.*")]` -> Tcl's
  `{{PNG images} {*.png}} {{All files} {*.*}}`. Anything that is not a
  two-element pair is skipped rather than mangled. }
function TkiFileTypes(const filetypes: Variant): AnsiString;
var n, i: Integer; pair: Variant; r: AnsiString;
begin
  r := '';
  if pyvartag(filetypes) <> 7 then
  begin
    TkiFileTypes := '';
    exit;
  end;
  n := pylen_v(filetypes);
  for i := 0 to n - 1 do
  begin
    pair := pyvar_getitem(filetypes, i);
    if pyvartag(pair) <> 7 then continue;
    if pylen_v(pair) < 2 then continue;
    r := r + ' {' + TkQuote(pystr_of(pyvar_getitem(pair, 0))) + ' ' +
         TkQuote(pystr_of(pyvar_getitem(pair, 1))) + '}';
  end;
  if r <> '' then r := ' -filetypes {' + r + ' }';
  TkiFileTypes := r;
end;

function TkiFileDialog(const cmd, title: AnsiString; const filetypes: Variant;
                       const initialdir, initialfile, defaultextension: AnsiString): AnsiString;
begin
  TkiEnsureStarted;
  TkiFileDialog := TkEval(cmd + TkiOptStr('title', title) +
                   TkiFileTypes(filetypes) +
                   TkiOptStr('initialdir', initialdir) +
                   TkiOptStr('initialfile', initialfile) +
                   TkiOptStr('defaultextension', defaultextension));
end;

function askopenfilename(const title: AnsiString; const filetypes: Variant;
                         const initialdir, initialfile,
                         defaultextension: AnsiString): AnsiString;
begin
  askopenfilename := TkiFileDialog('tk_getOpenFile', title, filetypes,
                                   initialdir, initialfile, defaultextension);
end;

function asksaveasfilename(const title: AnsiString; const filetypes: Variant;
                           const initialdir, initialfile,
                           defaultextension: AnsiString): AnsiString;
begin
  asksaveasfilename := TkiFileDialog('tk_getSaveFile', title, filetypes,
                                     initialdir, initialfile, defaultextension);
end;

function askdirectory(const title, initialdir: AnsiString): AnsiString;
begin
  TkiEnsureStarted;
  askdirectory := TkEval('tk_chooseDirectory' + TkiOptStr('title', title) +
                  TkiOptStr('initialdir', initialdir));
end;

function TkiStrList(const cmd: AnsiString): TPyList;
{ a Tcl list as a tuple of strings; an item may be empty or hold a newline }
var i, n: Integer; v: AnsiString;
begin
  Result := TPyList.Create;
  Result.FKind := PYSEQ_TUPLE;
  Inc(gTkListDepth);
  v := '::pxxlist' + TkiIntStr(gTkListDepth);
  n := TkiStrInt(TkEval('llength [set ' + v + ' [' + cmd + ']]'));
  for i := 0 to n - 1 do Result.append(TkEval('lindex $' + v + ' ' + TkiIntStr(i)));
  Dec(gTkListDepth);
end;

procedure TkiBindCmd(w: Widget; const cmd, sequence: AnsiString;
                     const callback: Variant; const add: AnsiString);
var idx: Integer; op: AnsiString;
begin
  idx := TkiRegisterCallback(callback);
  if idx < 0 then Exit;
  gTkCbW[idx] := w;
  if add = '' then op := '' else op := '+';
  TkEval(cmd + ' ' + sequence + ' {' + op + TkiCbScript(idx) + '}');
end;

function Widget.winfo_exists: Integer;
begin
  Result := TkiStrInt(TkEval('winfo exists ' + path));
end;

function Widget.winfo_viewable: Integer;
begin
  Result := TkiStrInt(TkEval('winfo viewable ' + path));
end;

function Widget.winfo_x: Integer;
begin
  Result := TkiStrInt(TkEval('winfo x ' + path));
end;

function Widget.winfo_y: Integer;
begin
  Result := TkiStrInt(TkEval('winfo y ' + path));
end;

function Widget.winfo_rootx: Integer;
begin
  Result := TkiStrInt(TkEval('winfo rootx ' + path));
end;

function Widget.winfo_rooty: Integer;
begin
  Result := TkiStrInt(TkEval('winfo rooty ' + path));
end;

function Widget.winfo_reqwidth: Integer;
begin
  Result := TkiStrInt(TkEval('winfo reqwidth ' + path));
end;

function Widget.winfo_reqheight: Integer;
begin
  Result := TkiStrInt(TkEval('winfo reqheight ' + path));
end;

function Widget.winfo_screenwidth: Integer;
begin
  Result := TkiStrInt(TkEval('winfo screenwidth ' + path));
end;

function Widget.winfo_screenheight: Integer;
begin
  Result := TkiStrInt(TkEval('winfo screenheight ' + path));
end;

function Widget.winfo_pointerx: Integer;
begin
  Result := TkiStrInt(TkEval('winfo pointerx ' + path));
end;

function Widget.winfo_pointery: Integer;
begin
  Result := TkiStrInt(TkEval('winfo pointery ' + path));
end;

function Widget.winfo_depth: Integer;
begin
  Result := TkiStrInt(TkEval('winfo depth ' + path));
end;

function Widget.winfo_name: AnsiString;
begin
  Result := TkEval('winfo name ' + path);
end;

function Widget.winfo_parent: AnsiString;
begin
  Result := TkEval('winfo parent ' + path);
end;

function Widget.winfo_geometry: AnsiString;
begin
  Result := TkEval('winfo geometry ' + path);
end;

function Widget.winfo_manager: AnsiString;
begin
  Result := TkEval('winfo manager ' + path);
end;

function Widget.winfo_rgb(const color: AnsiString): TPyList;
begin
  Result := TkiIdList(TkEval('winfo rgb ' + path + ' ' + TkQuote(color)));
end;

function Widget.winfo_pixels(const distance: Variant): Integer;
begin
  Result := TkiStrInt(TkEval('winfo pixels ' + path + ' ' + TkQuote(pystr_of(distance))));
end;

function Widget.winfo_fpixels(const distance: Variant): Double;
begin
  Result := pyfloat_parse(TkEval('winfo fpixels ' + path + ' ' + TkQuote(pystr_of(distance))));
end;

function Widget.title: AnsiString;
begin
  Result := TkEval('wm title ' + path);
end;

function Widget.geometry: AnsiString;
begin
  Result := TkEval('wm geometry ' + path);
end;

procedure Widget.bell;
begin
  TkEval('bell');
end;

procedure Widget.tkraise;
begin
  TkEval('raise ' + path);
end;

procedure Widget.unbind(const sequence: AnsiString);
begin
  TkEval('bind ' + path + ' ' + sequence + ' {}');
end;

function Widget.selection_get: AnsiString;
begin
  Result := TkEval('selection get');
end;

function Widget.attributes(const option: AnsiString): Variant;
var r: AnsiString;
begin
  r := TkEval('wm attributes ' + path + ' ' + option);
  if (Copy(r, 1, 2) = '0.') or (Copy(r, 1, 2) = '1.') then Result := pyfloat_parse(r)
  else if (r = '0') or (r = '1') then Result := TkiStrInt(r)
  else Result := r;
end;

procedure Widget.attributes(const option: AnsiString; const value: Variant);
begin
  TkEval('wm attributes ' + path + ' ' + option + ' ' + TkQuote(pystr_of(value)));
end;

procedure Widget.overrideredirect(flag: Boolean);
begin
  if flag then TkEval('wm overrideredirect ' + path + ' 1')
  else TkEval('wm overrideredirect ' + path + ' 0');
end;

procedure Widget.wm_title(const text: AnsiString);
begin
  title(text);
end;

procedure Widget.wm_geometry(const spec: AnsiString);
begin
  geometry(spec);
end;

procedure Widget.wm_protocol(const name: AnsiString; const callback: Variant);
begin
  protocol(name, callback);
end;

procedure Canvas.move(const item: Variant; dx, dy: Double);
begin
  TkEval(path + ' move ' + TkiItemSpec(item) + ' ' + TkiNumStr(dx) + ' ' + TkiNumStr(dy));
end;

procedure Canvas.moveto(const item: Variant; x, y: Double);
begin
  TkEval(path + ' moveto ' + TkiItemSpec(item) + ' ' + TkiNumStr(x) + ' ' + TkiNumStr(y));
end;

procedure Canvas.scale(const item: Variant; xorigin, yorigin, xs, ys: Double);
begin
  TkEval(path + ' scale ' + TkiItemSpec(item) + ' ' + TkiNumStr(xorigin) + ' ' +
         TkiNumStr(yorigin) + ' ' + TkiNumStr(xs) + ' ' + TkiNumStr(ys));
end;

function Canvas.type_(const item: Variant): Variant;
begin
  Result := TkEval(path + ' type ' + TkiItemSpec(item));
  if pylen_v(Result) = 0 then Result := pynone;
end;

function Canvas.canvasx(screenx: Double): Double;
begin
  Result := pyfloat_parse(TkEval(path + ' canvasx ' + TkiNumStr(screenx)));
end;

function Canvas.canvasy(screeny: Double): Double;
begin
  Result := pyfloat_parse(TkEval(path + ' canvasy ' + TkiNumStr(screeny)));
end;

function Canvas.find_closest(x, y: Double): TPyList;
begin
  Result := TkiIdList(TkEval(path + ' find closest ' + TkiNumStr(x) + ' ' + TkiNumStr(y)));
end;

function Canvas.find_overlapping(x1, y1, x2, y2: Double): TPyList;
begin
  Result := TkiIdList(TkEval(path + ' find overlapping ' + TkiNumStr(x1) + ' ' +
            TkiNumStr(y1) + ' ' + TkiNumStr(x2) + ' ' + TkiNumStr(y2)));
end;

function Canvas.find_enclosed(x1, y1, x2, y2: Double): TPyList;
begin
  Result := TkiIdList(TkEval(path + ' find enclosed ' + TkiNumStr(x1) + ' ' +
            TkiNumStr(y1) + ' ' + TkiNumStr(x2) + ' ' + TkiNumStr(y2)));
end;

function Canvas.find_above(const tagOrId: Variant): TPyList;
begin
  Result := TkiIdList(TkEval(path + ' find above ' + TkiItemSpec(tagOrId)));
end;

function Canvas.find_below(const tagOrId: Variant): TPyList;
begin
  Result := TkiIdList(TkEval(path + ' find below ' + TkiItemSpec(tagOrId)));
end;

function Canvas.gettags(const item: Variant): TPyList;
begin
  Result := TkiStrList(path + ' gettags ' + TkiItemSpec(item));
end;

procedure Canvas.addtag_withtag(const newtag: AnsiString; const tagOrId: Variant);
begin
  TkEval(path + ' addtag ' + TkQuote(newtag) + ' withtag ' + TkiItemSpec(tagOrId));
end;

procedure Canvas.dtag(const item, tagToDelete: Variant);
begin
  TkEval(path + ' dtag ' + TkiItemSpec(item) + ' ' + TkiItemSpec(tagToDelete));
end;

procedure Canvas.tag_bind(const tagOrId: Variant; const sequence: AnsiString; const callback: Variant; const add: AnsiString);
begin
  TkiBindCmd(Self, path + ' bind ' + TkiItemSpec(tagOrId), sequence, callback, add);
end;

procedure Canvas.tag_unbind(const tagOrId: Variant; const sequence: AnsiString);
begin
  TkEval(path + ' bind ' + TkiItemSpec(tagOrId) + ' ' + sequence + ' {}');
end;

procedure Canvas.xview_scroll(n: Integer; const what: AnsiString);
begin
  TkEval(path + ' xview scroll ' + TkiIntStr(n) + ' ' + what);
end;

function Canvas.create_arc(const x1: Variant; const y1: Variant; const x2: Variant; const y2: Variant; const start: Variant; const extent: Variant; const fill: AnsiString; const outline: AnsiString; const style: AnsiString; width: Double; const tags: Variant): Integer;
var o: AnsiString;
begin
  o := '';
  if pyvartag(start) <> 0 then o := o + ' -start ' + pystr_of(start);
  if (pyvartag(extent) <> 0) and (pystr_of(extent) <> '0') then o := o + ' -extent ' + pystr_of(extent);
  Result := TkiStrInt(TkEval(path + ' create arc ' + TkiCoords4(x1, y1, x2, y2) + o +
            TkiOptStr('fill', fill) + TkiOptStr('outline', outline) +
            TkiOptStr('style', style) + TkiOptNum('width', width) + TkiOptTags(tags)));
end;

procedure Text.tag_remove(const tagName, first: AnsiString; const last: AnsiString);
begin
  if last = '' then TkEval(path + ' tag remove ' + TkQuote(tagName) + ' ' + TkQuote(first))
  else TkEval(path + ' tag remove ' + TkQuote(tagName) + ' ' + TkQuote(first) + ' ' + TkQuote(last));
end;

procedure Text.tag_delete(const tagName: AnsiString);
begin
  TkEval(path + ' tag delete ' + TkQuote(tagName));
end;

procedure Text.tag_raise(const tagName: AnsiString);
begin
  TkEval(path + ' tag raise ' + TkQuote(tagName));
end;

procedure Text.tag_lower(const tagName: AnsiString);
begin
  TkEval(path + ' tag lower ' + TkQuote(tagName));
end;

function Text.tag_names(const index: AnsiString): TPyList;
begin
  if index = '' then Result := TkiStrList(path + ' tag names')
  else Result := TkiStrList(path + ' tag names ' + TkQuote(index));
end;

function Text.tag_ranges(const tagName: AnsiString): TPyList;
begin
  Result := TkiStrList(path + ' tag ranges ' + TkQuote(tagName));
end;

function Text.tag_nextrange(const tagName, index: AnsiString; const stopindex: AnsiString): TPyList;
begin
  if stopindex = '' then Result := TkiStrList(path + ' tag nextrange ' + TkQuote(tagName) + ' ' + TkQuote(index))
  else Result := TkiStrList(path + ' tag nextrange ' + TkQuote(tagName) + ' ' + TkQuote(index) + ' ' + TkQuote(stopindex));
end;

function Text.tag_prevrange(const tagName, index: AnsiString; const stopindex: AnsiString): TPyList;
begin
  if stopindex = '' then Result := TkiStrList(path + ' tag prevrange ' + TkQuote(tagName) + ' ' + TkQuote(index))
  else Result := TkiStrList(path + ' tag prevrange ' + TkQuote(tagName) + ' ' + TkQuote(index) + ' ' + TkQuote(stopindex));
end;

procedure Text.tag_bind(const tagName, sequence: AnsiString; const callback: Variant; const add: AnsiString);
begin
  TkiBindCmd(Self, path + ' tag bind ' + TkQuote(tagName), sequence, callback, add);
end;

procedure Text.tag_unbind(const tagName, sequence: AnsiString);
begin
  TkEval(path + ' tag bind ' + TkQuote(tagName) + ' ' + sequence + ' {}');
end;

function Text.search(const pattern, index: AnsiString; const stopindex: AnsiString; forwards: Boolean; backwards: Boolean; exact: Boolean; regexp: Boolean; nocase: Boolean): AnsiString;
var c: AnsiString;
begin
  c := path + ' search';
  if forwards then c := c + ' -forwards';
  if backwards then c := c + ' -backwards';
  if exact then c := c + ' -exact';
  if regexp then c := c + ' -regexp';
  if nocase then c := c + ' -nocase';
  c := c + ' -- ' + TkQuote(pattern) + ' ' + TkQuote(index);
  if stopindex <> '' then c := c + ' ' + TkQuote(stopindex);
  Result := TkEval(c);
end;

function Text.compare(const index1, op, index2: AnsiString): Boolean;
begin
  Result := TkEval(path + ' compare ' + TkQuote(index1) + ' ' + op + ' ' + TkQuote(index2)) = '1';
end;

procedure Text.replace(const index1, index2, chars: AnsiString);
begin
  TkEval(path + ' replace ' + TkQuote(index1) + ' ' + TkQuote(index2) + ' ' + TkQuote(chars));
end;

procedure Text.edit_undo;
begin
  TkEval(path + ' edit undo');
end;

procedure Text.edit_redo;
begin
  TkEval(path + ' edit redo');
end;

procedure Text.edit_reset;
begin
  TkEval(path + ' edit reset');
end;

procedure Text.edit_separator;
begin
  TkEval(path + ' edit separator');
end;

function Text.edit_modified: Integer;
begin
  Result := TkiStrInt(TkEval(path + ' edit modified'));
end;

procedure Text.edit_modified(flag: Boolean);
begin
  if flag then TkEval(path + ' edit modified 1') else TkEval(path + ' edit modified 0');
end;

function Text.mark_names: TPyList;
begin
  Result := TkiStrList(path + ' mark names');
end;

procedure Text.mark_unset(const markName: AnsiString);
begin
  TkEval(path + ' mark unset ' + TkQuote(markName));
end;

procedure Text.mark_gravity(const markName, direction: AnsiString);
begin
  TkEval(path + ' mark gravity ' + TkQuote(markName) + ' ' + direction);
end;

procedure Text.window_create(const index: AnsiString; window: Widget);
begin
  TkEval(path + ' window create ' + TkQuote(index) + ' -window ' + window.path);
end;

procedure Entry.delete(const first: Variant; const last: Variant);
begin
  if pyvartag(last) = 0 then TkEval(path + ' delete ' + TkQuote(pystr_of(first)))
  else TkEval(path + ' delete ' + TkQuote(pystr_of(first)) + ' ' + TkQuote(pystr_of(last)));
end;

procedure Entry.icursor(const index: Variant);
begin
  TkEval(path + ' icursor ' + TkQuote(pystr_of(index)));
end;

function Entry.index(const idx: Variant): Variant;
begin
  Result := TkiStrInt(TkEval(path + ' index ' + TkQuote(pystr_of(idx))));
end;

procedure Entry.select_range(const first, last: Variant);
begin
  TkEval(path + ' selection range ' + TkQuote(pystr_of(first)) + ' ' + TkQuote(pystr_of(last)));
end;

procedure Entry.selection_range(const first, last: Variant);
begin
  TkEval(path + ' selection range ' + TkQuote(pystr_of(first)) + ' ' + TkQuote(pystr_of(last)));
end;

procedure Entry.selection_clear;
begin
  TkEval(path + ' selection clear');
end;

function Entry.selection_present: Boolean;
begin
  Result := TkEval(path + ' selection present') = '1';
end;

{ ---- options of any type ------------------------------------------------- }

{ a number (or its text) as Tcl wants it }
function TkiNum(const v: Variant): AnsiString;
begin
  if pyvartag(v) = 0 then Result := '0'
  else if pyvartag(v) = 4 then begin if bool(v) then Result := '1' else Result := '0'; end
  else Result := TkQuote(pystr_of(v));
end;

{ was this Variant argument given? The declared default is 0. }
function TkiGiven(const v: Variant): Boolean;
begin
  case pyvartag(v) of
    0: Result := False;
    4, 5, 6, 7, 8: Result := True;
  else
    Result := pystr_of(v) <> '0';
  end;
end;

{ an optional index or item: ` word`, or '' when not given }
function TkiArg(const v: Variant): AnsiString;
begin
  if TkiGiven(v) then Result := ' ' + TkQuote(pystr_of(v)) else Result := '';
end;

{ up to eight arguments as the list a *args method takes. Written out beside
  the `*args` declaration, which only a call with a star reaches. }
function TkiPack(const i1, i2, i3, i4, i5, i6, i7, i8: Variant): TPyList;
begin
  Result := TPyList.Create;
  Result.append(i1);
  if TkiGiven(i2) then Result.append(i2);
  if TkiGiven(i3) then Result.append(i3);
  if TkiGiven(i4) then Result.append(i4);
  if TkiGiven(i5) then Result.append(i5);
  if TkiGiven(i6) then Result.append(i6);
  if TkiGiven(i7) then Result.append(i7);
  if TkiGiven(i8) then Result.append(i8);
end;

{ the elements as Tcl words; a list among them counts as its own elements }
function TkiWordsOf(l: TPyList): AnsiString;
var i: Integer; v: Variant; w: AnsiString;
begin
  Result := '';
  for i := 0 to l.count - 1 do
  begin
    v := l.at(i);
    if (pyvartag(v) = 7) and (TObject(pyvarobj(v)) is TPyList) then
      w := TkiWordsOf(TPyList(pyvarobj(v)))
    else w := TkQuote(pystr_of(v));
    if (Result <> '') and (w <> '') then Result := Result + ' ';
    Result := Result + w;
  end;
end;

{ ` -name value` for whatever Python writes there: text, a number, a bool, a
  sequence, a variable object, a widget, a font, a callable. }
function TkiOptAny(const name: AnsiString; const v: Variant): AnsiString;
begin
  if TkiGiven(v) then Result := TkiOptOf(name, v) else Result := '';
end;

{ does the option take a callable? `command`, `postcommand`, `validatecommand`
  and the short `vcmd`, `invcmd` }
function TkiIsCmdOpt(const name: AnsiString): Boolean;
var n: Integer;
begin
  n := Length(name);
  Result := ((n >= 7) and (Copy(name, n - 6, 7) = 'command')) or (name = 'vcmd') or (name = 'invcmd');
end;

function TkiOptOf(const name: AnsiString; const v: Variant): AnsiString;
var o: TObject;
begin
  Result := '';
  if (name = 'yscrollcommand') or (name = 'xscrollcommand') then
  begin
    Result := TkiOptScrollCmd(name, v, 'set');
    Exit;
  end;
  if pyvartag(v) = 7 then
  begin
    o := TObject(pyvarobj(v));
    if o is TPyList then
    begin
      if name = 'font' then Result := TkiOptFont(v)
      else Result := ' -' + name + ' {' + TkiWordsOf(TPyList(o)) + '}';
      Exit;
    end;
    if o is Widget then begin Result := ' -' + name + ' ' + Widget(o).path; Exit; end;
    if o is TkiImage then begin Result := ' -' + name + ' ' + TkiImage(o).name; Exit; end;
    if o is Font then begin Result := TkiOptFont(v); Exit; end;
    Result := TkiVarName(v);
    if Result <> '' then begin Result := ' -' + name + ' ' + Result; Exit; end;
  end;
  if (pyvartag(v) in [7, 8]) or (TkiIsCmdOpt(name) and TkiIsCallable(v)) then
    Result := TkiOptRawCallback(name, v)
  else if pyvartag(v) = 4 then Result := ' -' + name + ' ' + TkiNum(v)
  else Result := ' -' + name + ' ' + TkQuote(pystr_of(v));
end;

{ is s a whole number (1) or a decimal one (2), as Tk writes them? }
function TkiNumKind(const s: AnsiString): Integer;
var i: Integer; dot: Boolean;
begin
  Result := 0;
  dot := False;
  i := 1;
  if (s <> '') and (s[1] = '-') then i := 2;
  if i > Length(s) then Exit;
  while i <= Length(s) do
  begin
    if s[i] = '.' then begin if dot then Exit; dot := True; end
    else if not (s[i] in ['0'..'9']) then Exit;
    Inc(i);
  end;
  if (s = '.') or (s = '-.') then Exit;
  if dot then Result := 2 else Result := 1;
end;

{ Tk's answer for an option: numbers as numbers, but text stays text }
function TkiValue(const name, r: AnsiString): Variant;
begin
  if (name = 'values') or (name = 'tags') then
  begin
    if r = '' then Result := '' else Result := TkiStrList('list ' + r);
    Exit;
  end;
  Result := r;
  if (name = 'text') or (name = 'label') or (name = 'id') then Exit;
  case TkiNumKind(r) of
    1: if Length(r) < 10 then Result := TkiStrInt(r);
    2: Result := pyfloat_parse(r);
  end;
end;

{ The names and values a command lists, as a dict. Options (`-text x`) lose the
  dash and get typed values, and only here is a row's `values` a list with its
  whole numbers as int; without, both are the text there is. }
function TkiPairs(const cmd: AnsiString; options: Boolean): Variant;
var d: TPyDict; l, t: TPyList; i, j, n: Integer; k, v: AnsiString;
begin
  d := TPyDict.Create;
  n := TkiStrInt(TkEval('llength [' + cmd + ']'));
  i := 0;
  while i + 1 < n do
  begin
    k := TkEval('lindex [' + cmd + '] ' + TkiIntStr(i));
    v := TkEval('lindex [' + cmd + '] ' + TkiIntStr(i + 1));
    if not options then d.setitem(k, v)
    else
    begin
      if Copy(k, 1, 1) = '-' then k := Copy(k, 2, Length(k) - 1);   { Tk writes `state` without }
      if (k = 'values') and (v <> '') then
      begin
        l := TkiStrList('list ' + v);
        t := TPyList.Create;
        for j := 0 to l.count - 1 do
          if TkiNumKind(pystr_of(l.at(j))) = 1 then t.append(pystr_to_int(pystr_of(l.at(j))))
          else t.append(l.at(j));
        d.setitem(k, t);
      end
      else d.setitem(k, TkiValue(k, v));
    end;
    i := i + 2;
  end;
  begin Result := d; PXXObjRelease(Pointer(d)); end;
end;

function TkiSpinRange(const lo, hi: Variant): AnsiString;
begin
  if TkiGiven(lo) or TkiGiven(hi) then
    Result := ' -from ' + TkiNum(lo) + ' -to ' + TkiNum(hi)
  else Result := '';
end;

function Widget.GetOpt(const name: AnsiString): Variant;
begin
  if (name = 'menu') and (Self is OptionMenu) then Result := OptionMenu(Self).fMenu    { the widget, there alone }
  else Result := TkiValue(name, TkEval(path + ' cget -' + name));
end;

procedure Widget.SetOpt(const name: AnsiString; const v: Variant);
var o: AnsiString;
begin
  if pyvartag(v) = 0 then o := '' else o := TkiWOpt(Self, name, v);
  if o = '' then o := ' -' + name + ' {}';
  TkEval(path + ' configure' + o);
end;

procedure Canvas.delete(items: TPyList);
var i: Integer;
begin
  for i := 0 to items.count - 1 do delete(items.at(i));
end;

procedure Checkbutton.select;
begin
  TkEval(path + ' select');
end;

procedure Checkbutton.deselect;
begin
  TkEval(path + ' deselect');
end;

procedure Checkbutton.toggle;
begin
  TkEval(path + ' toggle');
end;

procedure Checkbutton.invoke;
begin
  TkEval(path + ' invoke');
end;

function IntVar.__str__: AnsiString;
begin
  __str__ := name;
end;

constructor IntVar.Create(const master, value, name: Variant);
begin
  Self.name := TkiMakeVar(master, value, name, '0', TkiNum(value));
end;

function IntVar.get: Integer;
begin
  Result := Trunc(pyfloat_parse(TkEval('set ' + TkQuote(name))));
end;

procedure IntVar.set(const value: Variant);
begin
  TkEval('set ' + TkQuote(name) + ' ' + TkQuote(TkiNum(value)));
end;

function IntVar.trace_add(const mode: Variant; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

function DoubleVar.__str__: AnsiString;
begin
  __str__ := name;
end;

constructor DoubleVar.Create(const master, value, name: Variant);
begin
  Self.name := TkiMakeVar(master, value, name, '0.0', TkiNum(value));
end;

function DoubleVar.get: Double;
begin
  Result := pyfloat_parse(TkEval('set ' + TkQuote(name)));
end;

procedure DoubleVar.set(const value: Variant);
begin
  TkEval('set ' + TkQuote(name) + ' ' + TkQuote(TkiNum(value)));
end;

function DoubleVar.trace_add(const mode: Variant; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

constructor Radiobutton.Create(master: Widget; const text: AnsiString; const variable: Variant; const value: Variant; const command: Variant; const anchor: AnsiString; const state: AnsiString; const font: Variant; width: Integer; const background: AnsiString; const foreground: AnsiString; const bg: AnsiString; const fg: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'radiobutton';
  TkEval(TkiTtk('radiobutton ', pykw) + path +
         TkiOptText(text) +
         TkiOptAny('variable', variable) +
         ' -value ' + TkQuote(TkiNum(value)) +
         TkiOptAny('command', command) +
         TkiOptStr('anchor', anchor) +
         TkiOptStr('state', state) +
         TkiOptFont(font) +
         TkiOptInt('width', width) +
         TkiOptStr('background', TkiEither(background, bg)) +
         TkiOptStr('foreground', TkiEither(foreground, fg)) + TkiKw(pykw));
end;

procedure Radiobutton.select;
begin
  TkEval(path + ' select');
end;

procedure Radiobutton.deselect;
begin
  TkEval(path + ' deselect');
end;

procedure Radiobutton.invoke;
begin
  TkEval(path + ' invoke');
end;

constructor LabelFrame.Create(master: Widget; const text: AnsiString; const padding: Variant; width: Integer; height: Integer; padx: Integer; pady: Integer; const font: Variant; borderwidth: Integer; const relief: AnsiString; const labelanchor: AnsiString; const background: AnsiString; const foreground: AnsiString; const bg: AnsiString; const fg: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'labelframe';
  TkEval(TkiEither(Copy('ttk::labelframe ', 1, 16 * Ord(TkiOptPadding(padding) <> '')), 'labelframe ') + path +
         TkiOptText(text) +
         TkiOptPadding(padding) +
         TkiOptInt('width', width) +
         TkiOptInt('height', height) +
         TkiOptInt('padx', padx) +
         TkiOptInt('pady', pady) +
         TkiOptFont(font) +
         TkiOptInt('borderwidth', borderwidth) +
         TkiOptStr('relief', relief) +
         TkiOptStr('labelanchor', labelanchor) +
         TkiOptStr('background', TkiEither(background, bg)) +
         TkiOptStr('foreground', TkiEither(foreground, fg)) + TkiKw(pykw));
end;

constructor Listbox.Create(master: Widget; width: Integer; height: Integer; const selectmode: AnsiString; const listvariable: Variant; const font: Variant; const exportselection: Variant; const yscrollcommand: Variant; const xscrollcommand: Variant; const background: AnsiString; const foreground: AnsiString; const bg: AnsiString; const fg: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'listbox';
  TkEval('listbox ' + path +
         TkiOptInt('width', width) +
         TkiOptInt('height', height) +
         TkiOptStr('selectmode', selectmode) +
         TkiOptAny('listvariable', listvariable) +
         TkiOptFont(font) +
         TkiOptAny('exportselection', exportselection) +
         TkiOptScrollCmd('yscrollcommand', yscrollcommand, 'set') +
         TkiOptScrollCmd('xscrollcommand', xscrollcommand, 'set') +
         TkiOptStr('background', TkiEither(background, bg)) +
         TkiOptStr('foreground', TkiEither(foreground, fg)) + TkiKw(pykw));
end;

procedure Listbox.insert(const index: Variant; elements: TPyList);
begin
  TkEval(path + ' insert ' + TkQuote(pystr_of(index)) + ' ' + TkiWordsOf(elements));
end;

procedure Listbox.delete(const first: Variant; const last: Variant);
begin
  TkEval(path + ' delete ' + TkQuote(pystr_of(first)) + TkiArg(last));
end;

function Listbox.get(const first: Variant; const last: Variant): Variant;
begin
  if TkiArg(last) = '' then Result := TkEval(path + ' get ' + TkQuote(pystr_of(first)))
  else Result := TkiStrList(path + ' get ' + TkQuote(pystr_of(first)) + TkiArg(last));
end;

function Listbox.size: Integer;
begin
  Result := TkiStrInt(TkEval(path + ' size'));
end;

function Listbox.curselection: TPyList;
begin
  Result := TkiIdList(TkEval(path + ' curselection'));
end;

function Listbox.index(const idx: Variant): Variant;
begin
  Result := TkiStrInt(TkEval(path + ' index ' + TkQuote(pystr_of(idx))));
end;

function Listbox.nearest(y: Integer): Integer;
begin
  Result := TkiStrInt(TkEval(path + ' nearest ' + TkiIntStr(y)));
end;

procedure Listbox.see(const index: Variant);
begin
  TkEval(path + ' see ' + TkQuote(pystr_of(index)));
end;

procedure Listbox.activate(const index: Variant);
begin
  TkEval(path + ' activate ' + TkQuote(pystr_of(index)));
end;

procedure Listbox.selection_set(const first: Variant; const last: Variant);
begin
  TkEval(path + ' selection set ' + TkQuote(pystr_of(first)) + TkiArg(last));
end;

procedure Listbox.selection_clear(const first: Variant; const last: Variant);
begin
  TkEval(path + ' selection clear ' + TkQuote(pystr_of(first)) + TkiArg(last));
end;

function Listbox.selection_includes(const index: Variant): Boolean;
begin
  Result := TkEval(path + ' selection includes ' + TkQuote(pystr_of(index))) = '1';
end;

procedure Listbox.select_set(const first: Variant; const last: Variant);
begin
  TkEval(path + ' selection set ' + TkQuote(pystr_of(first)) + TkiArg(last));
end;

procedure Listbox.select_clear(const first: Variant; const last: Variant);
begin
  TkEval(path + ' selection clear ' + TkQuote(pystr_of(first)) + TkiArg(last));
end;

function Listbox.select_includes(const index: Variant): Boolean;
begin
  Result := TkEval(path + ' selection includes ' + TkQuote(pystr_of(index))) = '1';
end;

procedure Listbox.yview(const args: AnsiString);
begin
  TkEval(path + ' yview ' + args);
end;

procedure Listbox.yview_moveto(fraction: Double);
begin
  TkEval(path + ' yview moveto ' + TkiNumStr(fraction));
end;

procedure Listbox.yview_scroll(n: Integer; const what: AnsiString);
begin
  TkEval(path + ' yview scroll ' + TkiIntStr(n) + ' ' + what);
end;

procedure Listbox.xview(const args: AnsiString);
begin
  TkEval(path + ' xview ' + args);
end;

procedure Listbox.xview_moveto(fraction: Double);
begin
  TkEval(path + ' xview moveto ' + TkiNumStr(fraction));
end;

procedure Listbox.xview_scroll(n: Integer; const what: AnsiString);
begin
  TkEval(path + ' xview scroll ' + TkiIntStr(n) + ' ' + what);
end;

constructor Scale.Create(master: Widget; const from_: Variant; const &to: Variant; const orient: AnsiString; const length: Variant; const resolution: Variant; const variable: Variant; const command: Variant; const label: AnsiString; const showvalue: Variant; const tickinterval: Variant; width: Integer; const state: AnsiString; const background: AnsiString; const foreground: AnsiString; const bg: AnsiString; const fg: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'scale';
  TkEval('scale ' + path +
         ' -from ' + TkiNum(from_) +
         ' -to ' + TkiNum(&to) +
         TkiOptStr('orient', orient) +
         TkiOptAny('length', length) +
         TkiOptAny('resolution', resolution) +
         TkiOptAny('variable', variable) +
         TkiOptAny('command', command) +
         TkiOptStr('label', label) +
         TkiOptAny('showvalue', showvalue) +
         TkiOptAny('tickinterval', tickinterval) +
         TkiOptInt('width', width) +
         TkiOptStr('state', state) +
         TkiOptStr('background', TkiEither(background, bg)) +
         TkiOptStr('foreground', TkiEither(foreground, fg)) + TkiKw(pykw));
end;

function Scale.get: Variant;
begin
  Result := TkiValue('', TkEval(path + ' get'));
end;

procedure Scale.set(const value: Variant);
begin
  TkEval(path + ' set ' + TkiNum(value));
end;

constructor Spinbox.Create(master: Widget; const from_: Variant; const &to: Variant; const increment: Variant; const values: Variant; const textvariable: Variant; width: Integer; const command: Variant; const wrap: Variant; const state: AnsiString; const format: AnsiString; const font: Variant; const justify: AnsiString; const background: AnsiString; const foreground: AnsiString; const bg: AnsiString; const fg: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'spinbox';
  TkEval('spinbox ' + path +
         TkiSpinRange(from_, &to) +
         TkiOptAny('increment', increment) +
         TkiOptAny('values', values) +
         TkiOptAny('textvariable', textvariable) +
         TkiOptInt('width', width) +
         TkiOptAny('command', command) +
         TkiOptAny('wrap', wrap) +
         TkiOptStr('state', state) +
         TkiOptStr('format', format) +
         TkiOptFont(font) +
         TkiOptStr('justify', justify) +
         TkiOptStr('background', TkiEither(background, bg)) +
         TkiOptStr('foreground', TkiEither(foreground, fg)) + TkiKw(pykw));
end;

procedure Spinbox.invoke(const element: AnsiString);
begin
  TkEval(path + ' invoke ' + element);
end;

constructor Combobox.Create(master: Widget; const values: Variant; const textvariable: Variant; const state: AnsiString; width: Integer; height: Integer; const postcommand: Variant; const font: Variant; const justify: AnsiString; const style: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'combobox';
  TkEval('ttk::combobox ' + path +
         TkiOptAny('values', values) +
         TkiOptAny('textvariable', textvariable) +
         TkiOptStr('state', state) +
         TkiOptInt('width', width) +
         TkiOptInt('height', height) +
         TkiOptAny('postcommand', postcommand) +
         TkiOptFont(font) +
         TkiOptStr('justify', justify) +
         TkiOptStr('style', style) + TkiKw(pykw));
end;

function Combobox.current: Integer;
begin
  Result := TkiStrInt(TkEval(path + ' current'));
end;

procedure Combobox.current(newindex: Integer);
begin
  TkEval(path + ' current ' + TkiIntStr(newindex));
end;

procedure Combobox.set(const value: Variant);
begin
  TkEval(path + ' set ' + TkQuote(pystr_of(value)));
end;

constructor Message.Create(master: Widget; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'message';
  TkEval('message ' + path + TkiKw(pykw));
end;

constructor Sizegrip.Create(master: Widget; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'sizegrip';
  TkEval('ttk::sizegrip ' + path + TkiKw(pykw));
end;

constructor Menubutton.Create(master: Widget; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'menubutton';
  TkEval(TkiTtk('menubutton ', pykw) + path + TkiKw(pykw));
end;

constructor OptionMenu.Create(master: Widget; const variable: Variant; const value: Variant; values: TPyList; const pykw: TPyDict);
var vn, one, cmd: AnsiString; i, idx: Integer; f: Variant; kw: TPyDict;
begin
  TkiEnsureStarted;
  idx := -1;
  kw := pykw;
  if kw <> nil then
  begin
    f := kw.get('command');
    if pyvartag(f) <> 0 then idx := TkiRegisterRawCallback(f);
    if (kw.count > 1) or ((kw.count = 1) and (pyvartag(f) = 0)) then
      raise TclError.Create('unknown option -' + pystr_of(kw.keylist.at(0)));
  end;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'menubutton';
  vn := TkiVarName(variable);
  fMenu := nil;
  TkEval('menubutton ' + path + ' -textvariable ' + TkQuote(vn) +
         ' -indicatoron 1 -relief raised -anchor c -highlightthickness 2 -menu ' + path + '.menu');
  gTkNextName := 'menu';
  fMenu := Menu.Create(Self, 0);
  TkEval(path + ' configure -menu ' + fMenu.path);
  for i := -1 to values.count - 1 do
  begin
    if i < 0 then one := TkQuote(pystr_of(value)) else one := TkQuote(pystr_of(values.at(i)));
    cmd := 'set ' + TkQuote(vn) + ' ' + one;
    if idx >= 0 then cmd := cmd + '; pxxcb ' + TkiIntStr(idx) + ' ' + one;
    TkEval(fMenu.path + ' add command -label ' + one + ' -command ' + TkQuote(cmd));
  end;
end;


constructor Progressbar.Create(master: Widget; const orient: AnsiString; const length: Variant; const mode: AnsiString; const maximum: Variant; const value: Variant; const variable: Variant; const style: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'progressbar';
  TkEval('ttk::progressbar ' + path +
         TkiOptStr('orient', orient) +
         TkiOptAny('length', length) +
         TkiOptStr('mode', mode) +
         TkiOptAny('maximum', maximum) +
         TkiOptAny('value', value) +
         TkiOptAny('variable', variable) +
         TkiOptStr('style', style) + TkiKw(pykw));
end;

procedure Progressbar.start(interval: Integer);
begin
  TkEval(path + ' start ' + TkiIntStr(interval));
end;

procedure Progressbar.stop;
begin
  TkEval(path + ' stop');
end;

procedure Progressbar.step(amount: Double);
begin
  TkEval(path + ' step ' + TkiNumStr(amount));
end;

constructor Treeview.Create(master: Widget; const columns: Variant; const show: Variant; height: Integer; const selectmode: AnsiString; const displaycolumns: Variant; const padding: Variant; const yscrollcommand: Variant; const xscrollcommand: Variant; const style: AnsiString; const pykw: TPyDict);
begin
  TkiEnsureStarted;
  path := TkiNextPath(Self, master); TkiKeep(Self);
  kind := 'treeview';
  TkEval('ttk::treeview ' + path +
         TkiOptAny('columns', columns) +
         TkiOptAny('show', show) +
         TkiOptInt('height', height) +
         TkiOptStr('selectmode', selectmode) +
         TkiOptAny('displaycolumns', displaycolumns) +
         TkiOptPadding(padding) +
         TkiOptScrollCmd('yscrollcommand', yscrollcommand, 'set') +
         TkiOptScrollCmd('xscrollcommand', xscrollcommand, 'set') +
         TkiOptStr('style', style) + TkiKw(pykw));
end;

function Treeview.insert(const parent, index: Variant; const iid: Variant; const text: Variant; const values: Variant; const open: Variant; const tags: Variant): AnsiString;
var o: AnsiString;
begin
  o := '';
  if pyvartag(iid) in [5, 6] then o := ' -id ' + TkQuote(pystr_of(iid));
  Result := TkEval(path + ' insert ' + TkQuote(pystr_of(parent)) + ' ' + TkQuote(pystr_of(index)) + o +
            TkiOptAny('text', text) + TkiOptAny('values', values) +
            TkiOptAny('open', open) + TkiOptAny('tags', tags));
end;

function Treeview.item(const id: Variant; const option: Variant; const text: Variant; const values: Variant; const open: Variant; const tags: Variant; const image: Variant): Variant;
var c, o: AnsiString;
begin
  c := path + ' item ' + TkQuote(pystr_of(id));
  o := TkiOptAny('text', text) + TkiOptAny('values', values) + TkiOptAny('open', open) + TkiOptAny('tags', tags) + TkiOptAny('image', image);
  Result := pynone;
  if o <> '' then TkEval(c + o)
  else if pyvartag(option) in [5, 6] then
    Result := TkiValue(pystr_of(option), TkEval(c + ' -' + pystr_of(option)))
  else Result := TkiPairs(c, True);
end;

function Treeview.heading(const id: Variant; const option: Variant; const text: Variant; const anchor: Variant; const command: Variant; const image: Variant): Variant;
var c, o: AnsiString;
begin
  c := path + ' heading ' + TkQuote(pystr_of(id));
  o := TkiOptAny('text', text) + TkiOptAny('anchor', anchor) + TkiOptAny('command', command) + TkiOptAny('image', image);
  Result := pynone;
  if o <> '' then TkEval(c + o)
  else if pyvartag(option) in [5, 6] then
    Result := TkiValue(pystr_of(option), TkEval(c + ' -' + pystr_of(option)))
  else Result := TkiPairs(c, True);
end;

function Treeview.column(const id: Variant; const option: Variant; const width: Variant; const minwidth: Variant; const anchor: Variant; const stretch: Variant): Variant;
var c, o: AnsiString;
begin
  c := path + ' column ' + TkQuote(pystr_of(id));
  o := TkiOptAny('width', width) + TkiOptAny('minwidth', minwidth) + TkiOptAny('anchor', anchor) + TkiOptAny('stretch', stretch);
  Result := pynone;
  if o <> '' then TkEval(c + o)
  else if pyvartag(option) in [5, 6] then
    Result := TkiValue(pystr_of(option), TkEval(c + ' -' + pystr_of(option)))
  else Result := TkiPairs(c, True);
end;

procedure Treeview.tag_configure(const tagname: AnsiString; const background: AnsiString; const foreground: AnsiString; const font: Variant);
begin
  TkEval(path + ' tag configure ' + TkQuote(tagname) + TkiOptStr('background', background) +
         TkiOptStr('foreground', foreground) + TkiOptFont(font));
end;

procedure Treeview.tag_bind(const tagname, sequence: AnsiString; const callback: Variant);
begin
  TkiBindCmd(Self, path + ' tag bind ' + TkQuote(tagname), sequence, callback, '');
end;

function Treeview.set(const id: Variant; const column: Variant; const value: Variant): Variant;
var c: AnsiString;
begin
  c := path + ' set ' + TkQuote(pystr_of(id));
  Result := pynone;
  if TkiArg(column) = '' then Result := TkiPairs(c, False)
  else if TkiArg(value) <> '' then TkEval(c + TkiArg(column) + TkiArg(value))
  else Result := TkEval(c + TkiArg(column));
end;

function Treeview.get_children(const item: Variant): TPyList;
begin
  if TkiArg(item) = '' then Result := TkiStrList(path + ' children {}')
  else Result := TkiStrList(path + ' children' + TkiArg(item));
end;

procedure Treeview.delete(items: TPyList);
begin
  TkEval(path + ' delete {' + TkiWordsOf(items) + '}');
end;

procedure Treeview.detach(items: TPyList);
begin
  TkEval(path + ' detach {' + TkiWordsOf(items) + '}');
end;

procedure Treeview.selection_set(items: TPyList);
begin
  TkEval(path + ' selection set {' + TkiWordsOf(items) + '}');
end;

procedure Treeview.selection_add(items: TPyList);
begin
  TkEval(path + ' selection add {' + TkiWordsOf(items) + '}');
end;

procedure Treeview.selection_remove(items: TPyList);
begin
  TkEval(path + ' selection remove {' + TkiWordsOf(items) + '}');
end;

procedure Treeview.selection_toggle(items: TPyList);
begin
  TkEval(path + ' selection toggle {' + TkiWordsOf(items) + '}');
end;

function Treeview.selection: TPyList;
begin
  Result := TkiStrList(path + ' selection');
end;

function Treeview.focus(const item: Variant): AnsiString;
begin
  Result := TkEval(path + ' focus' + TkiArg(item));
end;

procedure Treeview.see(const item: Variant);
begin
  TkEval(path + ' see' + TkiArg(item));
end;

function Treeview.exists(const item: Variant): Boolean;
begin
  Result := TkEval(path + ' exists ' + TkQuote(pystr_of(item))) = '1';
end;

function Treeview.index(const item: Variant): Variant;
begin
  Result := TkiStrInt(TkEval(path + ' index ' + TkQuote(pystr_of(item))));
end;

function Treeview.parent(const item: Variant): AnsiString;
begin
  Result := TkEval(path + ' parent ' + TkQuote(pystr_of(item)));
end;

function Treeview.next(const item: Variant): AnsiString;
begin
  Result := TkEval(path + ' next ' + TkQuote(pystr_of(item)));
end;

function Treeview.prev(const item: Variant): AnsiString;
begin
  Result := TkEval(path + ' prev ' + TkQuote(pystr_of(item)));
end;

procedure Treeview.move(const item, parent, index: Variant);
begin
  TkEval(path + ' move ' + TkQuote(pystr_of(item)) + ' ' + TkQuote(pystr_of(parent)) + ' ' + TkQuote(pystr_of(index)));
end;

function Treeview.identify_row(y: Integer): AnsiString;
begin
  Result := TkEval(path + ' identify row 0 ' + TkiIntStr(y));
end;

function Treeview.identify_column(x: Integer): AnsiString;
begin
  Result := TkEval(path + ' identify column ' + TkiIntStr(x) + ' 0');
end;

function Treeview.identify_region(x, y: Integer): AnsiString;
begin
  Result := TkEval(path + ' identify region ' + TkiIntStr(x) + ' ' + TkiIntStr(y));
end;

procedure Treeview.yview(const args: AnsiString);
begin
  TkEval(path + ' yview ' + args);
end;

procedure Treeview.yview_moveto(fraction: Double);
begin
  TkEval(path + ' yview moveto ' + TkiNumStr(fraction));
end;

procedure Treeview.yview_scroll(n: Integer; const what: AnsiString);
begin
  TkEval(path + ' yview scroll ' + TkiIntStr(n) + ' ' + what);
end;

procedure Treeview.xview(const args: AnsiString);
begin
  TkEval(path + ' xview ' + args);
end;

procedure Treeview.xview_moveto(fraction: Double);
begin
  TkEval(path + ' xview moveto ' + TkiNumStr(fraction));
end;

procedure Treeview.xview_scroll(n: Integer; const what: AnsiString);
begin
  TkEval(path + ' xview scroll ' + TkiIntStr(n) + ' ' + what);
end;


procedure Listbox.insert(const index: Variant; const i1, i2, i3, i4, i5, i6, i7, i8: Variant);
var l: TPyList;
begin
  l := TkiPack(i1, i2, i3, i4, i5, i6, i7, i8);
  insert(index, l);
  l.Free;
end;

procedure Treeview.delete(const i1, i2, i3, i4, i5, i6, i7, i8: Variant);
var l: TPyList;
begin
  l := TkiPack(i1, i2, i3, i4, i5, i6, i7, i8);
  delete(l);
  l.Free;
end;

procedure Treeview.detach(const i1, i2, i3, i4, i5, i6, i7, i8: Variant);
var l: TPyList;
begin
  l := TkiPack(i1, i2, i3, i4, i5, i6, i7, i8);
  detach(l);
  l.Free;
end;

procedure Treeview.selection_set(const i1, i2, i3, i4, i5, i6, i7, i8: Variant);
var l: TPyList;
begin
  l := TkiPack(i1, i2, i3, i4, i5, i6, i7, i8);
  selection_set(l);
  l.Free;
end;

procedure Treeview.selection_add(const i1, i2, i3, i4, i5, i6, i7, i8: Variant);
var l: TPyList;
begin
  l := TkiPack(i1, i2, i3, i4, i5, i6, i7, i8);
  selection_add(l);
  l.Free;
end;

procedure Treeview.selection_remove(const i1, i2, i3, i4, i5, i6, i7, i8: Variant);
var l: TPyList;
begin
  l := TkiPack(i1, i2, i3, i4, i5, i6, i7, i8);
  selection_remove(l);
  l.Free;
end;

procedure Treeview.selection_toggle(const i1, i2, i3, i4, i5, i6, i7, i8: Variant);
var l: TPyList;
begin
  l := TkiPack(i1, i2, i3, i4, i5, i6, i7, i8);
  selection_toggle(l);
  l.Free;
end;

{ ---- tkinter.simpledialog ------------------------------------------------ }

function TkiAsk(const title, prompt: AnsiString; const initialvalue: Variant;
                const show: AnsiString; parent: Widget; kind: Integer): Variant;
var w, v, r, o: AnsiString;
begin
  TkiEnsureStarted;
  w := TkiNextPath(nil, nil);
  v := TkiNextVar;
  if TkiGiven(initialvalue) then o := pystr_of(initialvalue) else o := '';
  TkEval('set ' + v + ' {}');
  TkEval('toplevel ' + w);
  TkEval('wm title ' + w + ' ' + TkQuote(title));
  if parent <> nil then TkEval('wm transient ' + w + ' ' + parent.path);
  TkEval('label ' + w + '.l -justify left -text ' + TkQuote(prompt));
  TkEval('entry ' + w + '.e' + TkiOptStr('show', show));
  TkEval(w + '.e insert 0 ' + TkQuote(o) + '; ' + w + '.e selection range 0 end');
  TkEval('frame ' + w + '.b');
  TkEval('button ' + w + '.b.ok -text OK -width 10 -default active -command {set ' + v + ' ok}');
  TkEval('button ' + w + '.b.no -text Cancel -width 10 -command {set ' + v + ' no}');
  TkEval('pack ' + w + '.b.ok ' + w + '.b.no -side left -padx 5 -pady 5');
  TkEval('pack ' + w + '.l -padx 5 -anchor w; pack ' + w + '.e -padx 5 -fill x; pack ' + w + '.b');
  TkEval('bind ' + w + ' <Return> {set ' + v + ' ok}; bind ' + w + ' <Escape> {set ' + v + ' no}');
  TkEval('wm protocol ' + w + ' WM_DELETE_WINDOW {set ' + v + ' no}');
  TkEval('tkwait visibility ' + w + '; grab set ' + w + '; focus ' + w + '.e');
  repeat
    TkEval('tkwait variable ' + v);
    if TkEval('winfo exists ' + w) <> '1' then begin Result := pynone; Exit; end;
    r := TkEval(w + '.e get');
    if (TkEval('set ' + v) = 'ok') and (kind > 0) and
       ((TkiNumKind(r) = 0) or (TkiNumKind(r) > kind)) then
    begin
      TkEval('bell; ' + w + '.e selection range 0 end');
      Continue;
    end;
    Break;
  until False;
  if TkEval('set ' + v) <> 'ok' then Result := pynone
  else if kind = 1 then Result := pyint_parse(r, 10)
  else if kind = 2 then Result := pyfloat_parse(r)
  else Result := r;
  TkEval('grab release ' + w + '; destroy ' + w);
end;

function askstring(const title, prompt: AnsiString; const initialvalue: Variant;
                   const show: AnsiString; parent: Widget): Variant;
begin
  Result := TkiAsk(title, prompt, initialvalue, show, parent, 0);
end;

function askinteger(const title, prompt: AnsiString; const initialvalue: Variant;
                    parent: Widget): Variant;
begin
  Result := TkiAsk(title, prompt, initialvalue, '', parent, 1);
end;

function askfloat(const title, prompt: AnsiString; const initialvalue: Variant;
                  parent: Widget): Variant;
begin
  Result := TkiAsk(title, prompt, initialvalue, '', parent, 2);
end;

{ ---- widgets by path ------------------------------------------------------ }

{ the path's own parent: `.w1.w2` -> `.w1`, `.w1` -> `.` }
function TkiParentPath(const p: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  if p = '.' then Exit;
  i := Length(p);
  while (i > 1) and (p[i] <> '.') do Dec(i);
  if i <= 1 then Result := '.' else Result := Copy(p, 1, i - 1);
end;

procedure TkiKeep(w: Widget);
var v: Variant; pp: AnsiString;
begin
  if gTkW = nil then gTkW := TPyDict.Create;
  v := w;
  gTkW.store(w.path, v);
  pp := TkiParentPath(w.path);
  if (pp <> '') and (gTkW.indexof(pp) >= 0) then w.master := gTkW.fetch(pp);
end;

procedure TkiForget(const path: AnsiString);
var ks: TPyList; i: Integer; k, pre: AnsiString; none: Variant;
begin
  if gTkW = nil then Exit;
  if path = '.' then pre := '.' else pre := path + '.';
  ks := gTkW.keylist;
  for i := 0 to ks.count - 1 do
  begin
    k := pystr_of(ks.at(i));
    if (k = path) or (Copy(k, 1, Length(pre)) = pre) then none := gTkW.remove(ks.at(i));
  end;
  PXXObjRelease(Pointer(ks));
end;

function TkiWidgetAt(const path: AnsiString): Variant;
{ a widget made here is itself; one Tk made (a menu's clone, a dialog's part)
  gets a Widget of its path }
var w: Widget;
begin
  Result := pynone;
  if path = '' then Exit;
  if (gTkW <> nil) and (gTkW.indexof(path) >= 0) then begin Result := gTkW.fetch(path); Exit; end;
  w := Widget.Create;
  w.path := path;
  w.kind := 'widget';
  Result := w;
  PXXObjRelease(Pointer(w));
end;

function TkiWidget(const path: AnsiString): Widget;
var v: Variant;
begin
  v := TkiWidgetAt(path);
  Result := Widget(pyvarobj(v));
  PXXObjRetain(Pointer(Result));
end;

function TkiWidgets(const paths: AnsiString): TPyList;
var i: Integer; cur: AnsiString;
begin
  Result := TPyList.Create;
  cur := '';
  for i := 1 to Length(paths) + 1 do
    if (i > Length(paths)) or (paths[i] = ' ') then
    begin
      if cur <> '' then Result.append(TkiWidgetAt(cur));
      cur := '';
    end
    else cur := cur + paths[i];
end;

function Widget.nametowidget(const path: Variant): Variant;
begin
  Result := TkiWidgetAt(pystr_of(path));
end;

function Widget.__getitem__(const name: Variant): Variant;
begin
  Result := opts[pystr_of(name)];
end;

procedure Widget.__setitem__(const name, v: Variant);
begin
  SetOpt(pystr_of(name), v);
end;

function Widget.keys: TPyList;
var l: TPyList; i, n: Integer; c: AnsiString;
begin
  Result := TPyList.Create;
  c := path + ' configure';
  n := TkiStrInt(TkEval('llength [' + c + ']'));
  for i := 0 to n - 1 do
    Result.append(Copy(TkEval('lindex [lindex [' + c + '] ' + TkiIntStr(i) + '] 0'), 2, 100));
end;

{ ---- words and answers ----------------------------------------------------- }

{ one argument as one Tcl word }
function TkiWord(const v: Variant): AnsiString;
var o: TObject;
begin
  if pyvartag(v) = 7 then
  begin
    o := TObject(pyvarobj(v));
    if o is Widget then begin Result := Widget(o).path; Exit; end;
    if o is TkiImage then begin Result := TkiImage(o).name; Exit; end;
    if o is TPyList then begin Result := '{' + TkiWordsOf(TPyList(o)) + '}'; Exit; end;
    Result := TkiVarName(v);
    if Result <> '' then Exit;
  end;
  Result := TkiNum(v);
end;

{ ...and one that may be left out }
function TkiArg1(const v: Variant): AnsiString;
begin
  Result := '';
  if pyvartag(v) = 0 then Exit;
  if (pyvartag(v) in [5, 6]) and (pystr_of(v) = #1) then Exit;
  Result := ' ' + TkiWord(v);
end;

function TkiArgs(l: TPyList): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 0 to l.count - 1 do Result := Result + ' ' + TkiWord(l.at(i));
end;

function TkiOrNone(const r: AnsiString): Variant;
begin
  if r = '' then Result := pynone else Result := TkiValue('', r);
end;

{ a Tcl list as a tuple, its numbers as numbers }
function TkiTuple(const cmd: AnsiString): TPyList;
var l: TPyList; i: Integer;
begin
  l := TkiStrList(cmd);
  Result := TPyList.Create;
  Result.FKind := PYSEQ_TUPLE;
  for i := 0 to l.count - 1 do Result.append(TkiValue('', pystr_of(l.at(i))));
  PXXObjRelease(Pointer(l));
end;

function TkiTupleOrNone(const cmd: AnsiString): Variant;
var l: TPyList;
begin
  l := TkiTuple(cmd);
  if l.count = 0 then Result := pynone else Result := l;
  PXXObjRelease(Pointer(l));
end;

{ what a geometry manager says of a widget: `in` is the widget itself }
function TkiInfo(const cmd: AnsiString): Variant;
var d: TPyDict; k: AnsiString;
begin
  Result := TkiPairs(cmd, True);
  d := TPyDict(pyvarobj(Result));
  k := 'in';
  if d.indexof(k) >= 0 then d.store(k, TkiWidgetAt(pystr_of(d.fetch(k))));
end;


{ ---- methods with more to them than one Tk command ------------------------ }

function getint(const s: Variant): Int64;
begin
  if pyvartag(s) in [5, 6] then Result := pystr_to_int(pystr_of(s)) else Result := pyvar_to_int(s);
end;

function getdouble(const s: Variant): Double;
begin
  if pyvartag(s) in [5, 6] then Result := pyfloat_parse(pystr_of(s)) else Result := pyvar_to_float(s);
end;

function getboolean(const s: Variant): Boolean;
begin
  if not (pyvartag(s) in [5, 6]) then begin Result := pyvar_to_bool(s); Exit; end;
  TkiEnsureStarted;
  if TkEvalRaw('string is boolean -strict ' + TkQuote(pystr_of(s))) <> '1' then
    raise ValueError.Create('invalid literal for getboolean()');
  Result := TkEval('string is true ' + TkQuote(pystr_of(s))) = '1';
end;

function Widget.getint(const s: Variant): Int64;
begin
  Result := tkinter.getint(s);
end;

function Widget.getdouble(const s: Variant): Double;
begin
  Result := tkinter.getdouble(s);
end;

function Widget.getboolean(const s: Variant): Boolean;
begin
  Result := tkinter.getboolean(s);
end;

function Widget.bindtags(const tagList: Variant): Variant;
begin
  if (pyvartag(tagList) = 7) and (TObject(pyvarobj(tagList)) is TPyList) then
  begin
    TkEval('bindtags ' + path + ' {' + TkiWordsOf(TPyList(pyvarobj(tagList))) + '}');
    Result := pynone;
  end
  else Result := TkiStrList('bindtags ' + path);
end;

function Widget.bind_class(const className: AnsiString; const sequence: Variant; const func: Variant; const add: Variant): Variant;
var idx: Integer; op: AnsiString;
begin
  if pyvartag(sequence) = 0 then
  begin
    Result := TkiStrList('bind ' + TkQuote(className));
    Exit;
  end;
  if pyvartag(func) = 0 then
  begin
    Result := TkEval('bind ' + TkQuote(className) + ' ' + pystr_of(sequence));
    Exit;
  end;
  idx := TkiRegisterCallback(func);
  op := '';
  if (pyvartag(add) <> 0) and pyvar_to_bool(add) then op := '+';
  TkEval('bind ' + TkQuote(className) + ' ' + pystr_of(sequence) + ' {' + op + TkiCbScript(idx) + '}');
  Result := pynone;
end;

{ `w.instate(["disabled"])`; with a callback, call it when that holds }
function Widget.instate(const statespec: Variant): Boolean;
begin
  Result := pyvar_to_bool(instate(statespec, pynone, nil));
end;

function Widget.instate(const statespec: Variant; const callback: Variant; args: TPyList): Variant;
var ok: Boolean; w: AnsiString; nk, nv: TPyList;
begin
  if (pyvartag(statespec) = 7) and (TObject(pyvarobj(statespec)) is TPyList) then
    w := '{' + TkiWordsOf(TPyList(pyvarobj(statespec))) + '}'
  else w := TkQuote(pystr_of(statespec));
  ok := TkEval(path + ' instate ' + w) = '1';
  if ok and (args <> nil) then
  begin
    nk := TPyList.Create; nv := TPyList.Create;
    Result := pyvar_callv_kw_star(callback, args, nk, nv);
    PXXObjRelease(Pointer(nk)); PXXObjRelease(Pointer(nv));
  end
  else Result := ok;
end;

function Widget.after_info(const id: Variant): TPyList;
begin
  if pyvartag(id) = 0 then Result := TkiStrList('after info')
  else Result := TkiStrList('after info ' + pystr_of(id));
end;

{ propagate() asks, propagate(flag) sets }
function TkiPropagate(const how: AnsiString; w: Widget; const flag: Variant): Variant;
begin
  Result := pynone;
  if (pyvartag(flag) in [5, 6]) and (pystr_of(flag) = #1) then
  begin
    { CPython's answer for no is None }
    if TkEval(how + ' propagate ' + w.path) = '1' then Result := True;
  end
  else
    TkEval(how + ' propagate ' + w.path + TkiArg1(flag));
end;

function Widget.propagate(const flag: Variant): Variant;
begin
  Result := TkiPropagate('pack', Self, flag);
end;

function Widget.pack_propagate(const flag: Variant): Variant;
begin
  Result := TkiPropagate('pack', Self, flag);
end;

function Widget.grid_propagate(const flag: Variant): Variant;
begin
  Result := TkiPropagate('grid', Self, flag);
end;

{ An application's own report_callback_exception, set on the root or a method of
  its class, takes the error; Tk does not declare one, so either is found. }
procedure TkiReportCallbackError(e: BaseException);
var w: Widget; f, none, ev, cls: Variant; m: AnsiString;
begin
  w := TkiWidget('.');
  PyObjAsVar(TObject(e), ev);
  if (w <> nil) and pydynattr_hasattr(Pointer(w), 'report_callback_exception') then
  begin
    cls := pytype_of_v(ev);
    none := pynone;
    f := pydynattr_get(Pointer(w), 'report_callback_exception');
    pyvar_callv3(f, cls, ev, none);
    Exit;
  end;
  m := e.Message;
  if m <> '' then m := ': ' + m;
  pystderr_write('Exception in Tkinter callback'#10'Traceback (most recent call last):'#10 +
                 e.ClassName + m + #10);
end;

{ the pieces of text, tags and marks between two places }
function Text.dump(const index1: Variant; const index2: Variant; const command: Variant; const pykw: TPyDict): Variant;
var l, t, r: TPyList; ks: TPyList; i: Integer; w: AnsiString;
begin
  w := '';
  if pykw <> nil then
  begin
    ks := pykw.keylist;
    for i := 0 to ks.count - 1 do
      if pyvar_to_bool(pykw.get(ks.at(i))) then w := w + ' -' + pystr_of(ks.at(i));
    PXXObjRelease(Pointer(ks));
  end;
  if w = '' then w := ' -all';
  w := path + ' dump' + w + ' ' + TkiWord(index1);
  if pyvartag(index2) <> 0 then w := w + ' ' + TkiWord(index2);
  l := TkiStrList(w);
  r := TPyList.Create;
  i := 0;
  while i + 2 < l.count do
  begin
    if pyvartag(command) <> 0 then
      pyvar_callv3(command, l.at(i), l.at(i + 1), l.at(i + 2))
    else
    begin
      t := TPyList.Create;
      t.FKind := PYSEQ_TUPLE;
      t.append(l.at(i)); t.append(l.at(i + 1)); t.append(l.at(i + 2));
      r.append(t);
      PXXObjRelease(Pointer(t));
    end;
    i := i + 3;
  end;
  PXXObjRelease(Pointer(l));
  if pyvartag(command) <> 0 then
  begin
    PXXObjRelease(Pointer(r));
    Result := pynone;
  end
  else begin Result := r; PXXObjRelease(Pointer(r)); end;
end;

{ how much there is between two places: characters, or what the options say.
  One count of nothing is None }
function Text.count(const index1, index2: Variant; options: TPyList): Variant;
var w: AnsiString; i: Integer; r: TPyList;
begin
  w := path + ' count';
  for i := 0 to options.count - 1 do w := w + ' -' + pystr_of(options.at(i));
  r := TkiTuple(w + ' ' + TkiWord(index1) + ' ' + TkiWord(index2));
  if (r.count = 1) and (pyvar_to_int(r.at(0)) = 0) then Result := pynone
  else Result := r;
  PXXObjRelease(Pointer(r));
end;

function Text.debug(const flag: Variant): Variant;
begin
  Result := pynone;
  if pyvartag(flag) = 0 then Result := TkEval(path + ' debug') = '1'
  else TkEval(path + ' debug' + TkiArg1(flag));
end;

{ ---- ttk.Style: layouts and themes ---------------------------------------- }

{ [("Label.border", {"sticky": "nswe", "children": [...]}), ...] as Tk wants it }
function TkiLayoutWords(const spec: Variant): AnsiString;
var l, pair, ks: TPyList; d: TPyDict; i, k: Integer; o: Variant; n: AnsiString;
begin
  Result := '';
  if (pyvartag(spec) <> 7) or not (TObject(pyvarobj(spec)) is TPyList) then Exit;
  l := TPyList(pyvarobj(spec));
  for i := 0 to l.count - 1 do
  begin
    pair := pylist_v(l.at(i));
    if i > 0 then Result := Result + ' ';
    Result := Result + pystr_of(pair.at(0));
    if pair.count > 1 then
    begin
      o := pair.at(1);
      if (pyvartag(o) = 7) and (TObject(pyvarobj(o)) is TPyDict) then
      begin
        d := TPyDict(pyvarobj(o));
        ks := d.keylist;
        for k := 0 to ks.count - 1 do
        begin
          n := pystr_of(ks.at(k));
          if n = 'children' then
            Result := Result + ' -children {' + TkiLayoutWords(d.get(ks.at(k))) + '}'
          else Result := Result + ' -' + n + ' ' + TkiWord(d.get(ks.at(k)));
        end;
        PXXObjRelease(Pointer(ks));
      end;
    end;
    PXXObjRelease(Pointer(pair));
  end;
end;

{ and back }
function TkiLayoutOf(const cmd: AnsiString): TPyList;
var w, t: TPyList; d: TPyDict; i: Integer; k: AnsiString;
begin
  Result := TPyList.Create;
  w := TkiStrList(cmd);
  i := 0;
  while i < w.count do
  begin
    t := TPyList.Create;
    t.FKind := PYSEQ_TUPLE;
    t.append(w.at(i));
    Inc(i);
    d := TPyDict.Create;
    while (i + 1 < w.count) and (Copy(pystr_of(w.at(i)), 1, 1) = '-') do
    begin
      k := pystr_of(w.at(i));
      k := Copy(k, 2, Length(k) - 1);
      if k = 'children' then d.setitem(k, TkiLayoutOf('list ' + pystr_of(w.at(i + 1))))
      else d.setitem(k, TkiValue(k, pystr_of(w.at(i + 1))));
      i := i + 2;
    end;
    t.append(d);
    Result.append(t);
    PXXObjRelease(Pointer(d)); PXXObjRelease(Pointer(t));
  end;
  PXXObjRelease(Pointer(w));
end;

function Style.layout(const style: AnsiString; const layoutspec: Variant): Variant;
var w: AnsiString;
begin
  TkiEnsureStarted;
  if pyvartag(layoutspec) = 0 then begin Result := TkiLayoutOf('ttk::style layout ' + TkQuote(style)); Exit; end;
  w := TkiLayoutWords(layoutspec);
  if w = '' then w := 'null -sticky {}';
  TkEval('ttk::style layout ' + TkQuote(style) + ' {' + w + '}');
  Result := pynone;
end;

procedure TkiThemeSettings(st: Style; const settings: Variant);
var d, o: TPyDict; ks: TPyList; i: Integer; n: AnsiString; v: Variant;
begin
  if (pyvartag(settings) <> 7) or not (TObject(pyvarobj(settings)) is TPyDict) then Exit;
  d := TPyDict(pyvarobj(settings));
  ks := d.keylist;
  for i := 0 to ks.count - 1 do
  begin
    n := pystr_of(ks.at(i));
    v := d.get(ks.at(i));
    if (pyvartag(v) <> 7) or not (TObject(pyvarobj(v)) is TPyDict) then Continue;
    o := TPyDict(pyvarobj(v));
    if o.indexof('configure') >= 0 then TkiStyleSet(n, pydict_v(o.get('configure')));
    if o.indexof('map') >= 0 then TkiStyleMap(n, pydict_v(o.get('map')));
    if o.indexof('layout') >= 0 then st.layout(n, o.get('layout'));
  end;
  PXXObjRelease(Pointer(ks));
end;

{ the settings belong to the named theme: make it current while they are made }
procedure Style.theme_settings(const themename: AnsiString; const settings: Variant);
var was: AnsiString;
begin
  was := TkEval('ttk::style theme use');
  TkEval('ttk::style theme use ' + TkQuote(themename));
  try
    TkiThemeSettings(Self, settings);
  finally
    TkEval('ttk::style theme use ' + TkQuote(was));
  end;
end;

procedure Style.theme_create(const themename: AnsiString; const parent: Variant; const settings: Variant);
var w: AnsiString;
begin
  w := '';
  if pyvartag(parent) <> 0 then w := ' -parent ' + TkQuote(pystr_of(parent));
  TkEval('ttk::style theme create ' + TkQuote(themename) + w);
  if pyvartag(settings) <> 0 then theme_settings(themename, settings);
end;

function Widget.__str__: AnsiString;
begin
  Result := path;
end;

{ ---- one Tk command each ------------------------------------------------- }

procedure Widget.place(const pykw: TPyDict);
begin
  TkEval('place configure ' + path + TkiKw(pykw));
end;

procedure Widget.place_configure(const pykw: TPyDict);
begin
  TkEval('place configure ' + path + TkiKw(pykw));
end;

procedure Widget.place_forget;
begin
  TkEval('place forget ' + path);
end;

function Widget.place_info: Variant;
begin
  Result := TkiInfo('place info ' + path);
end;

function Widget.place_slaves: TPyList;
begin
  Result := TkiWidgets(TkEval('place slaves ' + path));
end;

procedure Widget.pack_configure(const pykw: TPyDict);
begin
  TkEval('pack configure ' + path + TkiKw(pykw));
end;

procedure Widget.grid_configure(const pykw: TPyDict);
begin
  TkEval('grid configure ' + path + TkiKw(pykw));
end;

function Widget.pack_info: Variant;
begin
  Result := TkiInfo('pack info ' + path);
end;

function Widget.grid_info: Variant;
begin
  Result := TkiInfo('grid info ' + path);
end;

function Widget.pack_slaves: TPyList;
begin
  Result := TkiWidgets(TkEval('pack slaves ' + path));
end;

procedure Widget.grid_remove;
begin
  TkEval('grid remove ' + path);
end;

function Widget.grid_size: TPyList;
begin
  Result := TkiTuple('grid size ' + path);
end;

function Widget.grid_bbox(const column: Variant; const row: Variant; const col2: Variant; const row2: Variant): TPyList;
begin
  Result := TkiTuple('grid bbox ' + path + TkiArg1(column) + TkiArg1(row) + TkiArg1(col2) + TkiArg1(row2));
end;

function Widget.grid_location(const x: Variant; const y: Variant): TPyList;
begin
  Result := TkiTuple('grid location ' + path + ' ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Widget.grid_anchor(const anchor: Variant);
begin
  TkEval('grid anchor ' + path + TkiArg1(anchor));
end;

function Widget.grid_slaves(const pykw: TPyDict): TPyList;
begin
  Result := TkiWidgets(TkEval('grid slaves ' + path + TkiKw(pykw)));
end;

procedure Widget.grab_set;
begin
  TkEval('grab set ' + path);
end;

procedure Widget.grab_set_global;
begin
  TkEval('grab set -global ' + path);
end;

procedure Widget.grab_release;
begin
  TkEval('grab release ' + path);
end;

function Widget.grab_current: Variant;
begin
  Result := TkiWidgetAt(TkEval('grab current ' + path));
end;

function Widget.grab_status: Variant;
begin
  Result := TkiValue('', TkEval('grab status ' + path));
end;

procedure Widget.transient(const master: Variant);
begin
  TkEval('wm transient ' + path + TkiArg1(master));
end;

procedure Widget.wm_transient(const master: Variant);
begin
  TkEval('wm transient ' + path + TkiArg1(master));
end;

function Widget.wm_aspect(const a: Variant; const b: Variant; const c: Variant; const d: Variant): TPyList;
begin
  Result := TkiTuple('wm aspect ' + path + TkiArg1(a) + TkiArg1(b) + TkiArg1(c) + TkiArg1(d));
end;

function Widget.aspect(const a: Variant; const b: Variant; const c: Variant; const d: Variant): TPyList;
begin
  Result := TkiTuple('wm aspect ' + path + TkiArg1(a) + TkiArg1(b) + TkiArg1(c) + TkiArg1(d));
end;

function Widget.iconbitmap(const bitmap: Variant): AnsiString;
begin
  Result := TkEval('wm iconbitmap ' + path + TkiArg1(bitmap));
end;

function Widget.wm_iconbitmap(const bitmap: Variant): AnsiString;
begin
  Result := TkEval('wm iconbitmap ' + path + TkiArg1(bitmap));
end;

function Widget.iconname(const newName: Variant): AnsiString;
begin
  Result := TkEval('wm iconname ' + path + TkiArg1(newName));
end;

procedure Widget.group(const w: Variant);
begin
  TkEval('wm group ' + path + TkiArg1(w));
end;

procedure Widget.wm_deiconify;
begin
  TkEval('wm deiconify ' + path);
end;

procedure Widget.wm_iconify;
begin
  TkEval('wm iconify ' + path);
end;

procedure Widget.wm_withdraw;
begin
  TkEval('wm withdraw ' + path);
end;

function Widget.wm_state(const newstate: Variant): AnsiString;
begin
  Result := TkEval('wm state ' + path + TkiArg1(newstate));
end;

function Widget.wm_minsize(const width: Variant; const height: Variant): TPyList;
begin
  Result := TkiTuple('wm minsize ' + path + TkiArg1(width) + TkiArg1(height));
end;

function Widget.wm_maxsize(const width: Variant; const height: Variant): TPyList;
begin
  Result := TkiTuple('wm maxsize ' + path + TkiArg1(width) + TkiArg1(height));
end;

function Widget.minsize: TPyList;
begin
  Result := TkiTuple('wm minsize ' + path);
end;

function Widget.maxsize: TPyList;
begin
  Result := TkiTuple('wm maxsize ' + path);
end;

procedure Widget.wm_overrideredirect(const flag: Variant);
begin
  TkEval('wm overrideredirect ' + path + ' ' + TkiWord(flag));
end;

function Widget.wm_attributes(args: TPyList): Variant;
begin
  Result := TkiValue('', TkEval('wm attributes ' + path + TkiArgs(args)));
end;

function Widget.wait_variable(const name: Variant): Variant;
begin
  Result := TkiValue('', TkEval('vwait ' + TkiWord(name)));
end;

function Widget.waitvar(const name: Variant): Variant;
begin
  Result := TkiValue('', TkEval('vwait ' + TkiWord(name)));
end;

procedure Widget.wait_visibility;
begin
  TkEval('tkwait visibility ' + path);
end;

function Widget.focus_displayof: Variant;
begin
  Result := TkiWidgetAt(TkEval('focus -displayof ' + path));
end;

function Widget.focus_lastfor: Variant;
begin
  Result := TkiWidgetAt(TkEval('focus -lastfor ' + path));
end;

function Widget.tk_focusNext: Variant;
begin
  Result := TkiWidgetAt(TkEval('tk_focusNext ' + path));
end;

function Widget.tk_focusPrev: Variant;
begin
  Result := TkiWidgetAt(TkEval('tk_focusPrev ' + path));
end;

function Widget.winfo_containing(const x: Variant; const y: Variant): Variant;
begin
  Result := TkiWidgetAt(TkEval('winfo containing ' + TkiWord(x) + ' ' + TkiWord(y)));
end;

function Widget.winfo_id: Integer;
begin
  Result := TkiStrInt(TkEval('expr [winfo id ' + path + ']'));
end;

function Widget.winfo_pointerxy: TPyList;
begin
  Result := TkiTuple('winfo pointerxy ' + path);
end;

function Widget.winfo_screen: AnsiString;
begin
  Result := TkEval('winfo screen ' + path);
end;

function Widget.winfo_cells: Integer;
begin
  Result := TkiStrInt(TkEval('winfo cells ' + path));
end;

function Widget.winfo_visual: AnsiString;
begin
  Result := TkEval('winfo visual ' + path);
end;

function Widget.winfo_screendepth: Integer;
begin
  Result := TkiStrInt(TkEval('winfo screendepth ' + path));
end;

function Widget.winfo_screencells: Integer;
begin
  Result := TkiStrInt(TkEval('winfo screencells ' + path));
end;

function Widget.winfo_screenvisual: AnsiString;
begin
  Result := TkEval('winfo screenvisual ' + path);
end;

function Widget.winfo_screenmmwidth: Integer;
begin
  Result := TkiStrInt(TkEval('winfo screenmmwidth ' + path));
end;

function Widget.winfo_screenmmheight: Integer;
begin
  Result := TkiStrInt(TkEval('winfo screenmmheight ' + path));
end;

function Widget.winfo_vrootx: Integer;
begin
  Result := TkiStrInt(TkEval('winfo vrootx ' + path));
end;

function Widget.winfo_vrooty: Integer;
begin
  Result := TkiStrInt(TkEval('winfo vrooty ' + path));
end;

function Widget.winfo_vrootwidth: Integer;
begin
  Result := TkiStrInt(TkEval('winfo vrootwidth ' + path));
end;

function Widget.winfo_vrootheight: Integer;
begin
  Result := TkiStrInt(TkEval('winfo vrootheight ' + path));
end;

function Widget.winfo_server: AnsiString;
begin
  Result := TkEval('winfo server ' + path);
end;

function Widget.winfo_pathname(const id: Variant): AnsiString;
begin
  Result := TkEval('winfo pathname ' + TkiWord(id));
end;

function Widget.winfo_atom(const name: Variant): Integer;
begin
  Result := TkiStrInt(TkEval('winfo atom ' + TkiWord(name)));
end;

function Widget.winfo_atomname(const id: Variant): AnsiString;
begin
  Result := TkEval('winfo atomname ' + TkiWord(id));
end;

function Widget.info_patchlevel_: AnsiString;
begin
  Result := TkEval('info patchlevel');
end;

function Widget.getvar(const name: Variant): Variant;
begin
  Result := TkiValue('', TkEval('set ' + TkiWord(name)));
end;

procedure Widget.setvar(const name: Variant; const value: Variant);
begin
  TkEval('set ' + TkiWord(name) + ' ' + TkiWord(value));
end;

procedure Widget.option_add(const pattern: Variant; const value: Variant; const priority: Variant);
begin
  TkEval('option add ' + TkiWord(pattern) + ' ' + TkiWord(value) + TkiArg1(priority));
end;

procedure Widget.option_clear;
begin
  TkEval('option clear');
end;

function Widget.option_get(const name: Variant; const className: Variant): AnsiString;
begin
  Result := TkEval('option get ' + path + ' ' + TkiWord(name) + ' ' + TkiWord(className));
end;

procedure Widget.option_readfile(const fileName: Variant; const priority: Variant);
begin
  TkEval('option readfile ' + TkiWord(fileName) + TkiArg1(priority));
end;

procedure Widget.event_add(const virtual: Variant; sequences: TPyList);
begin
  TkEval('event add ' + TkiWord(virtual) + TkiArgs(sequences));
end;

procedure Widget.event_delete(const virtual: Variant; sequences: TPyList);
begin
  TkEval('event delete ' + TkiWord(virtual) + TkiArgs(sequences));
end;

function Widget.event_info(const virtual: Variant): TPyList;
begin
  Result := TkiTuple('event info' + TkiArg1(virtual));
end;

procedure Widget.unbind_class(const className: Variant; const sequence: Variant);
begin
  TkEval('bind ' + TkiWord(className) + ' ' + TkiWord(sequence) + ' {}');
end;

function Widget.image_names: TPyList;
begin
  Result := TkiTuple('image names');
end;

function Widget.image_types: TPyList;
begin
  Result := TkiTuple('image types');
end;

procedure Widget.tk_setPalette(args: TPyList);
begin
  TkEval('tk_setPalette' + TkiArgs(args));
end;

function Widget.bbox(const column: Variant; const row: Variant; const col2: Variant; const row2: Variant): TPyList;
begin
  Result := TkiTuple('grid bbox ' + path + TkiArg1(column) + TkiArg1(row) + TkiArg1(col2) + TkiArg1(row2));
end;

procedure Widget.selection_clear;
begin
  TkEval('selection clear -displayof ' + path);
end;

procedure Widget.selection_own;
begin
  TkEval('selection own ' + path);
end;

procedure PanedWindow.remove(const child: Variant);
begin
  TkEval(path + ' forget ' + TkiWord(child));
end;

procedure PanedWindow.forget(const child: Variant);
begin
  TkEval(path + ' forget ' + TkiWord(child));
end;

procedure PanedWindow.insert(const pos: Variant; const child: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(pos) + ' ' + TkiWord(child) + TkiKw(pykw));
end;

function PanedWindow.panes: TPyList;
begin
  Result := TkiTuple(path + ' panes');
end;

procedure Notebook.insert(const pos: Variant; const child: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(pos) + ' ' + TkiWord(child) + TkiKw(pykw));
end;

procedure Notebook.hide(const tab_id: Variant);
begin
  TkEval(path + ' hide ' + TkiWord(tab_id));
end;

function Notebook.identify(const x: Variant; const y: Variant): AnsiString;
begin
  Result := TkEval(path + ' identify ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Notebook.enable_traversal;
begin
  TkEval('ttk::notebook::enableTraversal ' + path);
end;

procedure Menu.add(const itemType: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' add ' + TkiWord(itemType) + TkiKw(pykw));
end;

procedure Menu.add_checkbutton(const pykw: TPyDict);
begin
  TkEval(path + ' add checkbutton' + TkiKw(pykw));
end;

procedure Menu.add_radiobutton(const pykw: TPyDict);
begin
  TkEval(path + ' add radiobutton' + TkiKw(pykw));
end;

procedure Menu.insert(const index: Variant; const itemType: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(index) + ' ' + TkiWord(itemType) + TkiKw(pykw));
end;

procedure Menu.insert_command(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(index) + ' command' + TkiKw(pykw));
end;

procedure Menu.insert_checkbutton(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(index) + ' checkbutton' + TkiKw(pykw));
end;

procedure Menu.insert_radiobutton(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(index) + ' radiobutton' + TkiKw(pykw));
end;

procedure Menu.insert_cascade(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(index) + ' cascade' + TkiKw(pykw));
end;

procedure Menu.insert_separator(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' insert ' + TkiWord(index) + ' separator' + TkiKw(pykw));
end;

function Menu.entrycget(const index: Variant; const option: Variant): Variant;
begin
  Result := TkiValue('', TkEval(path + ' entrycget ' + TkiWord(index) + ' -' + pystr_of(option)));
end;

function Menu.index(const idx: Variant): Variant;
begin
  Result := TkiOrNone(TkEval(path + ' index ' + TkiWord(idx)));
end;

procedure Menu.activate(const index: Variant);
begin
  TkEval(path + ' activate ' + TkiWord(index));
end;

procedure Menu.unpost;
begin
  TkEval(path + ' unpost');
end;

function Menu.&type(const index: Variant): AnsiString;
begin
  Result := TkEval(path + ' type ' + TkiWord(index));
end;

function Menu.xposition(const index: Variant): Integer;
begin
  Result := TkiStrInt(TkEval(path + ' xposition ' + TkiWord(index)));
end;

function Menu.yposition(const index: Variant): Integer;
begin
  Result := TkiStrInt(TkEval(path + ' yposition ' + TkiWord(index)));
end;

function Text.dlineinfo(const index: Variant): Variant;
begin
  Result := TkiTupleOrNone(path + ' dlineinfo ' + TkiWord(index));
end;

function Text.edit(args: TPyList): Variant;
begin
  Result := TkiValue('', TkEval(path + ' edit' + TkiArgs(args)));
end;

function Text.tag_cget(const tagName: Variant; const option: Variant): Variant;
begin
  Result := TkiValue('', TkEval(path + ' tag cget ' + TkiWord(tagName) + ' -' + pystr_of(option)));
end;

procedure Text.tag_config(const tagName: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' tag configure ' + TkiWord(tagName) + TkiKw(pykw));
end;

function Text.mark_next(const index: Variant): Variant;
begin
  Result := TkiOrNone(TkEval(path + ' mark next ' + TkiWord(index)));
end;

function Text.mark_previous(const index: Variant): Variant;
begin
  Result := TkiOrNone(TkEval(path + ' mark previous ' + TkiWord(index)));
end;

function Text.image_create(const index: Variant; const pykw: TPyDict): AnsiString;
begin
  Result := TkEval(path + ' image create ' + TkiWord(index) + TkiKw(pykw));
end;

function Text.image_cget(const index: Variant; const option: Variant): Variant;
begin
  Result := TkiValue('', TkEval(path + ' image cget ' + TkiWord(index) + ' -' + pystr_of(option)));
end;

procedure Text.image_configure(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' image configure ' + TkiWord(index) + TkiKw(pykw));
end;

function Text.image_names: TPyList;
begin
  Result := TkiTuple(path + ' image names');
end;

function Text.window_cget(const index: Variant; const option: Variant): Variant;
begin
  Result := TkiValue('', TkEval(path + ' window cget ' + TkiWord(index) + ' -' + pystr_of(option)));
end;

procedure Text.window_configure(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' window configure ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Text.window_config(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' window configure ' + TkiWord(index) + TkiKw(pykw));
end;

function Text.window_names: TPyList;
begin
  Result := TkiTuple(path + ' window names');
end;

procedure Text.xview_moveto(const fraction: Variant);
begin
  TkEval(path + ' xview moveto ' + TkiWord(fraction));
end;

procedure Text.xview_scroll(const number: Variant; const what: Variant);
begin
  TkEval(path + ' xview scroll ' + TkiWord(number) + ' ' + TkiWord(what));
end;

procedure Text.scan_mark(const x: Variant; const y: Variant);
begin
  TkEval(path + ' scan mark ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Text.scan_dragto(const x: Variant; const y: Variant);
begin
  TkEval(path + ' scan dragto ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Text.peer_create(const newPathName: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' peer create ' + TkiWord(newPathName) + TkiKw(pykw));
end;

function Text.peer_names: TPyList;
begin
  Result := TkiTuple(path + ' peer names');
end;




procedure Canvas.addtag(args: TPyList);
begin
  TkEval(path + ' addtag' + TkiArgs(args));
end;

procedure Canvas.addtag_above(const newtag: Variant; const tagOrId: Variant);
begin
  TkEval(path + ' addtag ' + TkiWord(newtag) + ' above ' + TkiWord(tagOrId));
end;

procedure Canvas.addtag_below(const newtag: Variant; const tagOrId: Variant);
begin
  TkEval(path + ' addtag ' + TkiWord(newtag) + ' below ' + TkiWord(tagOrId));
end;

procedure Canvas.addtag_all(const newtag: Variant);
begin
  TkEval(path + ' addtag ' + TkiWord(newtag) + ' all');
end;

procedure Canvas.addtag_closest(const newtag: Variant; const x: Variant; const y: Variant; const halo: Variant; const start: Variant);
begin
  TkEval(path + ' addtag ' + TkiWord(newtag) + ' closest ' + TkiWord(x) + ' ' + TkiWord(y) + TkiArg1(halo) + TkiArg1(start));
end;

procedure Canvas.addtag_enclosed(const newtag: Variant; const x1: Variant; const y1: Variant; const x2: Variant; const y2: Variant);
begin
  TkEval(path + ' addtag ' + TkiWord(newtag) + ' enclosed ' + TkiWord(x1) + ' ' + TkiWord(y1) + ' ' + TkiWord(x2) + ' ' + TkiWord(y2));
end;

procedure Canvas.addtag_overlapping(const newtag: Variant; const x1: Variant; const y1: Variant; const x2: Variant; const y2: Variant);
begin
  TkEval(path + ' addtag ' + TkiWord(newtag) + ' overlapping ' + TkiWord(x1) + ' ' + TkiWord(y1) + ' ' + TkiWord(x2) + ' ' + TkiWord(y2));
end;

function Canvas.create_bitmap(const x: Variant; const y: Variant; const pykw: TPyDict): Integer;
begin
  Result := TkiStrInt(TkEval(path + ' create bitmap ' + TkiWord(x) + ' ' + TkiWord(y) + TkiKw(pykw)));
end;

procedure Canvas.dchars(const tagOrId: Variant; const first: Variant; const last: Variant);
begin
  TkEval(path + ' dchars ' + TkiWord(tagOrId) + ' ' + TkiWord(first) + TkiArg1(last));
end;

function Canvas.find(args: TPyList): TPyList;
begin
  Result := TkiTuple(path + ' find' + TkiArgs(args));
end;

function Canvas.focus(const tagOrId: Variant): Variant;
begin
  Result := TkiValue('', TkEval(path + ' focus ' + TkiWord(tagOrId)));
end;

procedure Canvas.icursor(const tagOrId: Variant; const index: Variant);
begin
  TkEval(path + ' icursor ' + TkiWord(tagOrId) + ' ' + TkiWord(index));
end;

function Canvas.index(const tagOrId: Variant; const idx: Variant): Variant;
begin
  Result := TkiStrInt(TkEval(path + ' index ' + TkiWord(tagOrId) + ' ' + TkiWord(idx)));
end;

procedure Canvas.insert(const tagOrId: Variant; const beforeThis: Variant; const text: Variant);
begin
  TkEval(path + ' insert ' + TkiWord(tagOrId) + ' ' + TkiWord(beforeThis) + ' ' + TkiWord(text));
end;

function Canvas.postscript(const pykw: TPyDict): Variant;
begin
  Result := TkiValue('', TkEval(path + ' postscript' + TkiKw(pykw)));
end;

procedure Canvas.scan_mark(const x: Variant; const y: Variant);
begin
  TkEval(path + ' scan mark ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Canvas.scan_dragto(const x: Variant; const y: Variant; const gain: Variant);
begin
  TkEval(path + ' scan dragto ' + TkiWord(x) + ' ' + TkiWord(y) + TkiArg1(gain));
end;

procedure Canvas.select_adjust(const tagOrId: Variant; const index: Variant);
begin
  TkEval(path + ' select adjust ' + TkiWord(tagOrId) + ' ' + TkiWord(index));
end;

procedure Canvas.select_clear;
begin
  TkEval(path + ' select clear');
end;

procedure Canvas.select_from(const tagOrId: Variant; const index: Variant);
begin
  TkEval(path + ' select from ' + TkiWord(tagOrId) + ' ' + TkiWord(index));
end;

function Canvas.select_item: Variant;
begin
  Result := TkiOrNone(TkEval(path + ' select item'));
end;

procedure Canvas.select_to(const tagOrId: Variant; const index: Variant);
begin
  TkEval(path + ' select to ' + TkiWord(tagOrId) + ' ' + TkiWord(index));
end;

function Scrollbar.activate(const index: Variant): AnsiString;
begin
  Result := TkEval(path + ' activate' + TkiArg1(index));
end;

function Scrollbar.delta(const deltax: Variant; const deltay: Variant): Double;
begin
  Result := pyfloat_parse(TkEval(path + ' delta ' + TkiWord(deltax) + ' ' + TkiWord(deltay)));
end;

function Scrollbar.fraction(const x: Variant; const y: Variant): Double;
begin
  Result := pyfloat_parse(TkEval(path + ' fraction ' + TkiWord(x) + ' ' + TkiWord(y)));
end;

function Scrollbar.identify(const x: Variant; const y: Variant): AnsiString;
begin
  Result := TkEval(path + ' identify ' + TkiWord(x) + ' ' + TkiWord(y));
end;

function Scrollbar.get: TPyList;
begin
  Result := TkiTuple(path + ' get');
end;

procedure Entry.scan_mark(const x: Variant);
begin
  TkEval(path + ' scan mark ' + TkiWord(x));
end;

procedure Entry.scan_dragto(const x: Variant);
begin
  TkEval(path + ' scan dragto ' + TkiWord(x));
end;

procedure Entry.select_adjust(const index: Variant);
begin
  TkEval(path + ' selection adjust ' + TkiWord(index));
end;

procedure Entry.selection_adjust(const index: Variant);
begin
  TkEval(path + ' selection adjust ' + TkiWord(index));
end;

procedure Entry.select_clear;
begin
  TkEval(path + ' selection clear');
end;

procedure Entry.select_from(const index: Variant);
begin
  TkEval(path + ' selection from ' + TkiWord(index));
end;

procedure Entry.selection_from(const index: Variant);
begin
  TkEval(path + ' selection from ' + TkiWord(index));
end;

function Entry.select_present: Boolean;
begin
  Result := TkEval(path + ' selection present') = '1';
end;

procedure Entry.select_to(const index: Variant);
begin
  TkEval(path + ' selection to ' + TkiWord(index));
end;

procedure Entry.selection_to(const index: Variant);
begin
  TkEval(path + ' selection to ' + TkiWord(index));
end;

function Entry.xview(args: TPyList): TPyList;
begin
  Result := TkiTuple(path + ' xview' + TkiArgs(args));
end;

procedure Entry.xview_moveto(const fraction: Variant);
begin
  TkEval(path + ' xview moveto ' + TkiWord(fraction));
end;

procedure Entry.xview_scroll(const number: Variant; const what: Variant);
begin
  TkEval(path + ' xview scroll ' + TkiWord(number) + ' ' + TkiWord(what));
end;

procedure Button.flash;
begin
  TkEval(path + ' flash');
end;

procedure Checkbutton.flash;
begin
  TkEval(path + ' flash');
end;

procedure Radiobutton.flash;
begin
  TkEval(path + ' flash');
end;

function Listbox.itemcget(const index: Variant; const option: Variant): Variant;
begin
  Result := TkiValue('', TkEval(path + ' itemcget ' + TkiWord(index) + ' -' + pystr_of(option)));
end;

procedure Listbox.itemconfigure(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' itemconfigure ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Listbox.itemconfig(const index: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' itemconfigure ' + TkiWord(index) + TkiKw(pykw));
end;

procedure Listbox.scan_mark(const x: Variant; const y: Variant);
begin
  TkEval(path + ' scan mark ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Listbox.scan_dragto(const x: Variant; const y: Variant);
begin
  TkEval(path + ' scan dragto ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Listbox.select_anchor(const index: Variant);
begin
  TkEval(path + ' selection anchor ' + TkiWord(index));
end;

procedure Listbox.selection_anchor(const index: Variant);
begin
  TkEval(path + ' selection anchor ' + TkiWord(index));
end;

function Scale.coords(const value: Variant): TPyList;
begin
  Result := TkiTuple(path + ' coords' + TkiArg1(value));
end;

function Scale.identify(const x: Variant; const y: Variant): AnsiString;
begin
  Result := TkEval(path + ' identify ' + TkiWord(x) + ' ' + TkiWord(y));
end;

function Spinbox.identify(const x: Variant; const y: Variant): AnsiString;
begin
  Result := TkEval(path + ' identify ' + TkiWord(x) + ' ' + TkiWord(y));
end;

function Treeview.identify(const component: Variant; const x: Variant; const y: Variant): AnsiString;
begin
  Result := TkEval(path + ' identify ' + TkiWord(component) + ' ' + TkiWord(x) + ' ' + TkiWord(y));
end;

function Treeview.identify_element(const x: Variant; const y: Variant): AnsiString;
begin
  Result := TkEval(path + ' identify element ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Treeview.reattach(const item: Variant; const parent: Variant; const index: Variant);
begin
  TkEval(path + ' move ' + TkiWord(item) + ' ' + TkiWord(parent) + ' ' + TkiWord(index));
end;

procedure Treeview.set_children(const item: Variant; newchildren: TPyList);
begin
  TkEval(path + ' children ' + TkiWord(item) + ' [list' + TkiArgs(newchildren) + ']');
end;

function Treeview.tag_has(const tagname: Variant; const item: Variant): Boolean;
begin
  Result := TkEval(path + ' tag has ' + TkiWord(tagname) + ' ' + TkiWord(item)) = '1';
end;

function Treeview.tag_has(const tagname: Variant): TPyList;
begin
  Result := TkiTuple(path + ' tag has ' + TkiWord(tagname));
end;

function Style.lookup(const style: Variant; const option: Variant; const state: Variant; const default_: Variant): Variant;
begin
  Result := TkiValue('', TkEval('ttk::style lookup ' + TkiWord(style) + ' -' + pystr_of(option) + TkiArg1(state) + TkiArg1(default_)));
end;

procedure Style.element_create(const elementname: Variant; const etype: Variant; args: TPyList);
begin
  TkEval('ttk::style element create ' + TkiWord(elementname) + ' ' + TkiWord(etype) + TkiArgs(args));
end;

function Style.element_names: TPyList;
begin
  Result := TkiTuple('ttk::style element names');
end;

function Style.element_options(const elementname: Variant): TPyList;
begin
  Result := TkiTuple('ttk::style element options ' + TkiWord(elementname));
end;

function Widget.wm_resizable(const width: Variant; const height: Variant): TPyList;
begin
  Result := TkiTuple('wm resizable ' + path + TkiArg1(width) + TkiArg1(height));
end;

function Widget.resizable: TPyList;
begin
  Result := TkiTuple('wm resizable ' + path);
end;

function Widget.wm_client(const name: Variant): AnsiString;
begin
  Result := TkEval('wm client ' + path + TkiArg1(name));
end;

function Widget.client(const name: Variant): AnsiString;
begin
  Result := TkEval('wm client ' + path + TkiArg1(name));
end;

function Widget.wm_command(const value: Variant): AnsiString;
begin
  Result := TkEval('wm command ' + path + TkiArg1(value));
end;

function Widget.command(const value: Variant): AnsiString;
begin
  Result := TkEval('wm command ' + path + TkiArg1(value));
end;

function Widget.wm_focusmodel(const model: Variant): AnsiString;
begin
  Result := TkEval('wm focusmodel ' + path + TkiArg1(model));
end;

function Widget.focusmodel(const model: Variant): AnsiString;
begin
  Result := TkEval('wm focusmodel ' + path + TkiArg1(model));
end;

function Widget.wm_frame: AnsiString;
begin
  Result := TkEval('wm frame ' + path);
end;

function Widget.frame: AnsiString;
begin
  Result := TkEval('wm frame ' + path);
end;

function Widget.wm_iconposition(const x: Variant; const y: Variant): Variant;
begin
  Result := TkiTupleOrNone('wm iconposition ' + path + TkiArg1(x) + TkiArg1(y));
end;

function Widget.iconposition(const x: Variant; const y: Variant): Variant;
begin
  Result := TkiTupleOrNone('wm iconposition ' + path + TkiArg1(x) + TkiArg1(y));
end;

function Widget.wm_iconname(const newName: Variant): AnsiString;
begin
  Result := TkEval('wm iconname ' + path + TkiArg1(newName));
end;

function Widget.wm_iconmask(const bitmap: Variant): AnsiString;
begin
  Result := TkEval('wm iconmask ' + path + TkiArg1(bitmap));
end;

function Widget.iconmask(const bitmap: Variant): AnsiString;
begin
  Result := TkEval('wm iconmask ' + path + TkiArg1(bitmap));
end;

function Widget.wm_iconwindow(const pathName: Variant): Variant;
begin
  Result := TkiWidgetAt(TkEval('wm iconwindow ' + path + TkiArg1(pathName)));
end;

function Widget.iconwindow(const pathName: Variant): Variant;
begin
  Result := TkiWidgetAt(TkEval('wm iconwindow ' + path + TkiArg1(pathName)));
end;

function Widget.wm_positionfrom(const who: Variant): AnsiString;
begin
  Result := TkEval('wm positionfrom ' + path + TkiArg1(who));
end;

function Widget.positionfrom(const who: Variant): AnsiString;
begin
  Result := TkEval('wm positionfrom ' + path + TkiArg1(who));
end;

function Widget.wm_sizefrom(const who: Variant): AnsiString;
begin
  Result := TkEval('wm sizefrom ' + path + TkiArg1(who));
end;

function Widget.sizefrom(const who: Variant): AnsiString;
begin
  Result := TkEval('wm sizefrom ' + path + TkiArg1(who));
end;

function Widget.wm_group(const pathName: Variant): AnsiString;
begin
  Result := TkEval('wm group ' + path + TkiArg1(pathName));
end;

procedure Widget.wm_forget(const window: Variant);
begin
  TkEval('wm forget ' + TkiWord(window));
end;

procedure Widget.wm_manage(const widget: Variant);
begin
  TkEval('wm manage ' + TkiWord(widget));
end;

procedure Widget.manage(const widget: Variant);
begin
  TkEval('wm manage ' + TkiWord(widget));
end;

function Widget.wm_colormapwindows(wlist: TPyList): TPyList;
begin
  Result := TkiWidgets(TkEval('wm colormapwindows ' + path + TkiArgs(wlist)));
end;

function Widget.colormapwindows(wlist: TPyList): TPyList;
begin
  Result := TkiWidgets(TkEval('wm colormapwindows ' + path + TkiArgs(wlist)));
end;

procedure Widget.wm_iconphoto(const default_: Variant; images: TPyList);
begin
  TkEval('wm iconphoto ' + path + TkiArgs(images));
end;

function Widget.slaves: TPyList;
begin
  Result := TkiWidgets(TkEval('pack slaves ' + path));
end;

function Widget.info: Variant;
begin
  Result := TkiInfo('pack info ' + path);
end;

procedure Widget.forget;
begin
  TkEval('pack forget ' + path);
end;

function Widget.size: TPyList;
begin
  Result := TkiTuple('grid size ' + path);
end;

function Widget.location(const x: Variant; const y: Variant): TPyList;
begin
  Result := TkiTuple('grid location ' + path + ' ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure Widget.anchor(const anchor_: Variant);
begin
  TkEval('grid anchor ' + path + TkiArg1(anchor_));
end;

function Widget.winfo_interps: TPyList;
begin
  Result := TkiTuple('winfo interps -displayof ' + path);
end;

function Widget.winfo_colormapfull: Boolean;
begin
  Result := TkEval('winfo colormapfull ' + path) = '1';
end;

function Widget.winfo_visualid: AnsiString;
begin
  Result := TkEval('winfo visualid ' + path);
end;

function Widget.tk_strictMotif(const flag: Variant): AnsiString;
begin
  Result := TkEval('set tk_strictMotif' + TkiArg1(flag));
end;

procedure Widget.tk_bisque;
begin
  TkEval('tk_bisque');
end;

procedure Widget.tk_focusFollowsMouse;
begin
  TkEval('tk_focusFollowsMouse');
end;

procedure Text.yview_pickplace(what: TPyList);
begin
  TkEval(path + ' yview -pickplace' + TkiArgs(what));
end;

function PanedWindow.identify(const x: Variant; const y: Variant): AnsiString;
begin
  Result := TkEval(path + ' identify ' + TkiWord(x) + ' ' + TkiWord(y));
end;

function PanedWindow.panecget(const child: Variant; const option: Variant): Variant;
begin
  Result := TkiValue('', TkEval(path + ' panecget ' + TkiWord(child) + ' -' + pystr_of(option)));
end;

procedure PanedWindow.paneconfigure(const tagOrId: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' paneconfigure ' + TkiWord(tagOrId) + TkiKw(pykw));
end;

procedure PanedWindow.paneconfig(const tagOrId: Variant; const pykw: TPyDict);
begin
  TkEval(path + ' paneconfigure ' + TkiWord(tagOrId) + TkiKw(pykw));
end;

function PanedWindow.pane(const child: Variant): TPyList;
begin
  Result := TkiTuple(path + ' pane ' + TkiWord(child));
end;

function PanedWindow.proxy_coord: TPyList;
begin
  Result := TkiTuple(path + ' proxy coord');
end;

procedure PanedWindow.proxy_forget;
begin
  TkEval(path + ' proxy forget');
end;

procedure PanedWindow.proxy_place(const x: Variant; const y: Variant);
begin
  TkEval(path + ' proxy place ' + TkiWord(x) + ' ' + TkiWord(y));
end;

function PanedWindow.sash_coord(const index: Variant): TPyList;
begin
  Result := TkiTuple(path + ' sash coord ' + TkiWord(index));
end;

procedure PanedWindow.sash_mark(const index: Variant);
begin
  TkEval(path + ' sash mark ' + TkiWord(index));
end;

procedure PanedWindow.sash_place(const index: Variant; const x: Variant; const y: Variant);
begin
  TkEval(path + ' sash place ' + TkiWord(index) + ' ' + TkiWord(x) + ' ' + TkiWord(y));
end;

procedure StringVar.trace_remove(const mode, cbname: AnsiString);
begin
  TkEval('trace remove variable ' + TkQuote(name) + ' {' + mode + '} ' + cbname);
end;

function TkiTraceInfo(const name: AnsiString): TPyList;
var l, one, t: TPyList; i: Integer;
begin
  Result := TPyList.Create;
  l := TkiStrList('trace info variable ' + TkQuote(name));
  for i := 0 to l.count - 1 do
  begin
    one := TkiStrList('list ' + pystr_of(l.at(i)));
    t := TPyList.Create;
    t.FKind := PYSEQ_TUPLE;
    t.append(TkiStrList('list ' + pystr_of(one.at(0))));
    t.append(one.at(1));
    Result.append(t);
    PXXObjRelease(Pointer(t)); PXXObjRelease(Pointer(one));
  end;
  PXXObjRelease(Pointer(l));
end;

function StringVar.trace_info: TPyList;
begin
  Result := TkiTraceInfo(name);
end;

function StringVar.trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

function StringVar.trace(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

procedure StringVar.initialize(const value: Variant);
begin
  TkEval('set ' + TkQuote(name) + ' ' + TkiNum(value));
end;

procedure BooleanVar.trace_remove(const mode, cbname: AnsiString);
begin
  TkEval('trace remove variable ' + TkQuote(name) + ' {' + mode + '} ' + cbname);
end;

function BooleanVar.trace_info: TPyList;
begin
  Result := TkiTraceInfo(name);
end;

function BooleanVar.trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

function BooleanVar.trace(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

procedure BooleanVar.initialize(const value: Variant);
begin
  TkEval('set ' + TkQuote(name) + ' ' + TkiNum(value));
end;

procedure IntVar.trace_remove(const mode, cbname: AnsiString);
begin
  TkEval('trace remove variable ' + TkQuote(name) + ' {' + mode + '} ' + cbname);
end;

function IntVar.trace_info: TPyList;
begin
  Result := TkiTraceInfo(name);
end;

function IntVar.trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

function IntVar.trace(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

procedure IntVar.initialize(const value: Variant);
begin
  TkEval('set ' + TkQuote(name) + ' ' + TkiNum(value));
end;

procedure DoubleVar.trace_remove(const mode, cbname: AnsiString);
begin
  TkEval('trace remove variable ' + TkQuote(name) + ' {' + mode + '} ' + cbname);
end;

function DoubleVar.trace_info: TPyList;
begin
  Result := TkiTraceInfo(name);
end;

function DoubleVar.trace_variable(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

function DoubleVar.trace(const mode: AnsiString; const callback: Variant): AnsiString;
begin
  Result := TkiTrace(name, mode, callback);
end;

procedure DoubleVar.initialize(const value: Variant);
begin
  TkEval('set ' + TkQuote(name) + ' ' + TkiNum(value));
end;

function TkiTrace(const vname: AnsiString; const mode, callback: Variant): AnsiString;
var idx: Integer; op: AnsiString;
begin
  Result := '';
  idx := TkiRegisterRawCallback(callback);
  if idx < 0 then Exit;
  if pyvartag(mode) = 7 then op := TkiWord(mode)
  else
  begin
    op := pystr_of(mode);
    if (op = '') or (op = 'w') then op := 'write'
    else if op = 'r' then op := 'read'
    else if op = 'u' then op := 'unset'
    else if op = 'rw' then op := '{read write}';
  end;
  Result := 'pxxcb_' + TkiIntStr(idx);
  TkEval('interp alias {} ' + Result + ' {} pxxcb ' + TkiIntStr(idx));
  TkEval('trace add variable ' + TkQuote(vname) + ' ' + op + ' ' + Result);
end;

{ ---- images -------------------------------------------------------------- }

var
  gTkImageSeq: Integer = 0;

{ the bytes of b as one Tcl word }
function TkiBytesWord(b: TPyBytes): AnsiString;
const H = '0123456789abcdef';
var p: PChar; i, n: Integer; r: AnsiString;
begin
  p := PChar(pybytes_cbuf(b));
  n := b.count;
  SetLength(r, 2 * n);
  for i := 0 to n - 1 do
  begin
    r[2 * i + 1] := H[Ord(p[i]) shr 4 + 1];
    r[2 * i + 2] := H[Ord(p[i]) and 15 + 1];
  end;
  Result := '[binary decode hex {' + r + '}]';
end;

{ the options of an image, whose data= and file= may be bytes and a Path }
function TkiImageOpts(const cnf: Variant; kw: TPyDict): AnsiString;
var ks: TPyList; d: TPyDict; i, pass: Integer; v: Variant; k: AnsiString;
begin
  Result := '';
  for pass := 0 to 1 do
  begin
    d := kw;
    if pass = 0 then
    begin
      if (pyvartag(cnf) <> 7) or not (TObject(pyvarobj(cnf)) is TPyDict) then Continue;
      d := TPyDict(pyvarobj(cnf));
    end;
    if d = nil then Continue;
    ks := d.keylist;
    for i := 0 to ks.count - 1 do
    begin
      k := pystr_of(ks.at(i));
      v := d.get(ks.at(i));
      if pyvartag(v) = 0 then Continue;
      Result := Result + ' -' + k + ' ';
      if (pyvartag(v) = 7) and (TObject(pyvarobj(v)) is TPyBytes) then
        Result := Result + TkiBytesWord(TPyBytes(pyvarobj(v)))
      else Result := Result + TkQuote(pystr_of(v));
    end;
    PXXObjRelease(Pointer(ks));
  end;
end;

function TkiImageName(const name: Variant): AnsiString;
begin
  TkiEnsureStarted;
  if (pyvartag(name) in [5, 6]) and (pystr_of(name) <> '') then
  begin
    Result := pystr_of(name);
    Exit;
  end;
  Inc(gTkImageSeq);
  Result := 'pyimage' + TkiIntStr(gTkImageSeq);
end;

{ ` -name a b c d` from a tuple }
function TkiCoordsOpt(const name: AnsiString; const v: Variant): AnsiString;
begin
  Result := '';
  if TkiGiven(v) then Result := ' -' + name + ' ' + TkiCoordWords(v);
end;

{ zoom=2, zoom=(2, 3); or the two of zoom(2, 3) }
function TkiScale(const name: AnsiString; const x, y: Variant): AnsiString;
begin
  Result := '';
  if not TkiGiven(x) then Exit;
  if (pyvartag(x) = 7) then begin Result := ' -' + name + ' ' + TkiCoordWords(x); Exit; end;
  Result := ' -' + name + ' ' + pystr_of(x);
  if TkiGiven(y) and (pystr_of(y) <> '') then Result := Result + ' ' + pystr_of(y)
  else Result := Result + ' ' + pystr_of(x);
end;

function TkiFlag(const name: AnsiString; const v: Variant): AnsiString;
begin
  Result := '';
  if (pyvartag(v) <> 0) and pyvar_to_bool(v) then Result := ' -' + name;
end;

function TkiTextOpt(const name: AnsiString; const v: Variant): AnsiString;
begin
  Result := '';
  if pyvartag(v) in [5, 6] then Result := ' -' + name + ' ' + TkQuote(pystr_of(v))
  else if (pyvartag(v) = 7) and (TObject(pyvarobj(v)) is TPyList) then
    Result := ' -' + name + ' {' + TkiWordsOf(TPyList(pyvarobj(v))) + '}';
end;

destructor TkiImage.Destroy;
begin
  { the plain one: Tk may be gone, and nothing may raise here }
  if name <> '' then TkEvalRaw('catch {image delete ' + TkQuote(name) + '}');
  inherited Destroy;
end;

function TkiImage.width: Integer;
begin
  Result := TkiStrInt(TkEval('image width ' + TkQuote(name)));
end;

function TkiImage.height: Integer;
begin
  Result := TkiStrInt(TkEval('image height ' + TkQuote(name)));
end;

function TkiImage.&type: AnsiString;
begin
  Result := TkEval('image type ' + TkQuote(name));
end;

procedure TkiImage.configure(const pykw: TPyDict);
begin
  TkEval(TkQuote(name) + ' configure' + TkiImageOpts(0, pykw));
end;

procedure TkiImage.config(const pykw: TPyDict);
begin
  configure(pykw);
end;

{ the whole of what Tk says about the option, as CPython hands it on }
function TkiImage.__getitem__(const option: Variant): Variant;
begin
  Result := TkEval(TkQuote(name) + ' configure -' + pystr_of(option));
end;

procedure TkiImage.__setitem__(const option, v: Variant);
var d: TPyDict;
begin
  d := TPyDict.Create;
  d.setitem(option, v);
  configure(d);
  PXXObjRelease(Pointer(d));
end;

function TkiImage.__str__: AnsiString;
begin
  Result := name;
end;

constructor PhotoImage.Create(const name: Variant; const cnf: Variant; const master: Variant; const pykw: TPyDict);
begin
  Self.name := '';
  Self.name := TkiImageName(name);
  TkEval('image create photo ' + TkQuote(Self.name) + TkiImageOpts(cnf, pykw));
end;

procedure PhotoImage.blank;
begin
  TkEval(TkQuote(name) + ' blank');
end;

function PhotoImage.cget(const option: Variant): Variant;
begin
  Result := TkEval(TkQuote(name) + ' cget -' + pystr_of(option));
end;

function PhotoImage.__getitem__(const option: Variant): Variant;
begin
  Result := cget(option);
end;

function PhotoImage.get(x, y: Integer): Variant;
begin
  Result := TkiTuple(TkQuote(name) + ' get ' + TkiIntStr(x) + ' ' + TkiIntStr(y));
end;

{ data: a color, a Tcl list of rows, or a sequence of rows of colors }
procedure PhotoImage.put(const data: Variant; const &to: Variant);
var l: TPyList; i: Integer; v: Variant; w: AnsiString;
begin
  if (pyvartag(data) = 7) and (TObject(pyvarobj(data)) is TPyBytes) then
    w := TkiBytesWord(TPyBytes(pyvarobj(data)))
  else if (pyvartag(data) = 7) and (TObject(pyvarobj(data)) is TPyList) then
  begin
    l := TPyList(pyvarobj(data));
    w := '';
    for i := 0 to l.count - 1 do
    begin
      v := l.at(i);
      if (pyvartag(v) = 7) and (TObject(pyvarobj(v)) is TPyList) then
        w := w + ' {' + TkiWordsOf(TPyList(pyvarobj(v))) + '}'
      else w := w + ' ' + TkQuote(pystr_of(v));
    end;
    w := '{' + w + '}';
  end
  else w := TkQuote(pystr_of(data));
  TkEval(TkQuote(name) + ' put ' + w + TkiCoordsOpt('to', &to));
end;

function TkiImageCopy(const source, opts: AnsiString): PhotoImage;
begin
  Result := PhotoImage.Create;
  TkEval(TkQuote(Result.name) + ' copy ' + TkQuote(source) + opts);
end;

function PhotoImage.zoom(const x: Variant; const y: Variant; const from_coords: Variant): PhotoImage;
begin
  Result := TkiImageCopy(name, TkiCoordsOpt('from', from_coords) + TkiScale('zoom', x, y));
end;

function PhotoImage.subsample(const x: Variant; const y: Variant; const from_coords: Variant): PhotoImage;
begin
  Result := TkiImageCopy(name, TkiCoordsOpt('from', from_coords) + TkiScale('subsample', x, y));
end;

function PhotoImage.copy(const from_coords: Variant; const zoom: Variant; const subsample: Variant): PhotoImage;
begin
  Result := TkiImageCopy(name, TkiCoordsOpt('from', from_coords) + TkiScale('zoom', zoom, 0) +
                         TkiScale('subsample', subsample, 0));
end;

procedure PhotoImage.copy_replace(const sourceImage: Variant; const from_coords: Variant; const &to: Variant; const shrink: Variant; const zoom: Variant; const subsample: Variant; const compositingrule: Variant);
begin
  TkEval(TkQuote(name) + ' copy ' + TkQuote(pystr_of(sourceImage)) + TkiCoordsOpt('from', from_coords) +
         TkiCoordsOpt('to', &to) + TkiFlag('shrink', shrink) + TkiScale('zoom', zoom, 0) +
         TkiScale('subsample', subsample, 0) + TkiTextOpt('compositingrule', compositingrule));
end;

procedure PhotoImage.read(const filename: Variant; const format: Variant; const from_coords: Variant; const &to: Variant; const shrink: Variant);
begin
  TkEval(TkQuote(name) + ' read ' + TkQuote(pystr_of(filename)) + TkiTextOpt('format', format) +
         TkiCoordsOpt('from', from_coords) + TkiFlag('shrink', shrink) + TkiCoordsOpt('to', &to));
end;

procedure PhotoImage.write(const filename: Variant; const format: Variant; const from_coords: Variant; const background: Variant; const grayscale: Variant);
begin
  TkEval(TkQuote(name) + ' write ' + TkQuote(pystr_of(filename)) + TkiTextOpt('format', format) +
         TkiCoordsOpt('from', from_coords) + TkiFlag('grayscale', grayscale) + TkiTextOpt('background', background));
end;

{ without a format a tuple of the rows as text, with one the file's bytes }
function PhotoImage.data(const format: Variant; const from_coords: Variant; const background: Variant; const grayscale: Variant): Variant;
var cmd: AnsiString;
begin
  cmd := TkQuote(name) + ' data' + TkiTextOpt('format', format) + TkiCoordsOpt('from', from_coords) +
         TkiFlag('grayscale', grayscale) + TkiTextOpt('background', background);
  if pyvartag(format) in [5, 6, 7] then
    Result := pybytes_fromhex(TkEval('binary encode hex [' + cmd + ']'))
  else Result := TkiTuple(cmd);
end;

function PhotoImage.transparency_get(x, y: Integer): Boolean;
begin
  Result := TkEval(TkQuote(name) + ' transparency get ' + TkiIntStr(x) + ' ' + TkiIntStr(y)) = '1';
end;

procedure PhotoImage.transparency_set(x, y: Integer; const &boolean: Variant);
var w: AnsiString;
begin
  if pyvar_to_bool(&boolean) then w := ' 1' else w := ' 0';
  TkEval(TkQuote(name) + ' transparency set ' + TkiIntStr(x) + ' ' + TkiIntStr(y) + w);
end;

constructor BitmapImage.Create(const name: Variant; const cnf: Variant; const master: Variant; const pykw: TPyDict);
begin
  Self.name := '';
  Self.name := TkiImageName(name);
  TkEval('image create bitmap ' + TkQuote(Self.name) + TkiImageOpts(cnf, pykw));
end;

{ the font unit's Tcl calls: Tk started, an error raised }
function TkiFontEval(const cmd: AnsiString): AnsiString;
begin
  TkiEnsureStarted;
  Result := TkEval(cmd);
end;

begin
  TkFontEval := @TkiFontEval;
  gTkWidgetSeq := 0;
  gTkVarSeq := 0;
  gTkStarted := False;

{$else}
{$I tkinter_pin.inc}
{$endif}
end.
