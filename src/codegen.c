// project: IFJ26 Compiler
// Author: Petronela Slaninakova <xslanip00>

#include "codegen.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

void
gen_header (void)
{
  printf (".IFJcode26\n");
}

// helper function – converts spaces and special characters to \xyz format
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
          printf ("\\%03d", c);
        }
      else
        {
          printf ("%c", c);
        }
    }
}

// -----------working with frames-------------
void
gen_createframe (void)
{
  printf ("CREATEFRAME\n");
}

void
gen_pushframe (void)
{
  printf ("PUSHFRAME\n");
}

void
gen_popframe (void)
{
  printf ("POPFRAME\n");
}

void
gen_defvar (const char *frame, const char *name)
{
  printf ("DEFVAR %s@%s\n", frame, name);
}

void
gen_call (const char *label_name)
{
  printf ("CALL %s\n", label_name);
}

void
gen_return (void)
{
  printf ("RETURN\n");
}

// ---------instructions move----------
void
gen_move_var (const char *dest_frame, const char *dest_name,
              const char *src_frame, const char *src_name)
{
  printf ("MOVE %s@%s %s@%s\n", dest_frame, dest_name, src_frame, src_name);
}

void
gen_move_int (const char *dest_frame, const char *dest_name, long long value)
{
  printf ("MOVE %s@%s int@%lld\n", dest_frame, dest_name, value);
}

void
gen_move_float (const char *dest_frame, const char *dest_name, double value)
{
  // Here, the float is printed in hexadecimal format using %a
  printf ("MOVE %s@%s float@%a\n", dest_frame, dest_name, value);
}

void
gen_move_string (const char *dest_frame, const char *dest_name,
                 const char *value)
{
  printf ("MOVE %s@%s string@", dest_frame, dest_name);
  print_escaped_string (value);
  printf ("\n");
}

void
gen_move_bool (const char *dest_frame, const char *dest_name, bool value)
{
  printf ("MOVE %s@%s bool@%s\n", dest_frame, dest_name,
          value ? "true" : "false");
}

void
gen_move_nil (const char *dest_frame, const char *dest_name)
{
  printf ("MOVE %s@%s nil@nil\n", dest_frame, dest_name);
}

// -----data stack operations---------

void
gen_pushs_var (const char *frame, const char *name)
{
  printf ("PUSHS %s@%s\n", frame, name);
}

void
gen_pushs_int (long long value)
{
  printf ("PUSHS int@%lld\n", value);
}

void
gen_pushs_float (double value)
{
  // print float using %a format (hexadecimal representation required by
  // IFJcode26)
  printf ("PUSHS float@%a\n", value);
}

void
gen_pushs_string (const char *value)
{
  printf ("PUSHS string@");
  print_escaped_string (value);
  printf ("\n");
}

void
gen_pushs_bool (bool value)
{
  if (value == true)
    {
      printf ("PUSHS bool@true\n");
    }
  else
    {
      printf ("PUSHS bool@false\n");
    }
}

void
gen_pushs_nil (void)
{
  printf ("PUSHS nil@nil\n");
}

void
gen_pops (const char *frame, const char *name)
{
  printf ("POPS %s@%s\n", frame, name);
}

void
gen_clears (void)
{
  printf ("CLEARS\n");
}

// -----arithmetic, relational, boolean and conversion instructions---------

// three-address arithmetic
void
gen_add_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  printf ("ADD %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_sub_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  printf ("SUB %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_mul_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  printf ("MUL %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_div_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  printf ("DIV %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_idiv_var (const char *dst_frame, const char *dst_name,
              const char *src1_frame, const char *src1_name,
              const char *src2_frame, const char *src2_name)
{
  printf ("IDIV %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

// stack arithmetic
void
gen_adds (void)
{
  printf ("ADDS\n");
}
void
gen_subs (void)
{
  printf ("SUBS\n");
}
void
gen_muls (void)
{
  printf ("MULS\n");
}
void
gen_divs (void)
{
  printf ("DIVS\n");
}
void
gen_idivs (void)
{
  printf ("IDIVS\n");
}

// relational operations
void
gen_lt_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  printf ("LT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
          src2_frame, src2_name);
}

void
gen_gt_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  printf ("GT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
          src2_frame, src2_name);
}

void
gen_eq_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  printf ("EQ %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
          src2_frame, src2_name);
}

void
gen_lts (void)
{
  printf ("LTS\n");
}
void
gen_gts (void)
{
  printf ("GTS\n");
}
void
gen_eqs (void)
{
  printf ("EQS\n");
}

// boolean operations
void
gen_and_var (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  printf ("AND %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_or_var (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  printf ("OR %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame, src1_name,
          src2_frame, src2_name);
}

void
gen_not_var (const char *dst_frame, const char *dst_name,
             const char *src_frame, const char *src_name)
{
  printf ("NOT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_ands (void)
{
  printf ("ANDS\n");
}
void
gen_ors (void)
{
  printf ("ORS\n");
}
void
gen_nots (void)
{
  printf ("NOTS\n");
}

// type conversion operations
void
gen_int2float_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name)
{
  printf ("INT2FLOAT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_float2int_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name)
{
  printf ("FLOAT2INT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_int2char_var (const char *dst_frame, const char *dst_name,
                  const char *src_frame, const char *src_name)
{
  printf ("INT2CHAR %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_stri2int_var (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name)
{
  printf ("STRI2INT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_float2str_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name)
{
  printf ("FLOAT2STR %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_int2str_var (const char *dst_frame, const char *dst_name,
                 const char *src_frame, const char *src_name)
{
  printf ("INT2STR %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_int2floats (void)
{
  printf ("INT2FLOATS\n");
}
void
gen_float2ints (void)
{
  printf ("FLOAT2INTS\n");
}
void
gen_int2chars (void)
{
  printf ("INT2CHARS\n");
}
void
gen_stri2ints (void)
{
  printf ("STRI2INTS\n");
}
void
gen_float2strs (void)
{
  printf ("FLOAT2STRS\n");
}
void
gen_int2strs (void)
{
  printf ("INT2STRS\n");
}

// ---------input/output instructions---------
void
gen_read (const char *dst_frame, const char *dst_name, const char *type)
{
  // type can be "int", "float", "string", or "bool"
  printf ("READ %s@%s %s\n", dst_frame, dst_name, type);
}

void
gen_write_var (const char *src_frame, const char *src_name)
{
  printf ("WRITE %s@%s\n", src_frame, src_name);
}

void
gen_write_int (long long value)
{
  printf ("WRITE int@%lld\n", value);
}

void
gen_write_float (double value)
{
  printf ("WRITE float@%a\n", value);
}

void
gen_write_string (const char *value)
{
  printf ("WRITE string@");
  print_escaped_string (value);
  printf ("\n");
}

void
gen_write_bool (bool value)
{
  if (value == true)
    {
      printf ("WRITE bool@true\n");
    }
  else
    {
      printf ("WRITE bool@false\n");
    }
}

void
gen_write_nil (void)
{
  printf ("WRITE nil@nil\n");
}

// ---------string operations---------
void
gen_concat (const char *dst_frame, const char *dst_name,
            const char *src1_frame, const char *src1_name,
            const char *src2_frame, const char *src2_name)
{
  printf ("CONCAT %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_strlen (const char *dst_frame, const char *dst_name, const char *src_frame,
            const char *src_name)
{
  printf ("STRLEN %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_getchar (const char *dst_frame, const char *dst_name,
             const char *src1_frame, const char *src1_name,
             const char *src2_frame, const char *src2_name)
{
  printf ("GETCHAR %s@%s %s@%s %s@%s\n", dst_frame, dst_name, src1_frame,
          src1_name, src2_frame, src2_name);
}

void
gen_setchar (const char *dst_frame, const char *dst_name,
             const char *idx_frame, const char *idx_name,
             const char *src_frame, const char *src_name)
{
  printf ("SETCHAR %s@%s %s@%s %s@%s\n", dst_frame, dst_name, idx_frame,
          idx_name, src_frame, src_name);
}

// ------array operations---------
void
gen_newarray_var (const char *dst_frame, const char *dst_name,
                  const char *size_frame, const char *size_name)
{
  printf ("NEWARRAY %s@%s %s@%s\n", dst_frame, dst_name, size_frame,
          size_name);
}

void
gen_newarray_int (const char *dst_frame, const char *dst_name, int size)
{
  printf ("NEWARRAY %s@%s int@%d\n", dst_frame, dst_name, size);
}

void
gen_arrayget_var (const char *dst_frame, const char *dst_name,
                  const char *arr_frame, const char *arr_name,
                  const char *idx_frame, const char *idx_name)
{
  printf ("ARRAYGET %s@%s %s@%s %s@%s\n", dst_frame, dst_name, arr_frame,
          arr_name, idx_frame, idx_name);
}

void
gen_arrayget_int (const char *dst_frame, const char *dst_name,
                  const char *arr_frame, const char *arr_name, int index)
{
  printf ("ARRAYGET %s@%s %s@%s int@%d\n", dst_frame, dst_name, arr_frame,
          arr_name, index);
}

void
gen_arrayset_var (const char *arr_frame, const char *arr_name,
                  const char *idx_frame, const char *idx_name,
                  const char *src_frame, const char *src_name)
{
  printf ("ARRAYSET %s@%s %s@%s %s@%s\n", arr_frame, arr_name, idx_frame,
          idx_name, src_frame, src_name);
}

void
gen_arrayset_int_idx (const char *arr_frame, const char *arr_name, int index,
                      const char *src_frame, const char *src_name)
{
  printf ("ARRAYSET %s@%s int@%d %s@%s\n", arr_frame, arr_name, index,
          src_frame, src_name);
}

// ---------type operations-------
void
gen_type_var (const char *dst_frame, const char *dst_name,
              const char *src_frame, const char *src_name)
{
  printf ("TYPE %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_isint_var (const char *dst_frame, const char *dst_name,
               const char *src_frame, const char *src_name)
{
  printf ("ISINT %s@%s %s@%s\n", dst_frame, dst_name, src_frame, src_name);
}

void
gen_types (void)
{
  printf ("TYPES\n");
}

void
gen_isints (void)
{
  printf ("ISINTS\n");
}

// -----------control flow instructions----------
void
gen_label (const char *label_name)
{
  printf ("LABEL %s\n", label_name);
}

void
gen_jump (const char *label_name)
{
  printf ("JUMP %s\n", label_name);
}

void
gen_jumpifeq_var (const char *label_name, const char *src1_frame,
                  const char *src1_name, const char *src2_frame,
                  const char *src2_name)
{
  printf ("JUMPIFEQ %s %s@%s %s@%s\n", label_name, src1_frame, src1_name,
          src2_frame, src2_name);
}

void
gen_jumpifneq_var (const char *label_name, const char *src1_frame,
                   const char *src1_name, const char *src2_frame,
                   const char *src2_name)
{
  printf ("JUMPIFNEQ %s %s@%s %s@%s\n", label_name, src1_frame, src1_name,
          src2_frame, src2_name);
}

void
gen_jumpifeqs (const char *label_name)
{
  printf ("JUMPIFEQS %s\n", label_name);
}

void
gen_jumpifneqs (const char *label_name)
{
  printf ("JUMPIFNEQS %s\n", label_name);
}

void
gen_exit_var (const char *frame, const char *name)
{
  printf ("EXIT %s@%s\n", frame, name);
}

void
gen_exit_int (int exit_code)
{
  printf ("EXIT int@%d\n", exit_code);
}

// ------debugging instructions--------
void
gen_break (void)
{
  printf ("BREAK\n");
}

void
gen_dprint_var (const char *src_frame, const char *src_name)
{
  printf ("DPRINT %s@%s\n", src_frame, src_name);
}

void
gen_dprint_int (long long value)
{
  printf ("DPRINT int@%lld\n", value);
}

void
gen_dprint_float (double value)
{
  printf ("DPRINT float@%a\n", value);
}

void
gen_dprint_string (const char *value)
{
  printf ("DPRINT string@");
  print_escaped_string (value);
  printf ("\n");
}

void
gen_dprint_bool (bool value)
{
  if (value == true)
    {
      printf ("DPRINT bool@true\n");
    }
  else
    {
      printf ("DPRINT bool@false\n");
    }
}

void
gen_dprint_nil (void)
{
  printf ("DPRINT nil@nil\n");
}

// -------------- high-level code generation helpers --------------
// Counter for generating unique label names
static int label_counter = 0;

// Returns a unique integer ID for labels
int
codegen_next_label_id (void)
{
  return ++label_counter;
}

// Generates the file header, global helper variables, and jumps to main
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


// Generates all IFJ26 built-in functions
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

  // Bounds checks: start < 0 || end < 0 || start > end || start >= len || end > len -> exit 40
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
}

// ----------- control flow & function helpers -------------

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
}

void
codegen_func_end (bool is_main)
{
  if (is_main)
    {
      gen_popframe ();
      gen_exit_int (0);
    }
  else
    {
      gen_popframe ();
      gen_return ();
    }
}

void
codegen_if_start (int label_id)
{
  char label[64];
  snprintf (label, sizeof (label), "$if_else_%d", label_id);
  gen_pushs_bool (false);
  gen_jumpifeqs (label);
}

void
codegen_if_else (int label_id)
{
  char label_else[64], label_end[64];
  snprintf (label_else, sizeof (label_else), "$if_else_%d", label_id);
  snprintf (label_end, sizeof (label_end), "$if_end_%d", label_id);
  gen_jump (label_end);
  gen_label (label_else);
}

void
codegen_if_end (int label_id)
{
  char label_end[64];
  snprintf (label_end, sizeof (label_end), "$if_end_%d", label_id);
  gen_label (label_end);
}

void
codegen_while_start (int label_id)
{
  char label_start[64];
  snprintf (label_start, sizeof (label_start), "$while_start_%d", label_id);
  gen_label (label_start);
}

void
codegen_while_cond (int label_id)
{
  char label_end[64];
  snprintf (label_end, sizeof (label_end), "$while_end_%d", label_id);
  gen_pushs_bool (false);
  gen_jumpifeqs (label_end);
}

void
codegen_while_end (int label_id)
{
  char label_start[64], label_end[64];
  snprintf (label_start, sizeof (label_start), "$while_start_%d", label_id);
  snprintf (label_end, sizeof (label_end), "$while_end_%d", label_id);
  gen_jump (label_start);
  gen_label (label_end);
}

// Stack helpers for operations not natively available as stack instructions
void
codegen_concat_stack (void)
{
  gen_pops ("GF", "%tmp2");
  gen_pops ("GF", "%tmp1");
  gen_concat ("GF", "%tmp1", "GF", "%tmp1", "GF", "%tmp2");
  gen_pushs_var ("GF", "%tmp1");
}

void
codegen_les (void)
{
  gen_gts ();
  gen_nots ();
}

void
codegen_ges (void)
{
  gen_lts ();
  gen_nots ();
}

void
codegen_neqs (void)
{
  gen_eqs ();
  gen_nots ();
}