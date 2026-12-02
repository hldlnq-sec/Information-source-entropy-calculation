
#include "compression.h"
#include "file.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>

#define TEST_FILE "compression_test_input.bin"
#define EMPTY_FILE "compression_test_empty.bin"

#define TEST_DATA_SIZE 8192
#define COMPRESSION_LEVEL 9

/*
    Создаёт тестовый файл и записывает в него данные.
*/
static bool create_test_file(
    const char *file_path,
    const unsigned char *data,
    size_t data_size
)
{
    if (file_path == NULL)
    {
        return false;
    }

    if (data == NULL && data_size > 0)
    {
        return false;
    }

    FILE *file = fopen(file_path, "wb");

    if (file == NULL)
    {
        perror("fopen");
        return false;
    }

    static const unsigned char empty_data = 0;

    const unsigned char *source =
        (data != NULL) ? data : &empty_data;

    size_t written = fwrite(source, 1, data_size, file);

    if (written != data_size)
    {
        perror("fwrite");
        fclose(file);
        return false;
    }

    if (fclose(file) != 0)
    {
        perror("fclose");
        return false;
    }

    return true;
}

/*
    Проверяет сжатие файла и восстановление исходных данных.
*/
static bool test_file_compression(void)
{
    printf("\n=== TEST: FILE COMPRESSION ===\n");

    bool success = false;

    unsigned char *original_data = NULL;
    unsigned char *decompressed_data = NULL;

    size_t original_size = 0;
    size_t decompressed_size = 0;

    CompressionResult result = {0};

    /*
        1. Подготавливаем исходные данные.
    */

    static const unsigned char pattern[] =
        "Information theory and entropy calculation. ";

    unsigned char test_data[TEST_DATA_SIZE];

    size_t pattern_size = sizeof(pattern) - 1;

    for (size_t i = 0; i < TEST_DATA_SIZE; i++)
    {
        test_data[i] = pattern[i % pattern_size];
    }

    /*
        2. Создаём тестовый файл.
    */

    if (!create_test_file(TEST_FILE, test_data, TEST_DATA_SIZE))
    {
        printf("[FAIL] Cannot create test file.\n");
        goto cleanup;
    }

    printf("[OK] Test file created.\n");

    /*
        3. Считываем исходный файл.
        Эти данные понадобятся для сравнения после распаковки.
    */

    if (read_file_bytes(TEST_FILE, &original_data, &original_size) != 0)
    {
        printf("[FAIL] Cannot read original file.\n");
        goto cleanup;
    }

    if (original_size != TEST_DATA_SIZE)
    {
        printf("[FAIL] Original file size is incorrect.\n");
        goto cleanup;
    }

    printf("[OK] Original file read: %zu bytes.\n", original_size);

    /*
        4. Сжимаем файл.
    */

    if (!compression_compress_file(
        TEST_FILE,
        COMPRESSION_LEVEL,
        &result
    ))
    {
        printf("[FAIL] File compression failed.\n");
        goto cleanup;
    }

    if (result.compressed_data == NULL)
    {
        printf("[FAIL] Compressed data pointer is NULL.\n");
        goto cleanup;
    }

    if (result.original_size != original_size)
    {
        printf("[FAIL] Original size in result is incorrect.\n");
        goto cleanup;
    }

    if (result.compressed_size == 0)
    {
        printf("[FAIL] Compressed size is zero.\n");
        goto cleanup;
    }

    printf("[OK] File compressed successfully.\n");

    /*
        5. Проверяем статистику сжатия.
    */

    double expected_ratio =
        (double)result.original_size /
        (double)result.compressed_size;

    double expected_reduction =
        (
            (double)result.original_size -
            (double)result.compressed_size
        ) / (double)result.original_size * 100.0;

    if (fabs(result.compression_ratio - expected_ratio) > 1e-10)
    {
        printf("[FAIL] Compression ratio is incorrect.\n");
        goto cleanup;
    }

    if (fabs(result.reduction_percent - expected_reduction) > 1e-10)
    {
        printf("[FAIL] Reduction percent is incorrect.\n");
        goto cleanup;
    }

    printf("[OK] Compression statistics are correct.\n");

    printf("\nCompression results:\n");
    printf("Original size:       %zu bytes\n", result.original_size);
    printf("Compressed size:     %zu bytes\n", result.compressed_size);
    printf("Compression ratio:   %.4f\n", result.compression_ratio);
    printf("Size reduction:      %.2f%%\n", result.reduction_percent);

    /*
        6. Выделяем память для восстановленных данных.
    */

    decompressed_data = malloc(original_size);

    if (decompressed_data == NULL)
    {
        printf("[FAIL] Cannot allocate decompression buffer.\n");
        goto cleanup;
    }

    /*
        7. Распаковываем сжатые данные.
    */

    if (!compression_decompress_data(
        result.compressed_data,
        result.compressed_size,
        decompressed_data,
        original_size,
        &decompressed_size
    ))
    {
        printf("[FAIL] Data decompression failed.\n");
        goto cleanup;
    }

    printf("[OK] Data decompressed successfully.\n");

    /*
        8. Проверяем размер восстановленных данных.
    */

    if (decompressed_size != original_size)
    {
        printf("[FAIL] Decompressed size does not match original size.\n");
        goto cleanup;
    }

    /*
        9. Сравниваем исходные и восстановленные байты.
    */

    if (memcmp(
        original_data,
        decompressed_data,
        original_size
    ) != 0)
    {
        printf("[FAIL] Decompressed data differs from original data.\n");
        goto cleanup;
    }

    printf("[OK] Original and decompressed data match exactly.\n");

    success = true;

cleanup:

    /*
        Освобождаем всю выделенную память.
    */

    free(original_data);
    free(decompressed_data);

    compression_result_free(&result);

    /*
        Удаляем временный тестовый файл.
    */

    remove(TEST_FILE);

    if (success)
    {
        printf("\n[PASS] FILE COMPRESSION TEST PASSED.\n");
    }
    else
    {
        printf("\n[FAIL] FILE COMPRESSION TEST FAILED.\n");
    }

    return success;
}

/*
    Проверяет обработку некорректного уровня сжатия.
*/
static bool test_invalid_compression_level(void)
{
    printf("\n=== TEST: INVALID COMPRESSION LEVEL ===\n");

    CompressionResult result = {0};

    bool status = compression_compress_file(
        TEST_FILE,
        10,
        &result
    );

    if (status)
    {
        printf("[FAIL] Invalid compression level was accepted.\n");
        compression_result_free(&result);
        return false;
    }

    if (result.compressed_data != NULL)
    {
        printf("[FAIL] Result contains unexpected allocated memory.\n");
        compression_result_free(&result);
        return false;
    }

    printf("[PASS] Invalid compression level rejected.\n");

    remove(TEST_FILE);

    return true;
}

/*
    Проверяет поведение при попытке сжатия пустого файла.
    Согласно текущей реализации, сжатие проходит,
    но расчёт статистики завершается ошибкой из-за нулевого
    исходного размера.
*/
static bool test_empty_file(void)
{
    printf("\n=== TEST: EMPTY FILE ===\n");

    CompressionResult result = {0};

    if (!create_test_file(EMPTY_FILE, NULL, 0))
    {
        printf("[FAIL] Cannot create empty file.\n");
        return false;
    }

    bool status = compression_compress_file(
        EMPTY_FILE,
        COMPRESSION_LEVEL,
        &result
    );

    remove(EMPTY_FILE);

    if (status)
    {
        printf("[FAIL] Empty file unexpectedly passed statistics.\n");
        compression_result_free(&result);
        return false;
    }

    if (result.compressed_data != NULL ||
        result.original_size != 0 ||
        result.compressed_size != 0)
    {
        printf("[FAIL] Result was not cleaned after failure.\n");
        compression_result_free(&result);
        return false;
    }

    printf("[PASS] Empty file handled as expected.\n");

    return true;
}

/*
    Главная функция тестовой программы.
*/
int main(void)
{
    printf("====================================\n");
    printf("       COMPRESSION MODULE TESTS     \n");
    printf("====================================\n");

    int passed = 0;
    int failed = 0;

    if (test_file_compression())
    {
        passed++;
    }
    else
    {
        failed++;
    }

    if (test_invalid_compression_level())
    {
        passed++;
    }
    else
    {
        failed++;
    }

    if (test_empty_file())
    {
        passed++;
    }
    else
    {
        failed++;
    }

    printf("\n====================================\n");
    printf("             TEST SUMMARY           \n");
    printf("====================================\n");

    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);

    if (failed == 0)
    {
        printf("\nALL COMPRESSION TESTS PASSED!\n");
        return 0;
    }

    printf("\nSOME COMPRESSION TESTS FAILED!\n");

    return 1;
}
