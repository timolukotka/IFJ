/**
 * @file codegen.c
 * @brief IFJcode26 code generator (buffered output, built-in functions).
 * @author <Petronela Slaninakova> <xslanip00>
 * project: IFJ26 Compiler
 *
 * AI usage: Claude (Anthropic) was used as an advisor and helper while
 * writing this code: it suggested ideas, reviewed the code and adjusted
 * some parts, which the author then checked and changed.
 * Prompts: "is there any mistake in codegen?",
 *          "check this code and add doxygen comments",
 *          "where exactly is the mistake and how to fix it"
 */

#include "codegen.h"
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------- output buffering ----------
// Everything is written to memory first. When a compilation error happens,
// nothing is printed (codegen_abort). On success codegen_program_finish
// prints the whole program at once.

typedef struct
{
  char *data;
  size_t len;
  size_t cap;
} Buf;

static Buf out_all = { NULL, 0, 0 };  // whole program
static Buf out_body = { NULL, 0, 0 }; // body of the function being generated
static Buf *cur = &out_all;           // where emit() writes right now

static char **vars = NULL; // local variables of the current function
static int vars_cnt = 0;
static int vars_cap = 0;
static bool in_main = false;

/**
 * @brief realloc() that terminates the compiler when memory runs out.
 * @param p  pointer to resize (NULL allocates a new block)
 * @param n  new size in bytes
 * @return   pointer to the resized block (never NULL)
 * @note     Exits with code 99 (internal error) on allocation failure.
 */
static void *
xrealloc (void *p, size_t n)
{
  void *q = realloc (p, n);
  if (q == NULL)
    {
      fprintf (stderr, "codegen: out of memory\n");
      exit (99);
    }
  return q;
}

/**
 * @brief Makes sure the buffer can take @p extra more bytes plus '\0'.
 * @param b      buffer to grow
 * @param extra  number of bytes about to be appended
 * @note         AI prompt: "how to grow dynamic array capacity with realloc"
 */
static void
buf_reserve (Buf *b, size_t extra)
{
  if (b->len + extra + 1 <= b->cap)
    return;
  size_t ncap = b->cap ? b->cap : 4096;
  while (ncap < b->len + extra + 1)
    ncap *= 2;
  b->data = xrealloc (b->data, ncap);
  b->cap = ncap;
}

/**
 * @brief Appends @p n bytes of @p s to the buffer.
 * @param b  destination buffer
 * @param s  source bytes
 * @param n  number of bytes to copy
 */
static void
buf_add (Buf *b, const char *s, size_t n)
{
  buf_reserve (b, n);
  memcpy (b->data + b->len, s, n);
  b->len += n;
  b->data[b->len] = '\0';
}

/**
 * @brief printf-like output into the buffer that is currently active.
 * @param fmt  printf format string followed by its arguments
 * @note       Every generator function writes through this one; nothing
 *             reaches stdout until codegen_program_finish().
 * @note       AI prompt: "safe dynamic string buffer in C"
 */
static void
emit (const char *fmt, ...)
{
  va_list ap, ap2;
  va_start (ap, fmt);
  va_copy (ap2, ap);
  int n = vsnprintf (NULL, 0, fmt, ap);
  va_end (ap);
  if (n < 0)
    {
      va_end (ap2);
      exit (99);
    }
  buf_reserve (cur, (size_t)n);
  // cppcheck-suppress va_list_usedBeforeStarted
  vsnprintf (cur->data + cur->len, (size_t)n + 1, fmt, ap2);
  // cppcheck-suppress va_list_usedBeforeStarted
  va_end (ap2);
  cur->len += (size_t)n;
}

/** @brief Forgets the local variables registered for the current function. */
static void
vars_clear (void)
{
  for (int i = 0; i < vars_cnt; i++)
    free (vars[i]);
  vars_cnt = 0;
}

/** @brief Writes the mandatory .IFJcode26 header line. */
void
gen_header (void)
{
  emit (".IFJcode26\n");
}

/**
 * @brief Writes a string literal in IFJcode26 escape format.
 * @param str  text to print (NULL prints nothing)
 * @note       Characters with code <= 32, '#' and backslash are written as
 *             a backslash followed by three decimal digits.
 * @note       AI prompt: "C function to escape string characters to \000 format"
 */
void
print_escaped_string (const char *str)
{
  if (str == NULL)
    return;

  for (int i = 0; str[i] != '\0'; i++)
    {
      unsigned char c = str[i];

      if (c <= 32 || c == 35 || c == 92)
        {
          emit ("\\%03d", c);
        }
      else
        {
          emit ("%c", c);
        }
    }
}

// -----------working with frames-------------
void
gen_createframe (void)
{
  emit ("CREATEFRAME\n");
}

void
gen_pushframe (void)
{
  emit ("PUSHFRAME\n");
}

void
gen_popframe (void)
{
  emit ("POPFRAME\n");
}

void
gen_defvar (const char *frame, const char *name)
{
  emit ("DEFVAR %s@%s\n", frame, name);
}

void
gen_call (const char *label_name)
{
  emit ("CALL %s\n", label_name);
}

void
gen_return (void)
{
  emit ("RETURN\n");
}

// ---------instructions move----------
void
gen_move_var (const char *dest_frame, const char *dest_name,
              const char *src_frame, const char *src_name)
{
  emit ("MOVE %s@%s %s@%s\n", dest_frame, dest_name, src_frame, src_name);
}

void
gen_move_int (const char *dest_frame, const char *dest_name, long long value)
{
  emit ("MOVE %s@%s int@%lld\n", dest_frame, dest_name, value);
}

void
gen_move_float (const char *dest_frame, const char *dest_name, double value)
{
  // Here, the float is printed in hexadecimal format using %a
  emit ("MOVE %s@%s float@%a\n", dest_frame, dest_name, value);
}

void
gen_move_string (const char *dest_frame, const char *dest_name,
                 const char *value)
{
  emit ("MOVE %s@%s string@", dest_frame, dest_name);
  print_escaped_string (value);
  emit ("\n");
}

void
gen_move_bool (const char *dest_frame, const char *dest_name, bool value)
{
  emit ("MOVE %s@%s bool@%s\n", dest_frame, dest_name,
        value ? "true" : "false");
}

void
gen_move_nil (const char *dest_frame, const char *dest_name)
{
  emit ("MOVE %s@%s nil@nil\n", dest_frame, dest_name);
}

// -----data stack operations---------

void
gen_pushs_var (const char *frame, const char *name)
{
  emit ("PUSHS %s@%s\n", frame, name);
}

void
gen_pushs_int (long long value)
{
  emit ("PUSHS int@%lld\n", value);
}

void
gen_pushs_float (double value)
{
  // print float using %a format (hexadecimal representation required by
  // IFJcode26)
  emit ("PUSHS float@%a\n", value);
}

void
gen_pushs_string (const char *value)
{
  emit ("PUSHS string@");
  print_escaped_string (value);
  emit ("\n");
}

void
gen_pushs_bool (bool value)
{
  if (value == true)
    {
      emit ("PUSHS bool@true\n");
    }
  else
    {
      emit ("PUSHS bool@false\n");
    }
}

void
gen_pushs_nil (void)
{
  emit ("PUSHS nil@nil\n");
}

void
gen_pops (const char *frame, const char *name)
{
  emit ("POPS %s@%s\n", frame, name);
}

void
gen_clears (void)
{
  emit ("CLEARS\n");
}

// -----arithmetic, relational, boolean and conversion instructions---------

// three-address arithmetic
void
gen_add_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  emit ("ADD %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_sub_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  emit ("SUB %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_mul_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  emit ("MUL %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_div_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  emit ("DIV %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_idiv_var (const char *dst_frame, const char *dst_name,
              const char *src1_frame, const char *src1_name,
              const char *src2_frame, const char *src2_name)
{
  emit ("IDIV %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

// stack arithmetic
void
gen_adds (void)
{
  emit ("ADDS\n");
}
void
gen_subs (void)
{
  emit ("SUBS\n");
}
void
gen_muls (void)
{
  emit ("MULS\n");
}
void
gen_divs (void)
{
  emit ("DIVS\n");
}
void
gen_idivs (void)
{
  emit ("IDIVS\n");
}

// relational operations
void
gen_lt_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  emit ("LT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_gt_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  emit ("GT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_eq_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  emit ("EQ %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_lts (void)
{
  emit ("LTS\n");
}
void
gen_gts (void)
{
  emit ("GTS\n");
}
void
gen_eqs (void)
{
  emit ("EQS\n");
}

// boolean operations
void
gen_and_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  emit ("AND %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_or_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  emit ("OR %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_not_var (const char *dst_frame, const char *dst_name,
             const char *src_frame, const char *src_name)
{
  emit ("NOT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_ands (void)
{
  emit ("ANDS\n");
}
void
gen_ors (void)
{
  emit ("ORS\n");
}
void
gen_nots (void)
{
  emit ("NOTS\n");
}

// type conversion operations
void
gen_int2float_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name)
{
  emit ("INT2FLOAT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_float2int_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name)
{
  emit ("FLOAT2INT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_int2char_var (const char *dst_frame, const char *dst_name,
                  const char *src_frame, const char *src_name)
{
  emit ("INT2CHAR %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_stri2int_var (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name)
{
  emit ("STRI2INT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
        src1_name, src2_frame, src2_name);
}

void
gen_float2str_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name)
{
  emit ("FLOAT2STR %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_int2str_var (const char *dst_frame, const char *dst_name,
                 const char *src_frame, const char *src_name)
{
  emit ("INT2STR %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_int2floats (void)
{
  emit ("INT2FLOATS\n");
}
void
gen_float2ints (void)
{
  emit ("FLOAT2INTS\n");
}
void
gen_int2chars (void)
{
  emit ("INT2CHARS\n");
}
void
gen_stri2ints (void)
{
  emit ("STRI2INTS\n");
}
void
gen_float2strs (void)
{
  emit ("FLOAT2STRS\n");
}
void
gen_int2strs (void)
{
  emit ("INT2STRS\n");
}

// ---------input/output instructions---------
void
gen_read (const char *dst_frame, const char *dst_name, const char *type)
{
  // type can be "int", "float", "string", or "bool"
  emit ("READ %s@%s %s\n", dst_frame, dst_name, type);
}

void
gen_write_var (const char *src_frame, const char *src_name)
{
  emit ("WRITE %s@%s\n", src_frame, src_name);
}

void
gen_write_int (long long value)
{
  emit ("WRITE int@%lld\n", value);
}

void
gen_write_float (double value)
{
  emit ("WRITE float@%a\n", value);
}

void
gen_write_string (const char *value)
{
  emit ("WRITE string@");
  print_escaped_string (value);
  emit ("\n");
}

void
gen_write_bool (bool value)
{
  if (value == true)
    {
      emit ("WRITE bool@true\n");
    }
  else
    {
      emit ("WRITE bool@false\n");
    }
}

void
gen_write_nil (void)
{
  emit ("WRITE nil@nil\n");
}

// ---------string operations---------
void
gen_concat (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  emit ("CONCAT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
        src1_name, src2_frame, src2_name);
}

void
gen_strlen (const char *dst_frame, const char *dst_name, const char *src_frame,
            const char *src_name)
{
  emit ("STRLEN %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_getchar (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  emit ("GETCHAR %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
        src1_name, src2_frame, src2_name);
}

void
gen_setchar (const char *dst_frame, const char *dst_name,
             const char *idx_frame, const char *idx_name,
             const char *src_frame, const char *src_name)
{
  emit ("SETCHAR %s@%s %s@%s %s@%s\n", dst_frame, dst_name, idx_frame,
        idx_name, src_frame, src_name);
}

// ------array operations---------
void
gen_newarray_var (const char *dst_frame, const char *dst_name,
                  const char *size_frame, const char *size_name)
{
  emit ("NEWARRAY %s@%s %s@%s\n", dst_frame, dst_name, size_frame, size_name);
}

void
gen_newarray_int (const char *dst_frame, const char *dst_name, int size)
{
  emit ("NEWARRAY %s@%s int@%d\n", dst_frame, dst_name, size);
}

void
gen_arrayget_var (const char *dst_frame, const char *dst_name,
                  const char *arr_frame, const char *arr_name,
                  const char *idx_frame, const char *idx_name)
{
  emit ("ARRAYGET %s@%s %s@%s %s@%s\n", dst_frame, dst_name, arr_frame,
        arr_name, idx_frame, idx_name);
}

void
gen_arrayget_int (const char *dst_frame, const char *dst_name,
                  const char *arr_frame, const char *arr_name, int index)
{
  emit ("ARRAYGET %s@%s %s@%s int@%d\n", dst_frame, dst_name, arr_frame,
        arr_name, index);
}

void
gen_arrayset_var (const char *arr_frame, const char *arr_name,
                  const char *idx_frame, const char *idx_name,
                  const char *src_frame, const char *src_name)
{
  emit ("ARRAYSET %s@%s %s@%s %s@%s\n", arr_frame, arr_name, idx_frame,
        idx_name, src_frame, src_name);
}

void
gen_arrayset_int_idx (const char *arr_frame, const char *arr_name, int index,
                      const char *src_frame, const char *src_name)
{
  emit ("ARRAYSET %s@%s int@%d %s@%s\n", arr_frame, arr_name, index, src_frame,
        src_name);
}

// ---------type operations-------
void
gen_type_var (const char *dst_frame, const char *dst_name,
              const char *src_frame, const char *src_name)
{
  emit ("TYPE %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_isint_var (const char *dst_frame, const char *dst_name,
               const char *src_frame, const char *src_name)
{
  emit ("ISINT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_types (void)
{
  emit ("TYPES\n");
}

void
gen_isints (void)
{
  emit ("ISINTS\n");
}

// -----------control flow instructions----------
void
gen_label (const char *label_name)
{
  emit ("LABEL %s\n", label_name);
}

void
gen_jump (const char *label_name)
{
  emit ("JUMP %s\n", label_name);
}

void
gen_jumpifeq_var (const char *label_name, const char *src1_frame,
                  const char *src1_name, const char *src2_frame,
                  const char *src2_name)
{
  emit ("JUMPIFEQ %s %s@%s %s@%s\n", label_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_jumpifneq_var (const char *label_name, const char *src1_frame,
                   const char *src1_name, const char *src2_frame,
                   const char *src2_name)
{
  emit ("JUMPIFNEQ %s %s@%s %s@%s\n", label_name, src1_frame, src1_name,
        src2_frame, src2_name);
}

void
gen_jumpifeqs (const char *label_name)
{
  emit ("JUMPIFEQS %s\n", label_name);
}

void
gen_jumpifneqs (const char *label_name)
{
  emit ("JUMPIFNEQS %s\n", label_name);
}

void
gen_exit_var (const char *frame, const char *name)
{
  emit ("EXIT %s@%s\n", frame, name);
}

void
gen_exit_int (int exit_code)
{
  emit ("EXIT int@%d\n", exit_code);
}

// ------debugging instructions--------
void
gen_break (void)
{
  emit ("BREAK\n");
}

void
gen_dprint_var (const char *src_frame, const char *src_name)
{
  emit ("DPRINT %s@%s\n", src_frame, src_name);
}

void
gen_dprint_int (long long value)
{
  emit ("DPRINT int@%lld\n", value);
}

void
gen_dprint_float (double value)
{
  emit ("DPRINT float@%a\n", value);
}

void
gen_dprint_string (const char *value)
{
  emit ("DPRINT string@");
  print_escaped_string (value);
  emit ("\n");
}

void
gen_dprint_bool (bool value)
{
  if (value == true)
    {
      emit ("DPRINT bool@true\n");
    }
  else
    {
      emit ("DPRINT bool@false\n");
    }
}

void
gen_dprint_nil (void)
{
  emit ("DPRINT nil@nil\n");
}

// -------------- high-level code generation helpers --------------
// Counter for generating unique label names
static int label_counter = 0;

/**
 * @brief Returns a new unique number used to build label names.
 * @return unique positive integer
 */
int
codegen_next_label_id (void)
{
  return ++label_counter;
}

/**
 * @brief Starts the program: header, global helper variables, jump to main.
 * @note  Defines GF@%tmp1..%tmp3 and GF@%retval, then JUMP $$main so that
 *        the functions placed before @main are skipped.
 */
void
codegen_program_start (void)
{
  gen_header (); // .IFJcode26

  // Global helper variables for intermediate calculations and return values
  gen_defvar ("GF", "%tmp1");
  gen_defvar ("GF", "%tmp2");
  gen_defvar ("GF", "%tmp3");
  gen_defvar ("GF", "%retval");

  // Jump over built-in and user-defined functions straight to @main
  gen_jump ("$$main");
}

/**
 * @brief Generates all built-in functions and the $$wrap32 routine.
 * @note  Built-ins read their arguments from LF@%arg0.. (after PUSHFRAME)
 *        and return the result in GF@%retval. subStr exits with code 40 on
 *        bad indexes; division by zero (57) and chr out of range (58) are
 *        reported by the interpreter itself.
 * @note  AI prompts: "how to do 32-bit int overflow wrap-around in IFJcode26",
 *                    "implement substr in IFJcode26 with index checks and exit 40",
 *                    "how to check variable type at runtime in IFJcode26 for toStr and print"
 */
void
codegen_builtins (void)
{
  // print(value: Any) -> Unit (expects TF@%arg0)
  gen_label ("$print");
  gen_pushframe ();
  gen_defvar ("LF", "%type");
  gen_type_var ("LF", "%type", "LF", "%arg0");
  gen_pushs_var ("LF", "%type");
  gen_pushs_string ("nil");
  gen_jumpifneqs ("$print_normal");
  gen_write_string ("()"); // Unit () prints as "()"
  gen_jump ("$print_end");
  gen_label ("$print_normal");
  gen_write_var ("LF", "%arg0");
  gen_label ("$print_end");
  gen_move_nil ("GF", "%retval");
  gen_popframe ();
  gen_return ();

  // readLine() -> String
  gen_label ("$readLine");
  gen_pushframe ();
  gen_defvar ("LF", "%res");
  gen_defvar ("LF", "%type");
  gen_read ("LF", "%res", "string");
  gen_type_var ("LF", "%type", "LF", "%res");
  gen_pushs_var ("LF", "%type");
  gen_pushs_string ("nil");
  gen_jumpifneqs ("$readLine_ok");
  gen_move_string ("LF", "%res", "");
  gen_label ("$readLine_ok");
  gen_move_var ("GF", "%retval", "LF", "%res");
  gen_popframe ();
  gen_return ();

  // readInt() -> Int (invalid input, EOF or value outside 32-bit range -> 0)
  gen_label ("$readInt");
  gen_pushframe ();
  gen_defvar ("LF", "%res");
  gen_defvar ("LF", "%type");
  gen_read ("LF", "%res", "int");
  gen_type_var ("LF", "%type", "LF", "%res");
  gen_pushs_var ("LF", "%type");
  gen_pushs_string ("nil");
  gen_jumpifeqs ("$readInt_zero");

  gen_pushs_var ("LF", "%res"); // res > 2147483647 -> 0
  gen_pushs_int (2147483647);
  gen_gts ();
  gen_pushs_bool (true);
  gen_jumpifeqs ("$readInt_zero");

  gen_pushs_var ("LF", "%res"); // res < -2147483648 -> 0
  gen_pushs_int (-2147483648LL);
  gen_lts ();
  gen_pushs_bool (true);
  gen_jumpifeqs ("$readInt_zero");

  gen_jump ("$readInt_ok");
  gen_label ("$readInt_zero");
  gen_move_int ("LF", "%res", 0);
  gen_label ("$readInt_ok");
  gen_move_var ("GF", "%retval", "LF", "%res");
  gen_popframe ();
  gen_return ();

  // readDouble() -> Double
  gen_label ("$readDouble");
  gen_pushframe ();
  gen_defvar ("LF", "%res");
  gen_defvar ("LF", "%type");
  gen_read ("LF", "%res", "float");
  gen_type_var ("LF", "%type", "LF", "%res");
  gen_pushs_var ("LF", "%type");
  gen_pushs_string ("nil");
  gen_jumpifneqs ("$readDouble_ok");
  gen_move_float ("LF", "%res", 0.0); // Return 0.0 on invalid input or EOF
  gen_label ("$readDouble_ok");
  gen_move_var ("GF", "%retval", "LF", "%res");
  gen_popframe ();
  gen_return ();

  // toStr(value: Any) -> String (expects TF@%arg0)
  gen_label ("$toStr");
  gen_pushframe ();
  gen_defvar ("LF", "%type");
  gen_type_var ("LF", "%type", "LF", "%arg0");

  // Check if nil (Unit)
  gen_pushs_var ("LF", "%type");
  gen_pushs_string ("nil");
  gen_jumpifneqs ("$toStr_not_nil");
  gen_move_string ("GF", "%retval", "()");
  gen_jump ("$toStr_end");

  // Check if int
  gen_label ("$toStr_not_nil");
  gen_pushs_var ("LF", "%type");
  gen_pushs_string ("int");
  gen_jumpifneqs ("$toStr_not_int");
  gen_int2str_var ("GF", "%retval", "LF", "%arg0");
  gen_jump ("$toStr_end");

  // Check if float
  gen_label ("$toStr_not_int");
  gen_pushs_var ("LF", "%type");
  gen_pushs_string ("float");
  gen_jumpifneqs ("$toStr_is_str");
  gen_float2str_var ("GF", "%retval", "LF", "%arg0");
  gen_jump ("$toStr_end");

  // Otherwise string
  gen_label ("$toStr_is_str");
  gen_move_var ("GF", "%retval", "LF", "%arg0");
  gen_label ("$toStr_end");
  gen_popframe ();
  gen_return ();

  // toInt(value: Double) -> Int (expects TF@%arg0)
  gen_label ("$toInt");
  gen_pushframe ();
  gen_float2int_var ("GF", "%retval", "LF", "%arg0");
  gen_popframe ();
  gen_return ();

  // strLength(value: String) -> Int (expects TF@%arg0)
  gen_label ("$strLength");
  gen_pushframe ();
  gen_strlen ("GF", "%retval", "LF", "%arg0");
  gen_popframe ();
  gen_return ();

  // chr(code: Int) -> String (expects TF@%arg0)
  gen_label ("$chr");
  gen_pushframe ();
  gen_int2char_var ("GF", "%retval", "LF", "%arg0");
  gen_popframe ();
  gen_return ();

  // ord(value: String, index: Int) -> Int (expects TF@%arg0, TF@%arg1)
  gen_label ("$ord");
  gen_pushframe ();
  gen_defvar ("LF", "%len");
  gen_strlen ("LF", "%len", "LF", "%arg0");
  // If index < 0 -> return -1
  gen_pushs_var ("LF", "%arg1");
  gen_pushs_int (0);
  gen_lts ();
  gen_pushs_bool (true);
  gen_jumpifeqs ("$ord_invalid");
  // If index >= len -> return -1
  gen_pushs_var ("LF", "%arg1");
  gen_pushs_var ("LF", "%len");
  gen_lts ();
  gen_pushs_bool (false);
  gen_jumpifeqs ("$ord_invalid");
  // Valid index
  gen_stri2int_var ("GF", "%retval", "LF", "%arg0", "LF", "%arg1");
  gen_jump ("$ord_end");
  gen_label ("$ord_invalid");
  gen_move_int ("GF", "%retval", -1);
  gen_label ("$ord_end");
  gen_popframe ();
  gen_return ();

  // substr(value: String, start: Int, end: Int) -> String
  // Expects TF@%arg0 (value), TF@%arg1 (start), TF@%arg2 (end)
  gen_label ("$subStr");
  gen_pushframe ();
  gen_defvar ("LF", "%len");
  gen_defvar ("LF", "%res");
  gen_defvar ("LF", "%char");
  gen_defvar ("LF", "%idx");
  gen_strlen ("LF", "%len", "LF", "%arg0");

  // Bounds checks: start < 0 || end < 0 || start > end || start >= len || end
  // > len -> exit 40
  gen_pushs_var ("LF", "%arg1");
  gen_pushs_int (0);
  gen_lts ();
  gen_pushs_bool (true);
  gen_jumpifeqs ("$subStr_err");

  gen_pushs_var ("LF", "%arg2");
  gen_pushs_int (0);
  gen_lts ();
  gen_pushs_bool (true);
  gen_jumpifeqs ("$subStr_err");

  gen_pushs_var ("LF", "%arg1");
  gen_pushs_var ("LF", "%arg2");
  gen_gts ();
  gen_pushs_bool (true);
  gen_jumpifeqs ("$subStr_err");

  gen_pushs_var ("LF", "%arg1");
  gen_pushs_var ("LF", "%len");
  gen_lts ();
  gen_pushs_bool (false);
  gen_jumpifeqs ("$subStr_err");

  gen_pushs_var ("LF", "%arg2");
  gen_pushs_var ("LF", "%len");
  gen_gts ();
  gen_pushs_bool (true);
  gen_jumpifeqs ("$subStr_err");

  // Build substring in loop from start to end - 1
  gen_move_string ("LF", "%res", "");
  gen_move_var ("LF", "%idx", "LF", "%arg1");
  gen_label ("$subStr_loop");
  gen_pushs_var ("LF", "%idx");
  gen_pushs_var ("LF", "%arg2");
  gen_lts ();
  gen_pushs_bool (false);
  gen_jumpifeqs ("$subStr_ok");

  gen_getchar ("LF", "%char", "LF", "%arg0", "LF", "%idx");
  gen_concat ("LF", "%res", "LF", "%res", "LF", "%char");
  gen_pushs_var ("LF", "%idx");
  gen_pushs_int (1);
  gen_adds ();
  gen_pops ("LF", "%idx");
  gen_jump ("$subStr_loop");

  gen_label ("$subStr_err");
  gen_exit_int (40);

  gen_label ("$subStr_ok");
  gen_move_var ("GF", "%retval", "LF", "%res");
  gen_popframe ();
  gen_return ();

  // $$wrap32: takes an Int from the data stack, wraps it to 32 bits
  // and pushes it back. Uses only GF tmp variables.
  gen_label ("$$wrap32");
  gen_pops ("GF", "%tmp1");
  emit ("IDIV GF@%%tmp2 GF@%%tmp1 int@4294967296\n");
  emit ("MUL GF@%%tmp2 GF@%%tmp2 int@4294967296\n");
  gen_sub_var ("GF", "%tmp1", "GF", "%tmp1", "GF", "%tmp2");
  emit ("GT GF@%%tmp3 GF@%%tmp1 int@2147483647\n");
  emit ("JUMPIFEQ $$wrap32_hi GF@%%tmp3 bool@true\n");
  emit ("LT GF@%%tmp3 GF@%%tmp1 int@-2147483648\n");
  emit ("JUMPIFEQ $$wrap32_lo GF@%%tmp3 bool@true\n");
  gen_jump ("$$wrap32_end");
  gen_label ("$$wrap32_hi");
  emit ("SUB GF@%%tmp1 GF@%%tmp1 int@4294967296\n");
  gen_jump ("$$wrap32_end");
  gen_label ("$$wrap32_lo");
  emit ("ADD GF@%%tmp1 GF@%%tmp1 int@4294967296\n");
  gen_label ("$$wrap32_end");
  gen_pushs_var ("GF", "%tmp1");
  gen_return ();
}

// ----------- control flow & function helpers -------------

/**
 * @brief Begins a function: label, PUSHFRAME, switch to the body buffer.
 * @param func_name  function name (label becomes $u_<name>)
 * @param is_main    true for @main (label $$main, creates its own frame)
 * @note  The body is stored separately so that the DEFVARs of all locals
 *        can be printed in front of it in codegen_func_end().
 * @note  AI prompt: "how to buffer function body in C so DEFVARs print at the start"
 */
void
codegen_func_start (const char *func_name, bool is_main)
{
  if (is_main)
    {
      gen_label ("$$main");
      gen_createframe ();
      gen_pushframe ();
    }
  else
    {
      char label[256];
      snprintf (label, sizeof (label), "$u_%s", func_name);
      gen_label (label);
      gen_pushframe ();
    }
  // The body goes to a separate buffer, because the DEFVARs of all local
  // variables must be printed before it.
  in_main = is_main;
  out_body.len = 0;
  if (out_body.data != NULL)
    out_body.data[0] = '\0';
  vars_clear ();
  cur = &out_body;
}

/**
 * @brief Ends a function: prints DEFVARs, then the body, then the epilogue.
 * @param is_main  true for @main (POPFRAME and EXIT 0), false for others
 *                 (return value () in GF@%retval, POPFRAME, RETURN)
 */
void
codegen_func_end (bool is_main)
{
  cur = &out_all;
  // all DEFVARs first (once per function call, never inside a loop)
  for (int i = 0; i < vars_cnt; i++)
    gen_defvar ("LF", vars[i]);
  if (out_body.data != NULL)
    buf_add (&out_all, out_body.data, out_body.len);

  if (is_main)
    {
      gen_popframe ();
      gen_exit_int (0);
    }
  else
    {
      // falling off the end of the function = returns () (Unit)
      gen_move_nil ("GF", "%retval");
      gen_popframe ();
      gen_return ();
    }
  in_main = false;
}

/**
 * @brief Start of if: pops the condition and jumps to else when it is false.
 * @param label_id  number from codegen_next_label_id()
 * @pre   A bool is on top of the data stack.
 */
void
codegen_if_start (int label_id)
{
  char label[64];
  snprintf (label, sizeof (label), "$if_else_%d", label_id);
  gen_pushs_bool (false);
  gen_jumpifeqs (label);
}

/**
 * @brief End of the then-branch: jump over else, define the else label.
 * @param label_id  same number as in codegen_if_start()
 */
void
codegen_if_else (int label_id)
{
  char label_else[64], label_end[64];
  snprintf (label_else, sizeof (label_else), "$if_else_%d", label_id);
  snprintf (label_end, sizeof (label_end), "$if_end_%d", label_id);
  gen_jump (label_end);
  gen_label (label_else);
}

/**
 * @brief End of the whole if: defines the end label.
 * @param label_id  same number as in codegen_if_start()
 */
void
codegen_if_end (int label_id)
{
  char label_end[64];
  snprintf (label_end, sizeof (label_end), "$if_end_%d", label_id);
  gen_label (label_end);
}

/**
 * @brief Start of while: defines the label of the condition check.
 * @param label_id  number from codegen_next_label_id()
 */
void
codegen_while_start (int label_id)
{
  char label_start[64];
  snprintf (label_start, sizeof (label_start), "$while_start_%d", label_id);
  gen_label (label_start);
}

/**
 * @brief After the condition: leaves the loop when the condition is false.
 * @param label_id  same number as in codegen_while_start()
 * @pre   A bool is on top of the data stack.
 */
void
codegen_while_cond (int label_id)
{
  char label_end[64];
  snprintf (label_end, sizeof (label_end), "$while_end_%d", label_id);
  gen_pushs_bool (false);
  gen_jumpifeqs (label_end);
}

/**
 * @brief End of while: jumps back to the condition, defines the end label.
 * @param label_id  same number as in codegen_while_start()
 */
void
codegen_while_end (int label_id)
{
  char label_start[64], label_end[64];
  snprintf (label_start, sizeof (label_start), "$while_start_%d", label_id);
  snprintf (label_end, sizeof (label_end), "$while_end_%d", label_id);
  gen_jump (label_start);
  gen_label (label_end);
}

/**
 * @brief Pops two strings and pushes their concatenation (left + right).
 */
void
codegen_concat_stack (void)
{
  gen_pops ("GF", "%tmp2");
  gen_pops ("GF", "%tmp1");
  gen_concat ("GF", "%tmp1", "GF", "%tmp1", "GF", "%tmp2");
  gen_pushs_var ("GF", "%tmp1");
}

/** @brief a <= b on the stack, implemented as NOT (a > b). */
void
codegen_les (void)
{
  gen_gts ();
  gen_nots ();
}

/** @brief a >= b on the stack, implemented as NOT (a < b). */
void
codegen_ges (void)
{
  gen_lts ();
  gen_nots ();
}

/** @brief a != b on the stack, implemented as NOT (a == b). */
void
codegen_neqs (void)
{
  gen_eqs ();
  gen_nots ();
}

// ---------- local variables ----------

/**
 * @brief Registers a local variable of the current function.
 * @param name  IFJcode variable name (without the LF@ prefix)
 * @note  Its DEFVAR is printed once at the start of the function, so a
 *        variable is never defined inside a loop. Calling it twice with the
 *        same name is safe.
 */
void
codegen_declare_var (const char *name)
{
  for (int i = 0; i < vars_cnt; i++)
    if (strcmp (vars[i], name) == 0)
      return;
  if (vars_cnt == vars_cap)
    {
      vars_cap = vars_cap ? vars_cap * 2 : 16;
      vars = xrealloc (vars, (size_t)vars_cap * sizeof (char *));
    }
  size_t n = strlen (name) + 1;
  vars[vars_cnt] = xrealloc (NULL, n);
  memcpy (vars[vars_cnt], name, n);
  vars_cnt++;
}

/**
 * @brief Defines a variable and stores the value from the data stack in it.
 * @param name  IFJcode variable name
 * @pre   The initial value is on top of the data stack.
 */
void
codegen_var_define (const char *name)
{
  codegen_declare_var (name);
  gen_pops ("LF", name);
}

/**
 * @brief Declares a parameter and copies the argument into it.
 * @param name   IFJcode name of the parameter
 * @param index  position of the argument (0, 1, ...), read from LF@%arg<index>
 */
void
codegen_func_param (const char *name, int index)
{
  char arg[32];
  snprintf (arg, sizeof (arg), "%%arg%d", index);
  codegen_declare_var (name);
  gen_move_var ("LF", name, "LF", arg);
}

/**
 * @brief Builds a unique IFJcode name from a source name and a scope id.
 * @param dst       output buffer
 * @param size      size of @p dst
 * @param name      variable name from the source program
 * @param scope_id  number of the scope the variable belongs to
 * @note  IFJ26 allows shadowing, DEFVAR of one name twice is an error, so
 *        x in scope 3 becomes "x$3".
 */
void
codegen_var_name (char *dst, size_t size, const char *name, int scope_id)
{
  snprintf (dst, size, "%s$%d", name, scope_id);
}

// ---------- calls and returns ----------

/**
 * @brief Calls a user-defined or built-in function.
 * @param name        function name
 * @param argc        number of arguments
 * @param is_builtin  true selects label $<name>, false selects $u_<name>
 * @pre   The arguments are on the data stack, first argument pushed first.
 * @post  The result is on top of the data stack.
 * @note  AI prompt: "how to pop function arguments into TF@%arg in reverse order before CALL"
 */
void
codegen_call (const char *name, int argc, bool is_builtin)
{
  char label[256];
  char arg[32];
  snprintf (label, sizeof (label), is_builtin ? "$%s" : "$u_%s", name);

  gen_createframe ();
  for (int i = argc - 1; i >= 0; i--)
    {
      snprintf (arg, sizeof (arg), "%%arg%d", i);
      gen_defvar ("TF", arg);
      gen_pops ("TF", arg);
    }
  gen_call (label);
  gen_pushs_var ("GF", "%retval");
}

/**
 * @brief return <expression>: stores the value in GF@%retval and leaves.
 * @pre   The value is on top of the data stack.
 * @note  In @main it ends the program with EXIT 0.
 */
void
codegen_return_value (void)
{
  gen_pops ("GF", "%retval");
  gen_popframe ();
  if (in_main)
    gen_exit_int (0);
  else
    gen_return ();
}

/**
 * @brief return without a value: result is () (nil), then leaves.
 * @note  In @main it ends the program with EXIT 0.
 */
void
codegen_return_unit (void)
{
  gen_move_nil ("GF", "%retval");
  gen_popframe ();
  if (in_main)
    gen_exit_int (0);
  else
    gen_return ();
}

/** @brief Pushes the value () of type Unit onto the data stack. */
void
codegen_push_unit (void)
{
  gen_pushs_nil ();
}

/** @brief Drops the top of the data stack (expression used as statement). */
void
codegen_discard (void)
{
  gen_pops ("GF", "%tmp3");
}

// ---------- expressions ----------

/**
 * @brief Converts the second value from the top (left operand) Int -> Double.
 * @note  AI prompt: "how to convert second value on data stack from int to float"
 */
void
codegen_int2float_second (void)
{
  gen_pops ("GF", "%tmp1");
  gen_int2floats ();
  gen_pushs_var ("GF", "%tmp1");
}

/**
 * @brief Negates the Int or Float on top of the data stack.
 * @param is_float true for Float, false for Int.
 * @note  Float is multiplied by -1.0, so -0.0 keeps its sign.
 */
void
codegen_neg (bool is_float)
{
  if (is_float)
    {
      gen_pushs_float (-1.0);
      gen_muls ();
      return;
    }
  gen_pops ("GF", "%tmp1");
  gen_pushs_int (0);
  gen_pushs_var ("GF", "%tmp1");
  gen_subs ();
}

/**
 * @brief Wraps the Int on top of the stack to 32 bits (Scala semantics).
 * @note  Call it after Int ADDS, SUBS, MULS and codegen_neg(false); the
 *        interpreter computes in 64 bits.
 */
void
codegen_wrap_int (void)
{
  gen_call ("$$wrap32");
}

// ---------- end of generation ----------

/** @brief Releases all buffers and the variable list. */
static void
codegen_free (void)
{
  free (out_all.data);
  free (out_body.data);
  out_all = (Buf){ NULL, 0, 0 };
  out_body = (Buf){ NULL, 0, 0 };
  cur = &out_all;
  vars_clear ();
  free (vars);
  vars = NULL;
  vars_cap = 0;
}

/** @brief Success: prints the whole generated program to stdout. */
void
codegen_program_finish (void)
{
  if (out_all.data != NULL)
    fwrite (out_all.data, 1, out_all.len, stdout);
  codegen_free ();
}

/** @brief Compilation error: discards everything, nothing is printed. */
void
codegen_abort (void)
{
  codegen_free ();
}
