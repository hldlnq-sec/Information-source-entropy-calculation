#ifndef COMPRESSION_H
#define COMPRESSION_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    unsigned char *compressed_data;

    size_t original_size;
    size_t compressed_size;

    double compression_ratio;
    double reduction_percent;

} CompressionResult;

bool compression_compress_data(const unsigned char *data, size_t data_size, int compression_level, CompressionResult *result);

bool compression_calculate_statistics(CompressionResult *result);

bool compression_decompress_data(const unsigned char *compressed_data, size_t compressed_size, unsigned char *decompressed_data, size_t decompressed_capacity, size_t *decompressed_size);

bool compression_compress_file(const char *file_path, int compression_level, CompressionResult *result);

void compression_result_free(CompressionResult *result);

#endif