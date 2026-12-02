#include "../include/csv.h"
#include <string.h>

bool csv_open(CsvWriter *writer, const char *file_path)
{
    if (writer == NULL || file_path == NULL)
    {
        return false;
    }

    if (file_path[0] == '\0')
    {
        return false;
    }

    if (writer->file != NULL)
    {
        return false;
    }

    writer->file = fopen(file_path, "w");

    if (writer->file == NULL)
    {
        return false;
    }

    return true;
}



bool csv_write_row(CsvWriter *writer, const char *const fields[], size_t field_count)
{
    if (writer == NULL || writer->file == NULL)
    {
        return false;
    }

    if (fields == NULL && field_count > 0)
    {
        return false;
    }

    for (size_t i = 0; i < field_count; i++)
    {
        const char *field = fields[i];

        if (field == NULL)
        {
            field = "";
        }

        bool needs_quotes = false;

        for (size_t j = 0; field[j] != '\0'; j++)
        {
            if (field[j] == ',' || field[j] == '"' || field[j] == '\n' || field[j] == '\r')
            {
                needs_quotes = true;
                break;
            }
        }

        if (needs_quotes)
        {
            if (fputc('"', writer->file) == EOF)
            {
                return false;
            }
        }

        for (size_t j = 0; field[j] != '\0'; j++)
        {
            if (field[j] == '"')
            {
                if (fputc('"', writer->file) == EOF)
                {
                    return false;
                }
            }

            if (fputc(field[j], writer->file) == EOF)
            {
                return false;
            }
        }

        if (needs_quotes)
        {
            if (fputc('"', writer->file) == EOF)
            {
                return false;
            }
        }

        if (i + 1 < field_count)
        {
            if (fputc(',', writer->file) == EOF)
            {
                return false;
            }
        }
    }

    if (fputc('\n', writer->file) == EOF)
    {
        return false;
    }

    return true;
}

bool csv_close(CsvWriter *writer)
{
    if (writer == NULL || writer->file == NULL)
    {
        return false;
    }

    FILE *file = writer->file;

    writer->file = NULL;

    if (fclose(file) != 0)
    {
        return false;
    }

    return true;
}
