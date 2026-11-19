// project: IFJ26 Compiler
// Author: Petronela Slaninakova <xslanip00>

#ifndef IFJ_CODEGEN_H
#define IFJ_CODEGEN_H

#include <stdbool.h>
#include <stdio.h>
#include <stddef.h>

// writes the mandatory .IFJcode26 header to the output buffer
void gen_header (void);

// helper function for escaping
void print_escaped_string (const char *str);

// frames operations
void gen_createframe (void);
void gen_pushframe (void);
void gen_popframe (void);
void gen_defvar (const char *frame, const char *name);
void gen_call (const char *label_name);
void gen_return (void);

// instruction MOVE for every data type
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

// data stack operations
void gen_pushs_var (const char *frame, const char *name);
void gen_pushs_int (long long value);
void gen_pushs_float (double value);
void gen_pushs_string (const char *value);
void gen_pushs_bool (bool value);
void gen_pushs_nil (void);

void gen_pops (const char *frame, const char *name);
void gen_clears (void);

// arithmetic, relational, boolean and conversion instructions
// three-address arithmetic instructions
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

// stack-based arithmetic instructions
void gen_adds (void);
void gen_subs (void);
void gen_muls (void);
void gen_divs (void);
void gen_idivs (void);

// relational instructions (three-address & stack)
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

// boolean instructions (three-address & stack)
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

// conversion instructions (three-address & stack)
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

// input/output instructions
void gen_read (const char *dst_frame, const char *dst_name, const char *type);

void gen_write_var (const char *src_frame, const char *src_name);
void gen_write_int (long long value);
void gen_write_float (double value);
void gen_write_string (const char *value);
void gen_write_bool (bool value);
void gen_write_nil (void);

// string operations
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

// array operations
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

// type operations
void gen_type_var (const char *dst_frame, const char *dst_name,
                   const char *src_frame, const char *src_name);
void gen_isint_var (const char *dst_frame, const char *dst_name,
                    const char *src_frame, const char *src_name);

void gen_types (void);
void gen_isints (void);

// control flow instructions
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

// debugging instructions
void gen_break (void);

void gen_dprint_var (const char *src_frame, const char *src_name);
void gen_dprint_int (long long value);
void gen_dprint_float (double value);
void gen_dprint_string (const char *value);
void gen_dprint_bool (bool value);
void gen_dprint_nil (void);

// high-level code generation helpers
int codegen_next_label_id (void);
void codegen_program_start (void);

void codegen_builtins (void);

// control flow & function helpers
void codegen_func_start (const char *func_name, bool is_main);
void codegen_func_end (bool is_main);

void codegen_if_start (int label_id);
void codegen_if_else (int label_id);
void codegen_if_end (int label_id);

void codegen_while_start (int label_id);
void codegen_while_cond (int label_id);
void codegen_while_end (int label_id);

// Stack helpers for operations not natively available as stack instructions
void codegen_concat_stack (void);
void codegen_les (void);
void codegen_ges (void);
void codegen_neqs (void);

// local variables
void codegen_declare_var (const char *name);
void codegen_var_define (const char *name);
void codegen_func_param (const char *name, int index);
void codegen_var_name (char *dst, size_t size, const char *name, int scope_id);

// calls and returns
void codegen_call (const char *name, int argc, bool is_builtin);
void codegen_return_value (void);
void codegen_return_unit (void);
void codegen_push_unit (void);
void codegen_discard (void);

// expressions
void codegen_int2float_second (void);
void codegen_neg (bool is_float);
void codegen_wrap_int (void);

// end of generation
void codegen_program_finish (void);
void codegen_abort (void);

#endif // IFJ_CODEGEN_H
