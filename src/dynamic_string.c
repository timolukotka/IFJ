/**
 * @file dynamic_string.c
 * @brief Implementation of dynamic character buffer for identifiers and string literals
 * Project: IFJ26 Compiler
 * @author <Timotej Lukotka> <xlukott00>
 */

#include "dynamic_string.h"

#include <stdlib.h>
#include <string.h>

int ds_init(DynamicString *ds)
{
    if (ds == NULL) {
        return DS_ERROR_INTERNAL;
    }

    ds->data = (char *)malloc(DS_INITIAL_CAPACITY);
    if (ds->data == NULL) {
        ds->length = 0;
        ds->capacity = 0;
        return DS_ERROR_INTERNAL;
    }

    ds->data[0] = '\0';
    ds->length = 0;
    ds->capacity = DS_INITIAL_CAPACITY;
    return DS_SUCCESS;
}

/* AI-assisted. Prompt: "write ds_append_char and ds_append_cstr so they double the buffer capacity with realloc when full and return 99 if it fails" */
int ds_append_char(DynamicString *ds, char c)
{
    if (ds == NULL || ds->data == NULL) {
        return DS_ERROR_INTERNAL;
    }

    if (ds->length + 1 >= ds->capacity) {
        size_t new_capacity = ds->capacity * 2;
        if (new_capacity < DS_INITIAL_CAPACITY) {
            new_capacity = DS_INITIAL_CAPACITY;
        }
        char *new_data = (char *)realloc(ds->data, new_capacity);
        if (new_data == NULL) {
            return DS_ERROR_INTERNAL;
        }
        ds->data = new_data;
        ds->capacity = new_capacity;
    }

    ds->data[ds->length] = c;
    ds->length++;
    ds->data[ds->length] = '\0';
    return DS_SUCCESS;
}

int ds_append_cstr(DynamicString *ds, const char *str)
{
    if (ds == NULL || ds->data == NULL || str == NULL) {
        return DS_ERROR_INTERNAL;
    }

    size_t str_len = strlen(str);
    if (ds->length + str_len + 1 > ds->capacity) {
        size_t new_capacity = ds->capacity;
        while (ds->length + str_len + 1 > new_capacity) {
            new_capacity *= 2;
        }
        char *new_data = (char *)realloc(ds->data, new_capacity);
        if (new_data == NULL) {
            return DS_ERROR_INTERNAL;
        }
        ds->data = new_data;
        ds->capacity = new_capacity;
    }

    memcpy(ds->data + ds->length, str, str_len);
    ds->length += str_len;
    ds->data[ds->length] = '\0';
    return DS_SUCCESS;
}

void ds_clear(DynamicString *ds)
{
    if (ds != NULL && ds->data != NULL) {
        ds->length = 0;
        ds->data[0] = '\0';
    }
}

char *ds_take(DynamicString *ds)
{
    if (ds == NULL) {
        return NULL;
    }

    char *result = ds->data;
    ds->data = NULL;
    ds->length = 0;
    ds->capacity = 0;
    return result;
}

void ds_free(DynamicString *ds)
{
    if (ds != NULL) {
        free(ds->data);
        ds->data = NULL;
        ds->length = 0;
        ds->capacity = 0;
    }
}
