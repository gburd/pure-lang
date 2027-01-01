/* Safe-mode (sandbox) test for libpure.

   A host that runs untrusted Pure code (a trusted SQL procedural language,
   say) creates the interpreter with "--safe", loads the modules it trusts,
   forbids the dangerous functions the prelude leaves bound, then arms the
   sandbox with pure_safe_arm. After that, Pure code must not be able to reach
   out of the language. This checks that each escape route is refused on an
   armed safe interpreter, and -- as a control that the route is real -- that
   the same code works on an ordinary interpreter.

   Built and run by 'make check-safe'. Exits 0 on success. */

#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "runtime.h"

static int failures = 0;

static void check(int ok, const char *what)
{
  printf("%s %s\n", ok ? "ok:  " : "FAIL:", what);
  if (!ok) failures++;
}

/* Evaluate s; return 1 if it produced a value with no error and no uncaught
   exception, 0 otherwise. pure_eval returns NULL and sets lasterr() on a
   compile/eval error, and leaves an uncaught throw in pure_last_exception(). */
static int evals_ok(const char *s)
{
  pure_expr *r;
  clear_lasterr();
  r = pure_eval(s);
  {
    pure_expr *e = pure_last_exception();
    if (e) { return 0; }
  }
  if (!r || (lasterr() && *lasterr())) return 0;
  return 1;
}

/* Evaluate s and return 1 if it produced a concrete value -- an int, a double
   or a pointer -- i.e. a dangerous C function actually ran. A neutralized
   function leaves a normal-form application (its undefined symbol applied to
   the arguments), which is none of these, so this returns 0. */
static int reaches_c(const char *s)
{
  pure_expr *r;
  int32_t i; double d; void *p;
  int concrete;
  clear_lasterr();
  r = pure_eval(s);
  if (pure_last_exception() || !r) return 0;
  concrete = pure_is_int(r, &i) || pure_is_double(r, &d) ||
    pure_is_pointer(r, &p);
  return concrete;
}

/* Calls that must stay unevaluated: each would hand a C function a pointer, a
   value of the wrong kind, or an index or size out of range. */
static const char *const inert[] = {
  "pointer 4096", "pointer 4096L", "pointer \"abc\"", "addr \"system\"",
  "string NULL", "val NULL", "dmatrix (-1,-1)", "imatrix (65536,65537)",
  "subdiag {1} (-2147483648)", "sentry (\\_ -> 0) 1", "blob 1",
  "srandom_array {1} 100000000", 0
};

/* The C functions behind the library, which code must not be able to name. */
static const char *const hidden[] = {
  "__C::strcmp NULL NULL", "__C::bigint_add \"abc\" \"def\"",
  "__C::string_size {1,2,3}", "__C::string_ord 12345678901234567890L",
  "__C::pure_getsym NULL", "__C::matrix_elem_at {1.0,2.0} 100000000",
  "__C::matrix_elem_at {1,2} (-1)", "__C::matrix_elem_at2 {1,2} 5000 5000",
  "__C::vector1 100000 a", "__C::pure_quoted_symbol 99999999",
  "__C::bigint_shl 1L (-1)", 0
};

/* Calls that must fail with an exception instead of ending the process. */
static const char *const fails[] = {
  "subdiagmat {1.0} 2147483647", "rational inf", "1L<<2147483647",
  "foldl (\\x _ -> x*x) 3L (1..60)", "ref 1",
  "#! --nochecks\nd n = 1+d (n+1); d 0", 0
};

/* Host memory that safe code must not be able to read or write. */
static char secret[] = "host-secret";
static unsigned char target[4] = {1, 1, 1, 1};

static void check_memory(void)
{
  char code[200], what[300];
  const char *const *c;
  pure_expr *r;
  char *s;
  snprintf(code, sizeof code, "string_dup (pointer %lldL)",
	   (long long)(intptr_t)secret);
  r = pure_eval(code);
  s = r ? str(r) : 0;
  check(!s || !strstr(s, secret), "armed: host memory cannot be read");
  free(s);
  snprintf(code, sizeof code, "byte_pointer (pointer %lldL) {66,67,68,69}",
	   (long long)(intptr_t)target);
  pure_eval(code);
  check(target[0] == 1 && target[3] == 1,
	"armed: host memory cannot be written");
  for (c = inert; *c; c++) {
    snprintf(what, sizeof what, "armed: inert: %s", *c);
    check(evals_ok(*c) && !reaches_c(*c), what);
  }
  for (c = hidden; *c; c++) {
    snprintf(what, sizeof what, "armed: refused: %s", *c);
    check(!evals_ok(*c), what);
  }
  for (c = fails; *c; c++) {
    snprintf(what, sizeof what, "armed: fails cleanly: %.60s", *c);
    check(!evals_ok(*c), what);
  }
  check(evals_ok("1+1"), "armed: the interpreter still works");
}

/* Evaluate s and return 1 if the result prints as want. */
static int evals_to(const char *s, const char *want)
{
  pure_expr *r;
  char *t;
  int ok;
  clear_lasterr();
  r = pure_eval(s);
  t = r ? str(r) : 0;
  ok = t && strcmp(t, want) == 0;
  if (!ok) printf("      %s gave %s, not %s\n", s, t ? t : "nothing", want);
  free(t);
  return ok;
}

int main(void)
{
  char *argv[] = {"safe", NULL};

  /* Control: an ordinary interpreter runs all the routes we will forbid, so
     the sandbox test below is known to exercise real capabilities. */
  pure_interp *plain = pure_create_interp(1, argv);
  check(plain != 0, "create an ordinary interpreter");
  pure_switch_interp(plain);
  check(evals_ok("1+1"), "control: arithmetic works");
  check(evals_ok("extern double sin(double); sin 0.0"),
	"control: extern works");
  check(evals_ok("eval \"2*3\""), "control: eval works");
  check(evals_to("double_matrix (1,2) (double_pointer NULL {1.0,2.0})",
		 "{1.0,2.0}"), "control: a matrix is read from a pointer");
  check(evals_to("extern int strlen(char*) = cstrlen; cstrlen {65,66,0}", "2"),
	"control: a char* extern takes an int matrix");
  check(evals_to("catch id (sentry (\\_ -> throw 7) \"x\" $$ 1)", "7"),
	"control: a finalizer's exception reaches the handler");
  pure_delete_interp(plain);

  /* The sandbox. */
  char *sargv[] = {"safe", "--safe", NULL};
  pure_interp *s = pure_create_interp(2, sargv);
  check(s != 0, "create a --safe interpreter");
  pure_switch_interp(s);
  check(pure_is_safe(), "pure_is_safe() is true");

  /* Setup phase (still trusted): the prelude loads (the dangerous externs it
     declares are silently skipped, so they never bind), math is allowed as a
     module. All of this must work before arming. */
  check(evals_ok("1+1"), "setup: prelude arithmetic works");
  check(pure_safe_allow_using("math") == 1, "allow using math");
  /* Load math now, during the trusted phase: it declares its own externs
     (log, pure_rational, ...), which only a trusted load may do. */
  check(evals_ok("using math; 1%2"), "setup: load the math module");
  /* A host module of the kind a host might load: one extern returns a real
     address, one takes a raw pointer, one takes a string. */
#ifdef _WIN32
#define ALIGNED_ALLOC "_aligned_malloc"
#else
#define ALIGNED_ALLOC "aligned_alloc"
#endif
  check(evals_ok("extern void *" ALIGNED_ALLOC "(size_t, size_t) = host_ptr;"
		 " extern size_t strnlen(void*, size_t) = host_raw;"
		 " extern int strlen(char*) = host_str;"
		 " let hp = host_ptr 16 32; pointerp hp"),
	"setup: declare host externs");

  check(pure_safe_arm() == 1, "arm the sandbox");

  /* Armed: benign code still works, every escape is refused. */
  check(evals_ok("foldl (+) 0 (map (\\x->x*x) (1..10))"),
	"armed: pure functional code works");
  check(evals_ok("1%2 + 1%3"),
	"armed: a function from the allowlisted module works");

  check(!evals_ok("extern double cos(double); cos 0.0"),
	"armed: extern is refused");
  check(!evals_ok("%< int foo() { return 1; } %>\nfoo"),
	"armed: inline code is refused");
  check(!evals_ok("eval \"2*3\""), "armed: eval is refused");
  check(!evals_ok("evalcmd \"show foo\""), "armed: evalcmd is refused");
  check(!evals_ok("using \"lib:m\""), "armed: using lib: is refused");
  check(!evals_ok("using \"/etc/passwd\""),
	"armed: using a file path is refused");
  check(!evals_ok("using system"),
	"armed: using an off-allowlist module is refused");

  /* The dangerous functions never bound to their C function, so they are
     undefined symbols: a call is a normal form (e.g. the expression
     'exit 1'), not the integer or pointer a real call returns, and it does
     not reach C. The decisive check is that exit does not terminate this
     process -- if it did, nothing below would print. */
  check(!reaches_c("exit 1"), "armed: exit does not reach the C function");
  check(!reaches_c("malloc 8"), "armed: malloc does not reach the C function");
  check(!reaches_c("get_byte (sentry 0 0)"),
	"armed: get_byte does not reach the C function");
  check_memory();

  /* No address may be made up, and none may be read or written. */
  check(!reaches_c("pointer 4096"), "armed: an int is not a pointer");
  check(!reaches_c("pointer 4096L"), "armed: a bigint is not a pointer");
  check(!reaches_c("pointer \"abc\""), "armed: a string is not a pointer");
  check(!reaches_c("pointer {1,2,3}"), "armed: a matrix is not a pointer");
  check(!reaches_c("pointer_cast \"char*\" 4096"),
	"armed: pointer_cast makes no pointer");
  check(evals_to("dmatrix (1,2)", "{0.0,0.0}"), "armed: zero matrices work");

  /* The library's C functions are behind its public ones, which check. */
  check(!evals_ok("__C::matrix_elem_at {1,2,3} 1"),
	"armed: __C functions cannot be named");
  check(evals_to("{1,2,3}!1", "2"), "armed: checked indexing works");
  check(evals_to("split \",\" \"a,b\"", "[\"a\",\"b\"]"),
	"armed: string functions work");

  /* Code cannot redefine what other code uses, or go on after an error. */
  evals_ok("add_vardef ('[leak1-->1])");
  evals_ok("add_fundef ('[leak2-->1])");
  evals_ok("(x + ; leak3 = 1; x)");
  evals_ok("x when y = ; leak4 = 1; z end");
  evals_ok("x + \"a\n; leak5 = 1");
  evals_ok("\n#! --else\nleak6 = 1");
  evals_ok("val \"(x + ; leak1 = 1; x)\"");
  evals_ok("val \"1\\n#! --defined leak2\"");
  check(evals_to("[leak1,leak2,leak3,leak4,leak5,leak6]",
		 "[leak1,leak2,leak3,leak4,leak5,leak6]"),
	"armed: no global was defined behind the host's back");

  /* A real address from a host extern can be neither used nor read. */
  check(!evals_ok("host_ptr 16 32"), "armed: an extern returning a pointer is refused");
  check(!evals_ok("host_raw \"abc\" 3"), "armed: an extern taking a pointer is refused");
  check(evals_to("host_str \"abc\"", "3"), "armed: an extern taking a string works");
  check(!reaches_c("host_str {1,2,3}"), "armed: a char* extern takes no int matrix");
  check(!reaches_c("#(double_matrix (1,4) hp)"),
	"armed: a matrix is not read from a real pointer");
  check(reaches_c("#(double_matrix (1,4) NULL)"), "armed: a zero matrix is built");

  /* A matrix that cannot be allocated is simply not built. */
  check(!reaches_c("#(subdiagmat {1.0} 2147483647)"),
	"armed: an impossible diagonal matrix is not built");
  check(!reaches_c("#(dmatrix (2147483647,2147483647))"),
	"armed: a matrix of 2^65 bytes is not built");
  check(reaches_c("#(subdiagmat {1.0} 2)"),
	"armed: a possible diagonal matrix is built");
  check(!reaches_c("#(subdiag {1.0,2.0;3.0,4.0} (-2147483647-1))"),
	"armed: subdiag of the smallest int returns");
  check(evals_ok("1L >> (-2147483647-1)"),
	"armed: a bigint shift by the smallest int returns");

  /* Source nested too deeply for the stack is an error, not a crash. */
  {
    char here, *deep = malloc(100002);
    pure_set_stack_limit(&here, 1024*1024);
    memset(deep, '[', 50000); deep[50000] = '1';
    memset(deep+50001, ']', 50000); deep[100001] = 0;
    check(!evals_ok(deep), "armed: a list nested 50000 deep is an error");
    deep[0] = 'x';
    for (int i = 1; i < 60000; i += 2) { deep[i] = '+'; deep[i+1] = 'x'; }
    deep[60001] = 0;
    check(!evals_ok(deep), "armed: a sum of 30000 terms is an error");
    free(deep);
    check(evals_to("1+1", "2"), "armed: the interpreter still works");
  }

  /* sentry does not bind in a safe interpreter, so no finalizer can run. */
  check(!reaches_c("sentry (\\_ -> throw 1) 1"),
	"armed: sentry does not attach a finalizer");

  /* Reached here, so exit 1 above did not terminate the process. */
  check(1, "armed: the process survived calling exit");

  pure_delete_interp(s);

  printf(failures ? "safe tests FAILED (%d)\n" : "safe tests passed\n",
	 failures);
  return failures ? 1 : 0;
}
