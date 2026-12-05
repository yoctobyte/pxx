/* __attribute__((used)) keeps a static function nothing in this file calls,
   on a separate declaration (GRUB's GRUB_MOD_INIT) or on the definition, and
   the externals it calls stay imports. GRUB's loader finds a module's init by
   the symbol grub_mod_init; pxx dropped it to DCE, so halt.mod loaded and its
   `halt` command never existed. A plain unreferenced static still goes. */
extern void reg(void *);
static void mod_init(void) __attribute__((used));
static void mod_init(void) { reg(0); }
static void __attribute__((used)) mod_fini(void) { reg(0); }
static void unused_plain(void) { reg(0); }
int answer(void) { return 42; }
