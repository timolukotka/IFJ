/**
 * @file codegen.h
 * @brief Interface of the IFJcode26 code generator.
 * @author Petronela Slaninakova <xslanip00>
 * project: IFJ26 Compiler
 *
 * Two layers are provided:
 *  - gen_* functions write a single IFJcode26 instruction. An operand that is
 *    a variable is passed as two strings, the frame ("GF", "LF" or "TF") and
 *    the name, and is written as frame@name.
 *  - codegen_* functions generate whole language constructs (functions,
 *    calls, conditions, loops) from several instructions.
 *
* AI usage: Claude (Anthropic) was used as an advisor while designing the
 *   interface and as a helper to write the Doxygen comments in this file.
 *   The declarations were written by the author.
 *   Prompt: "add doxygen comments"
 *
 * All output is buffered in memory. It is printed by codegen_program_finish()
 * or thrown away by codegen_abort().
 */

#ifndef IFJ_CODEGEN_H
#define IFJ_CODEGEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/** @brief Writes the mandatory .IFJcode26 header line. */
void gen_header (void);

/**
 * @brief Writes a string literal in IFJcode26 escape format.
 * @param str  text to print (NULL prints nothing)
 * @note  Characters with code <= 32, '#' and backslash are written as a
 *        backslash followed by three decimal digits.
 */
void print_escaped_string (const char *str);

/**
 * @name Frame instructions
 * CREATEFRAME, PUSHFRAME, POPFRAME, DEFVAR, CALL and RETURN.
 * @{
 */
void gen_createframe (void);
void gen_pushframe (void);
void gen_popframe (void);
void gen_defvar (const char *frame, const char *name);
void gen_call (const char *label_name);
void gen_return (void);
/** @} */

/**
 * @name MOVE
 * MOVE of a variable or of a constant of every data type into
 * dest_frame@dest_name.
 * @{
 */
void gen_move_var (const char *dest_frame, const char *dest_name,
                   const char *src_frame, const char *src_name);
void gen_move_int (const char *dest_frame, const char *dest_name,
                   long long value);
void gen_move_float (const char *dest_frame, const char *dest_name,
                     double value);
void gen_move_string (const char *dest_frame, const char *dest_name,
                      const char *value);
void gen_move_bool (const char *dest_frame, const char *dest_name, bool value);
void gen_move_nil (const char *dest_frame, const char *dest_name);
/** @} */

/**
 * @name Data stack
 * PUSHS of a variable or a constant, POPS into a variable, CLEARS.
 * @{
 */
void gen_pushs_var (const char *frame, const char *name);
void gen_pushs_int (long long value);
void gen_pushs_float (double value);
void gen_pushs_string (const char *value);
void gen_pushs_bool (bool value);
void gen_pushs_nil (void);

void gen_pops (const char *frame, const char *name);
void gen_clears (void);
/** @} */

/**
 * @name Arithmetic (three-address)
 * dst = src1 op src2; IDIV is the integer division.
 * @{
 */
void gen_add_var (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name);
void gen_sub_var (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name);
void gen_mul_var (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name);
void gen_div_var (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name);
void gen_idiv_var (const char *dst_frame, const char *dst_name,
                   const char *src1_frame, const char *src1_name,
                   const char *src2_frame, const char *src2_name);
/** @} */

/**
 * @name Arithmetic (stack)
 * Take two values from the data stack and push the result.
 * @{
 */
void gen_adds (void);
void gen_subs (void);
void gen_muls (void);
void gen_divs (void);
void gen_idivs (void);
/** @} */

/**
 * @name Relational
 * LT, GT and EQ into a variable (bool) and their stack versions.
 * @{
 */
void gen_lt_var (const char *dst_frame, const char *dst_name,
                 const char *src1_frame, const char *src1_name,
                 const char *src2_frame, const char *src2_name);
void gen_gt_var (const char *dst_frame, const char *dst_name,
                 const char *src1_frame, const char *src1_name,
                 const char *src2_frame, const char *src2_name);
void gen_eq_var (const char *dst_frame, const char *dst_name,
                 const char *src1_frame, const char *src1_name,
                 const char *src2_frame, const char *src2_name);
void gen_lts (void);
void gen_gts (void);
void gen_eqs (void);
/** @} */

/**
 * @name Boolean
 * AND, OR and NOT into a variable and their stack versions.
 * @{
 */
void gen_and_var (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name);
void gen_or_var (const char *dst_frame, const char *dst_name,
                 const char *src1_frame, const char *src1_name,
                 const char *src2_frame, const char *src2_name);
void gen_not_var (const char *dst_frame, const char *dst_name,
                  const char *src_frame, const char *src_name);
void gen_ands (void);
void gen_ors (void);
void gen_nots (void);
/** @} */

/**
 * @name Conversions
 * INT2FLOAT, FLOAT2INT, INT2CHAR, STRI2INT, FLOAT2STR, INT2STR and stack
 * versions.
 * @{
 */
void gen_int2float_var (const char *dst_frame, const char *dst_name,
                        const char *src_frame, const char *src_name);
void gen_float2int_var (const char *dst_frame, const char *dst_name,
                        const char *src_frame, const char *src_name);
void gen_int2char_var (const char *dst_frame, const char *dst_name,
                       const char *src_frame, const char *src_name);
void gen_stri2int_var (const char *dst_frame, const char *dst_name,
                       const char *src1_frame, const char *src1_name,
                       const char *src2_frame, const char *src2_name);
void gen_float2str_var (const char *dst_frame, const char *dst_name,
                        const char *src_frame, const char *src_name);
void gen_int2str_var (const char *dst_frame, const char *dst_name,
                      const char *src_frame, const char *src_name);
void gen_int2floats (void);
void gen_float2ints (void);
void gen_int2chars (void);
void gen_stri2ints (void);
void gen_float2strs (void);
void gen_int2strs (void);
/** @} */

/**
 * @name Input and output
 * READ (type is "int", "float", "string" or "bool") and WRITE of a variable or
 * a constant.
 * @{
 */
void gen_read (const char *dst_frame, const char *dst_name, const char *type);
void gen_write_var (const char *src_frame, const char *src_name);
void gen_write_int (long long value);
void gen_write_float (double value);
void gen_write_string (const char *value);
void gen_write_bool (bool value);
void gen_write_nil (void);
/** @} */

/**
 * @name Strings
 * CONCAT, STRLEN, GETCHAR and SETCHAR.
 * @{
 */
void gen_concat (const char *dst_frame, const char *dst_name,
                 const char *src1_frame, const char *src1_name,
                 const char *src2_frame, const char *src2_name);
void gen_strlen (const char *dst_frame, const char *dst_name,
                 const char *src_frame, const char *src_name);
void gen_getchar (const char *dst_frame, const char *dst_name,
                  const char *src1_frame, const char *src1_name,
                  const char *src2_frame, const char *src2_name);
void gen_setchar (const char *dst_frame, const char *dst_name,
                  const char *idx_frame, const char *idx_name,
                  const char *src_frame, const char *src_name);
/** @} */

/**
 * @name Arrays
 * NEWARRAY, ARRAYGET and ARRAYSET; the _int variants take the index or size as
 * a constant.
 * @{
 */
void gen_newarray_var (const char *dst_frame, const char *dst_name,
                       const char *size_frame, const char *size_name);
void gen_newarray_int (const char *dst_frame, const char *dst_name, int size);

void gen_arrayget_var (const char *dst_frame, const char *dst_name,
                       const char *arr_frame, const char *arr_name,
                       const char *idx_frame, const char *idx_name);
void gen_arrayget_int (const char *dst_frame, const char *dst_name,
                       const char *arr_frame, const char *arr_name, int index);

void gen_arrayset_var (const char *arr_frame, const char *arr_name,
                       const char *idx_frame, const char *idx_name,
                       const char *src_frame, const char *src_name);
void gen_arrayset_int_idx (const char *arr_frame, const char *arr_name,
                           int index, const char *src_frame,
                           const char *src_name);
/** @} */

/**
 * @name Type instructions
 * TYPE, ISINT and their stack versions.
 * @{
 */
void gen_type_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name);
void gen_isint_var (const char *dst_frame, const char *dst_name,
                    const char *src_frame, const char *src_name);
void gen_types (void);
void gen_isints (void);
/** @} */

/**
 * @name Control flow
 * LABEL, JUMP, conditional jumps (also on the data stack) and EXIT.
 * @{
 */
void gen_label (const char *label_name);
void gen_jump (const char *label_name);
void gen_jumpifeq_var (const char *label_name, const char *src1_frame,
                       const char *src1_name, const char *src2_frame,
                       const char *src2_name);
void gen_jumpifneq_var (const char *label_name, const char *src1_frame,
                        const char *src1_name, const char *src2_frame,
                        const char *src2_name);
void gen_jumpifeqs (const char *label_name);
void gen_jumpifneqs (const char *label_name);
void gen_exit_var (const char *frame, const char *name);
void gen_exit_int (int exit_code);
/** @} */

/**
 * @name Debugging
 * BREAK and DPRINT of a variable or a constant.
 * @{
 */
void gen_break (void);
void gen_dprint_var (const char *src_frame, const char *src_name);
void gen_dprint_int (long long value);
void gen_dprint_float (double value);
void gen_dprint_string (const char *value);
void gen_dprint_bool (bool value);
void gen_dprint_nil (void);
/** @} */

/* ---------- high-level code generation ---------- */

/**
 * @brief Returns a new unique number used to build label names.
 * @return unique positive integer
 */
int codegen_next_label_id (void);

/**
 * @brief Starts the program: header, global helper variables, jump to main.
 * @note  Defines GF@%tmp1..%tmp3 and GF@%retval, then JUMP $$main so that
 *        the functions placed before @main are skipped.
 */
void codegen_program_start (void);

/**
 * @brief Generates all built-in functions and the $$wrap32 routine.
 * @note  Built-ins read their arguments from LF@%arg0.. (after PUSHFRAME)
 *        and return the result in GF@%retval. subStr exits with code 40 on
 *        bad indexes; division by zero (57) and chr out of range (58) are
 *        reported by the interpreter itself.
 */
void codegen_builtins (void);

/**
 * @brief Begins a function: label, PUSHFRAME, switch to the body buffer.
 * @param func_name  function name (label becomes $u_<name>)
 * @param is_main    true for @main (label $$main, creates its own frame)
 * @note  The body is stored separately so that the DEFVARs of all locals
 *        can be printed in front of it in codegen_func_end().
 */
void codegen_func_start (const char *func_name, bool is_main);

/**
 * @brief Ends a function: prints DEFVARs, then the body, then the epilogue.
 * @param is_main  true for @main (POPFRAME and EXIT 0), false for others
 *                 (return value () in GF@%retval, POPFRAME, RETURN)
 */
void codegen_func_end (bool is_main);

/**
 * @brief Start of if: pops the condition and jumps to else when it is false.
 * @param label_id  number from codegen_next_label_id()
 * @pre   A bool is on top of the data stack.
 */
void codegen_if_start (int label_id);

/**
 * @brief End of the then-branch: jump over else, define the else label.
 * @param label_id  same number as in codegen_if_start()
 */
void codegen_if_else (int label_id);

/**
 * @brief End of the whole if: defines the end label.
 * @param label_id  same number as in codegen_if_start()
 */
void codegen_if_end (int label_id);

/**
 * @brief Start of while: defines the label of the condition check.
 * @param label_id  number from codegen_next_label_id()
 */
void codegen_while_start (int label_id);

/**
 * @brief After the condition: leaves the loop when the condition is false.
 * @param label_id  same number as in codegen_while_start()
 * @pre   A bool is on top of the data stack.
 */
void codegen_while_cond (int label_id);

/**
 * @brief End of while: jumps back to the condition, defines the end label.
 * @param label_id  same number as in codegen_while_start()
 */
void codegen_while_end (int label_id);

/** @brief Pops two strings and pushes their concatenation (left + right). */
void codegen_concat_stack (void);

/** @brief a <= b on the stack, implemented as NOT (a > b). */
void codegen_les (void);

/** @brief a >= b on the stack, implemented as NOT (a < b). */
void codegen_ges (void);

/** @brief a != b on the stack, implemented as NOT (a == b). */
void codegen_neqs (void);

/**
 * @brief Registers a local variable of the current function.
 * @param name  IFJcode variable name (without the LF@ prefix)
 * @note  Its DEFVAR is printed once at the start of the function, so a
 *        variable is never defined inside a loop. Calling it twice with the
 *        same name is safe.
 */
void codegen_declare_var (const char *name);

/**
 * @brief Defines a variable and stores the value from the data stack in it.
 * @param name  IFJcode variable name
 * @pre   The initial value is on top of the data stack.
 */
void codegen_var_define (const char *name);

/**
 * @brief Declares a parameter and copies the argument into it.
 * @param name   IFJcode name of the parameter
 * @param index  position of the argument (0, 1, ...), read from LF@%arg<index>
 */
void codegen_func_param (const char *name, int index);

/**
 * @brief Builds a unique IFJcode name from a source name and a scope id.
 * @param dst       output buffer
 * @param size      size of @p dst
 * @param name      variable name from the source program
 * @param scope_id  number of the scope the variable belongs to
 * @note  IFJ26 allows shadowing, DEFVAR of one name twice is an error, so
 *        x in scope 3 becomes "x$3".
 */
void codegen_var_name (char *dst, size_t size, const char *name, int scope_id);

/**
 * @brief Calls a user-defined or built-in function.
 * @param name        function name
 * @param argc        number of arguments
 * @param is_builtin  true selects label $<name>, false selects $u_<name>
 * @pre   The arguments are on the data stack, first argument pushed first.
 * @post  The result is on top of the data stack.
 */
void codegen_call (const char *name, int argc, bool is_builtin);

/**
 * @brief return <expression>: stores the value in GF@%retval and leaves.
 * @pre   The value is on top of the data stack.
 * @note  In @main it ends the program with EXIT 0.
 */
void codegen_return_value (void);

/**
 * @brief return without a value: result is () (nil), then leaves.
 * @note  In @main it ends the program with EXIT 0.
 */
void codegen_return_unit (void);

/** @brief Pushes the value () of type Unit onto the data stack. */
void codegen_push_unit (void);

/** @brief Drops the top of the data stack (expression used as statement). */
void codegen_discard (void);

/** @brief Converts the second value from the top (left operand) Int -> Double.
 */
void codegen_int2float_second (void);

/**
 * @brief Unary minus, computed as 0 - x (or 0.0 - x).
 * @param is_float  true for Double, false for Int
 */
void codegen_neg (bool is_float);

/**
 * @brief Wraps the Int on top of the stack to 32 bits (Scala semantics).
 * @note  Call it after Int ADDS, SUBS, MULS and codegen_neg(false); the
 *        interpreter computes in 64 bits.
 */
void codegen_wrap_int (void);

/** @brief Success: prints the whole generated program to stdout. */
void codegen_program_finish (void);

/** @brief Compilation error: discards everything, nothing is printed. */
void codegen_abort (void);

#endif // IFJ_CODEGEN_H