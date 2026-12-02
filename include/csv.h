
#ifndef CSV_H
#define CSV_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct {
    FILE *file;
} CsvWriter;

bool csv_open(CsvWriter *writer, const char *file_path);

bool csv_write_row(CsvWriter *writer, const char *const fields[], size_t field_count);

bool csv_close(CsvWriter *writer);

#endif