/**
 * @file dynamic_string.h
 * @brief Dynamic character buffer for identifiers and string literals
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#ifndef DYNAMIC_STRING_H
#define DYNAMIC_STRING_H

#include <stddef.h>

/**
 * @brief Initial allocated capacity in bytes for a new DynamicString
 */
#define DS_INITIAL_CAPACITY 32

/**
 * @brief Error code returned when memory allocation fails
 */
#define DS_ERROR_INTERNAL 99

/**
 * @brief Error code returned on success
 */
#define DS_SUCCESS 0

/**
 * @brief Dynamically allocated character buffer
 */
typedef struct
{
  char *data;      // Pointer to null-terminated heap buffer
  size_t length;   // Number of characters stored (excluding '\0')
  size_t capacity; // Total allocated capacity in bytes (including '\0')
} DynamicString;

/**
 * @brief Initializes a DynamicString with default initial capacity.
 *
 * @param ds Pointer to DynamicString to initialize.
 * @return 0 on success, 99 on allocation failure.
 */
int ds_init (DynamicString *ds);

/**
 * @brief Appends a single character to the end of the DynamicString.
 *
 * @param ds Pointer to initialized DynamicString.
 * @param c Character to append.
 * @return 0 on success, 99 on reallocation failure.
 */
int ds_append_char (DynamicString *ds, char c);

/**
 * @brief Appends a null-terminated C-string to the end of the DynamicString.
 *
 * @param ds Pointer to initialized DynamicString.
 * @param str Null-terminated C-string to append.
 * @return 0 on success, 99 on reallocation failure.
 */
int ds_append_cstr (DynamicString *ds, const char *str);

/**
 * @brief Resets the DynamicString length to 0 while keeping allocated
 * capacity.
 *
 * @param ds Pointer to DynamicString to reset.
 */
void ds_clear (DynamicString *ds);

/**
 * @brief Transfers ownership of the underlying char* buffer to the caller
 * (e.g., Token.value.str_val) and resets the DynamicString to an uninitialized
 * state.
 *
 * @param ds Pointer to DynamicString.
 * @return Pointer to the heap-allocated null-terminated string.
 */
char *ds_take (DynamicString *ds);

/**
 * @brief Frees the underlying buffer and zeroes the DynamicString structure.
 *
 * @param ds Pointer to DynamicString to free.
 */
void ds_free (DynamicString *ds);

#endif // DYNAMIC_STRING_H
