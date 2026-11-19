/* Project IFJ26, Author: Matúš Heldi (xheldim00) */

#include "semantics.h"
#include "symtable.h"

//Symbol table instance managed by semantic analyzer
static sym_table_t symtable;
static bool symtable_initialized = false;

/*
 *Checks whether the @main function signature conforms to IFj26:
 * - Must have 0 parameters (returns ERR_SEM_PARAM / 5 if not)
 * - Must return Unit (returns ERR_SEM_TYPE / 6 if not)
 */
int sem_check_main(int param_count, TokenType return_type) {
  if (param_count != 0) {
      return ERR_SEM_PARAM; //Error 5
    }

  if (return_type != TOKEN_TYPE_UNIT) {
    return ERR_SEM_TYPE;
  }

  return ERR_OK;
}

/*
 *Initializes semantic analyzer and symbol table
 */
int sem_init(void) {
  if (!init_symtable (&symtable)) {
      return ERR_INTERNAL;
  }
  symtable_initialized = true;
  return ERR_OK;
}

/*
 *Cleans up semantic analyzer and frees symbol table
 */
void sem_cleanup(void) {
  if (symtable_initialized) {
      symtable_delete_table(&symtable);
      symtable_initialized = false;
  }
}

/*
 *Enters a new scope (entering function body, if branch, while loop)
 */
int sem_enter_scope(void) {
  if (!symtable_enter_scope (&symtable)) {
      return ERR_INTERNAL; //Error 99
  }
  return ERR_OK;

}

/*
 *Leaves the current scope
 */
void sem_exit_scope(void) {
  symtable_exit_scope (&symtable);
}
