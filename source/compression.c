#include "../include/compression.h"
#include "../include/file.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include <limits.h>

#include <zlib.h>

bool compression_compress_data(const unsigned char *data, size_t data_size, int compression_level, CompressionResult *result)
{
    if (data == NULL && data_size > 0) return false;
    if (result == NULL) return false;
    if (compression_level < 0 || compression_level > 9) return false;
    if ((uintmax_t)data_size > (uintmax_t)ULONG_MAX) return false;

    uLong source_size = (uLong)data_size;

    static const unsigned char empty_data = 0;
    const unsigned char *source_data = (data != NULL) ? data : &empty_data;

    uLong buffer_size = compressBound(source_size);

    if (buffer_size == 0 || buffer_size < source_size) return false;

    unsigned char *compressed_buffer = malloc((size_t)buffer_size);

    if (compressed_buffer == NULL) return false;

    uLongf compressed_size = (uLongf)buffer_size;

    int status = compress2(compressed_buffer, &compressed_size, source_data, source_size, compression_level);

    if (status != Z_OK) 
    {
        free(compressed_buffer);
        return false;
    }

    result->compressed_data = compressed_buffer;
    result->original_size = data_size;
    result->compressed_size = (size_t)compressed_size;

    result->compression_ratio = 0.0;
    result->reduction_percent = 0.0;

    return true;
}

bool compression_calculate_statistics(CompressionResult *result)
{
    if (result == NULL) return false;
    if (result->original_size == 0) return false;
    if (result->compressed_size == 0) return false;

    result->compression_ratio = (double)result->original_size / (double)result->compressed_size;
    result->reduction_percent = ((double)result->original_size - (double)result->compressed_size) / (double)result->original_size * 100.0;

    return true;
}

bool compression_decompress_data(const unsigned char *compressed_data, size_t compressed_size, unsigned char *decompressed_data, size_t decompressed_capacity, size_t *decompressed_size)
{
    if (compressed_data == NULL) return false;
    if ((uintmax_t)compressed_size > (uintmax_t)ULONG_MAX) return false;
    if ((uintmax_t)decompressed_capacity > (uintmax_t)ULONG_MAX) return false;
    if (decompressed_data == NULL) return false;
    if (decompressed_size == NULL) return false;

    uLongf output_size = (uLongf)decompressed_capacity;

    int status = uncompress(decompressed_data, &output_size, compressed_data, (uLong)compressed_size);
    if (status != Z_OK) return false;

    *decompressed_size = (size_t)output_size;

    return true;
}

bool compression_compress_file(const char *file_path, int compression_level, CompressionResult *result)
{
    if (file_path == NULL) return false;
    if (result == NULL) return false;
    if (compression_level < 0 || compression_level > 9) return false;

    *result = (CompressionResult){0};

    unsigned char *file_data = NULL;
    size_t file_size = 0;

    if (read_file_bytes(file_path, &file_data, &file_size) != 0) return false;

    if (!compression_compress_data(file_data, file_size, compression_level, result))
    {
        free(file_data);
        file_data = NULL;
        return false;
    }

    free(file_data);
    file_data = NULL;

    if (!compression_calculate_statistics(result))
    {
        compression_result_free(result);
        return false;
    }

    return true;
}

void compression_result_free(CompressionResult *result)
{
    if (result == NULL) return;

    free(result->compressed_data);
    result->compressed_data = NULL;

    *result = (CompressionResult){0};
}