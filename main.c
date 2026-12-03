/*
 * Главная программа расчёта энтропии источников информации.
 * Сборка из корня проекта (GCC / MSYS2 UCRT64):
 * gcc -std=c17 -Wall -Wextra -Wpedantic -Werror -Iinclude -Ithird_party \
 *   main.c source/file.c source/entropy.c source/analysis.c \
 *   source/image.c source/compression.c source/csv.c -o entropy.exe -lm -lz
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <errno.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIRECTORY(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MAKE_DIRECTORY(path) mkdir(path, 0775)
#endif

#include "include/file.h"
#include "include/entropy.h"
#include "include/analysis.h"
#include "include/image.h"
#include "include/compression.h"
#include "include/csv.h"

#define BYTE_ALPHABET_SIZE 256
#define TOKEN_TYPE_COUNT 8
#define COMPRESSION_LEVEL 9
#define RESULTS_DIRECTORY "results"

static const char *input_files[] = {
    "data/test_entropy.txt",
    "data/sample_analysis.py",
    "data/test_image.bmp",
    "data/test_image.png",
    "data/test_image.jpg"
};

static const char *token_names[TOKEN_TYPE_COUNT] = {
    "IDENTIFIER", "NUMBER", "STRING", "OPERATOR",
    "PUNCTUATION", "NEWLINE", "INDENT", "DEDENT"
};

typedef struct {
    const char *path;
    const char *kind;
    size_t size;
    double byte_entropy;
    double max_byte_entropy;
    double absolute_redundancy;
    double relative_redundancy;
    size_t token_count;
    double token_entropy;
    double token_block2_entropy;
    double token_block3_entropy;
    double token_conditional_entropy;
    int width;
    int height;
    double pixel_entropy;
    double horizontal_entropy;
    double vertical_entropy;
    size_t compressed_size;
    double compression_ratio;
    double reduction_percent;
    bool text_ok;
    bool image_ok;
    bool compression_ok;
} FileStats;

static const char *basename_of(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') name = p + 1;
    }
    return name;
}

static bool has_suffix(const char *text, const char *suffix)
{
    size_t n = strlen(text), m = strlen(suffix);
    return n >= m && strcmp(text + n - m, suffix) == 0;
}

static const char *detect_kind(const char *path)
{
    if (has_suffix(path, ".txt"))
    {
        return "text";
    }

    if (has_suffix(path, ".py"))
    {
        return "python";
    }

    if (has_suffix(path, ".c") || has_suffix(path, ".h"))
    {
        return "text";
    }

    if (has_suffix(path, ".bmp") ||
        has_suffix(path, ".png") ||
        has_suffix(path, ".jpg") ||
        has_suffix(path, ".jpeg"))
    {
        return "image";
    }

    return "binary";
}

static bool ensure_results_directory(void)
{
    if (MAKE_DIRECTORY(RESULTS_DIRECTORY) == 0 || errno == EEXIST) return true;
    perror("Не удалось создать папку results");
    return false;
}

static bool open_csv(CsvWriter *writer, const char *filename,
                     const char *const header[], size_t columns)
{
    *writer = (CsvWriter){0};
    if (!csv_open(writer, filename)) {
        fprintf(stderr, "Не удалось открыть %s\n", filename);
        return false;
    }
    if (!csv_write_row(writer, header, columns)) {
        fprintf(stderr, "Не удалось записать заголовок %s\n", filename);
        (void)csv_close(writer);
        return false;
    }
    return true;
}

/* Освобождение TokenSequence: в analysis.c такая функция сейчас static. */
static void free_tokens(TokenSequence *sequence)
{
    if (sequence == NULL) return;
    if (sequence->tokens != NULL) {
        for (size_t i = 0; i < sequence->length; ++i)
            free(sequence->tokens[i].symbols);
    }
    free(sequence->tokens);
    sequence->tokens = NULL;
    sequence->length = 0;
    sequence->capacity = 0;
}

static bool write_byte_distribution(CsvWriter *writer, const char *filename,
                                    const size_t counts[BYTE_ALPHABET_SIZE],
                                    size_t total)
{
    char symbol[24], count[32], probability[48];
    for (size_t i = 0; i < BYTE_ALPHABET_SIZE; ++i) {
        if (counts[i] == 0) continue;
        (void)snprintf(symbol, sizeof(symbol), "%zu", i);
        (void)snprintf(count, sizeof(count), "%zu", counts[i]);
        (void)snprintf(probability, sizeof(probability), "%.12f",
                       (double)counts[i] / (double)total);
        const char *row[] = { filename, "byte", symbol, count, probability };
        if (!csv_write_row(writer, row, 5)) return false;
    }
    return true;
}

static bool analyze_text(
    const unsigned char *data,
    size_t size,
    FileStats *stats,
    CsvWriter *frequency_csv
)
{
    DecodedText decoded = {0};
    TokenSequence sequence = {0};

    size_t type_counts[TOKEN_TYPE_COUNT] = {0};
    size_t *type_sequence = NULL;

    bool ok = false;

    if (decode_text(data, size, &decoded) != 0)
    {
        fprintf(
            stderr,
            "Не удалось декодировать Python-файл: %s\n",
            stats->path
        );

        goto cleanup;
    }

    if (tokenize_python_source(&decoded, &sequence) != 0)
    {
        fprintf(
            stderr,
            "Ошибка токенизации Python-файла: %s\n",
            stats->path
        );

        goto cleanup;
    }

    if (sequence.length > 0)
    {
        type_sequence = malloc(
            sequence.length * sizeof(size_t)
        );

        if (type_sequence == NULL)
        {
            goto cleanup;
        }
    }

    for (size_t i = 0; i < sequence.length; i++)
    {
        size_t type = (size_t)sequence.tokens[i].type;

        if (type >= TOKEN_TYPE_COUNT)
        {
            goto cleanup;
        }

        type_sequence[i] = type;
        type_counts[type]++;
    }

    stats->token_count = sequence.length;

    if (sequence.length > 0)
    {
        if (entropy_from_counts(
                type_counts,
                TOKEN_TYPE_COUNT,
                &stats->token_entropy
            ) != 0)
        {
            goto cleanup;
        }
    }

    /*
     * Энтропия блоков длины 2.
     */

    if (sequence.length >= 2)
    {
        if (block_entropy(
                type_sequence,
                sequence.length,
                2,
                &stats->token_block2_entropy
            ) != 0)
        {
            goto cleanup;
        }

        /*
         * Условная энтропия H(X_i | X_{i-1}).
         */

        if (conditional_entropy(
                type_sequence,
                sequence.length,
                1,
                &stats->token_conditional_entropy
            ) != 0)
        {
            goto cleanup;
        }
    }

    /*
     * Энтропия блоков длины 3.
     */

    if (sequence.length >= 3)
    {
        if (block_entropy(
                type_sequence,
                sequence.length,
                3,
                &stats->token_block3_entropy
            ) != 0)
        {
            goto cleanup;
        }
    }

    /*
     * Записываем частоты типов токенов в CSV.
     */

    for (size_t i = 0; i < TOKEN_TYPE_COUNT; i++)
    {
        if (type_counts[i] == 0)
        {
            continue;
        }

        char count[32];
        char probability[48];

        (void)snprintf(
            count,
            sizeof(count),
            "%zu",
            type_counts[i]
        );

        (void)snprintf(
            probability,
            sizeof(probability),
            "%.12f",
            (double)type_counts[i] / (double)sequence.length
        );

        const char *row[] = {
            basename_of(stats->path),
            "python_token_type",
            token_names[i],
            count,
            probability
        };

        if (!csv_write_row(frequency_csv, row, 5))
        {
            goto cleanup;
        }
    }

    stats->text_ok = true;
    ok = true;

cleanup:

    free(type_sequence);

    free_tokens(&sequence);

    free_decoded_text(&decoded);

    return ok;
}

static bool analyze_image(const char *path, FileStats *stats,
                          CsvWriter *histogram_csv)
{
    ImageData image = {0};
    int histogram[256] = {0};
    size_t counts[256] = {0};
    bool ok = false;

    if (!image_load_grayscale(path, &image)) goto cleanup;
    if (!image_calculate_histogram(&image, histogram)) goto cleanup;

    size_t pixels = (size_t)image.width * (size_t)image.height;
    for (size_t i = 0; i < 256; ++i) counts[i] = (size_t)histogram[i];
    if (entropy_from_counts(counts, 256, &stats->pixel_entropy) != 0)
        goto cleanup;

    stats->width = image.width;
    stats->height = image.height;
    stats->image_ok = true;
    if (!image_calculate_horizontal_entropy(&image, &stats->horizontal_entropy))
        stats->horizontal_entropy = NAN;
    if (!image_calculate_vertical_entropy(&image, &stats->vertical_entropy))
        stats->vertical_entropy = NAN;

    for (size_t i = 0; i < 256; ++i) {
        char value[24], count[32], probability[48];
        (void)snprintf(value, sizeof(value), "%zu", i);
        (void)snprintf(count, sizeof(count), "%d", histogram[i]);
        (void)snprintf(probability, sizeof(probability), "%.12f",
                       (double)histogram[i] / (double)pixels);
        const char *row[] = { basename_of(path), value, count, probability };
        if (!csv_write_row(histogram_csv, row, 4)) goto cleanup;
    }
    ok = true;

cleanup:
    image_free(&image);
    if (!ok) fprintf(stderr, "Ошибка анализа изображения %s\n", path);
    return ok;
}

static bool compression_round_trip(const unsigned char *original, size_t size,
                                   const CompressionResult *compressed)
{
    unsigned char *restored = malloc(size > 0 ? size : 1);
    if (restored == NULL) return false;
    size_t restored_size = 0;
    bool ok = compression_decompress_data(
        compressed->compressed_data, compressed->compressed_size,
        restored, size, &restored_size);
    if (ok) ok = restored_size == size && memcmp(original, restored, size) == 0;
    free(restored);
    return ok;
}

static bool analyze_compression(const unsigned char *data, size_t size,
                                FileStats *stats, CsvWriter *compression_csv,
                                CsvWriter *validation_csv)
{
    CompressionResult result = {0};
    bool ok = false;
    if (!compression_compress_data(data, size, COMPRESSION_LEVEL, &result))
        goto cleanup;
    if (!compression_calculate_statistics(&result)) goto cleanup;

    stats->compressed_size = result.compressed_size;
    stats->compression_ratio = result.compression_ratio;
    stats->reduction_percent = result.reduction_percent;
    stats->compression_ok = true;

    char original[32], compressed[32], ratio[48], reduction[48], level[8];
    (void)snprintf(original, sizeof(original), "%zu", size);
    (void)snprintf(compressed, sizeof(compressed), "%zu", result.compressed_size);
    (void)snprintf(ratio, sizeof(ratio), "%.8f", result.compression_ratio);
    (void)snprintf(reduction, sizeof(reduction), "%.8f", result.reduction_percent);
    (void)snprintf(level, sizeof(level), "%d", COMPRESSION_LEVEL);
    const char *row[] = { basename_of(stats->path), original, compressed,
                          ratio, reduction, level, "DEFLATE" };
    if (!csv_write_row(compression_csv, row, 7)) goto cleanup;

    bool restored = compression_round_trip(data, size, &result);
    const char *validation[] = {
        basename_of(stats->path), "DEFLATE round-trip",
        restored ? "PASS" : "FAIL",
        "Распакованные байты должны совпадать с исходными"
    };
    if (!csv_write_row(validation_csv, validation, 4)) goto cleanup;
    ok = restored;

cleanup:
    compression_result_free(&result);
    if (!ok) fprintf(stderr, "Ошибка сжатия/проверки %s\n", stats->path);
    return ok;
}

int main(void)
{
    CsvWriter summary_csv = {0}, frequency_csv = {0}, image_csv = {0};
    CsvWriter compression_csv = {0}, validation_csv = {0};
    size_t processed = 0, failures = 0;

    const char *summary_header[] = {
        "file", "type", "size_bytes", "byte_entropy_bits_per_byte",
        "max_byte_entropy", "absolute_redundancy", "relative_redundancy",
        "token_count", "token_type_entropy", "token_block2_entropy",
        "token_block3_entropy", "token_conditional_entropy_order1", "image_width",
        "image_height", "pixel_entropy_bits_per_pixel", "horizontal_conditional_entropy",
        "vertical_conditional_entropy"
    };
    const char *frequency_header[] = {
        "file", "distribution", "symbol_or_token", "count", "probability"
    };
    const char *image_header[] = {
        "file", "grayscale_value", "frequency", "probability"
    };
    const char *compression_header[] = {
        "file", "original_size", "compressed_size", "compression_ratio",
        "reduction_percent", "compression_level", "algorithm"
    };
    const char *validation_header[] = { "file", "test", "result", "description" };

    if (!ensure_results_directory()) return EXIT_FAILURE;
    if (!open_csv(&summary_csv, RESULTS_DIRECTORY "/experimental_summary.csv",
                  summary_header, 17) ||
        !open_csv(&frequency_csv, RESULTS_DIRECTORY "/frequency_distributions.csv",
                  frequency_header, 5) ||
        !open_csv(&image_csv, RESULTS_DIRECTORY "/image_grayscale_histograms.csv",
                  image_header, 4) ||
        !open_csv(&compression_csv, RESULTS_DIRECTORY "/deflate_compression.csv",
                  compression_header, 7) ||
        !open_csv(&validation_csv, RESULTS_DIRECTORY "/validation_tests.csv",
                  validation_header, 4)) {
        failures++;
        goto cleanup;
    }

    printf("=== INFORMATION SOURCE ENTROPY ANALYSIS ===\n");
    const size_t file_count = sizeof(input_files) / sizeof(input_files[0]);

    for (size_t f = 0; f < file_count; ++f) {
        FileStats stats = {0};
        stats.path = input_files[f];
        stats.kind = detect_kind(stats.path);
        unsigned char *data = NULL;
        size_t size = 0;
        size_t byte_counts[BYTE_ALPHABET_SIZE] = {0};
        bool file_ok = true;

        printf("\nОбработка: %s\n", stats.path);
        if (read_file_bytes(stats.path, &data, &size) != 0) {
            fprintf(stderr, "Не удалось прочитать %s\n", stats.path);
            failures++;
            continue;
        }
        stats.size = size;

        for (size_t i = 0; i < size; ++i) byte_counts[data[i]]++;
        if (size > 0) {
            if (entropy_from_counts(byte_counts, BYTE_ALPHABET_SIZE,
                                    &stats.byte_entropy) != 0 ||
                max_entropy(BYTE_ALPHABET_SIZE, &stats.max_byte_entropy) != 0 ||
                calculate_redundancy(stats.byte_entropy, stats.max_byte_entropy,
                                     &stats.absolute_redundancy,
                                     &stats.relative_redundancy) < 0) {
                file_ok = false;
            }
            if (!write_byte_distribution(&frequency_csv, basename_of(stats.path),
                                         byte_counts, size)) file_ok = false;
        }

        if (strcmp(stats.kind, "python") == 0)
        {
            if (!analyze_text(
                    data,
                    size,
                    &stats,
                    &frequency_csv
                ))
            {
                fprintf(
                    stderr,
                    "Ошибка анализа Python-файла: %s\n",
                    stats.path
                );

                file_ok = false;
            }
        }
        else if (strcmp(stats.kind, "image") == 0)
        {
            if (!analyze_image(
                    stats.path,
                    &stats,
                    &image_csv
                ))
            {
                file_ok = false;
            }
        }

        if (size > 0 && !analyze_compression(data, size, &stats,
                                             &compression_csv, &validation_csv))
            file_ok = false;

        size_t histogram_sum = 0;
        for (size_t i = 0; i < BYTE_ALPHABET_SIZE; ++i) histogram_sum += byte_counts[i];
        const char *histogram_check[] = {
            basename_of(stats.path), "byte histogram sum",
            histogram_sum == size ? "PASS" : "FAIL",
            "Сумма частот байтов должна равняться размеру файла"
        };
        if (!csv_write_row(&validation_csv, histogram_check, 4)) file_ok = false;

        char size_s[32], entropy_s[48], max_s[48], abs_s[48], rel_s[48];
        char tokens_s[32];
        char token_entropy_s[48];
        char token_block2_s[48];
        char token_block3_s[48];
        char token_conditional_s[48];
        char width_s[24];
        char height_s[24];
        char pixel_s[48], horizontal_s[48], vertical_s[48];
        (void)snprintf(size_s, sizeof(size_s), "%zu", stats.size);
        (void)snprintf(entropy_s, sizeof(entropy_s), "%.10f", stats.byte_entropy);
        (void)snprintf(max_s, sizeof(max_s), "%.10f", stats.max_byte_entropy);
        (void)snprintf(abs_s, sizeof(abs_s), "%.10f", stats.absolute_redundancy);
        (void)snprintf(rel_s, sizeof(rel_s), "%.10f", stats.relative_redundancy);
        (void)snprintf(tokens_s, sizeof(tokens_s), "%zu", stats.token_count);
        (void)snprintf(token_entropy_s, sizeof(token_entropy_s), "%.10f", stats.token_entropy);
        (void)snprintf(token_block2_s, sizeof(token_block2_s), "%.10f", stats.token_block2_entropy);
        (void)snprintf(token_block3_s, sizeof(token_block3_s), "%.10f", stats.token_block3_entropy);

        (void)snprintf(token_conditional_s, sizeof(token_conditional_s), "%.10f", stats.token_conditional_entropy);
        (void)snprintf(width_s, sizeof(width_s), "%d", stats.width);
        (void)snprintf(height_s, sizeof(height_s), "%d", stats.height);
        (void)snprintf(pixel_s, sizeof(pixel_s), "%.10f", stats.pixel_entropy);
        (void)snprintf(horizontal_s, sizeof(horizontal_s), "%.10f", stats.horizontal_entropy);
        (void)snprintf(vertical_s, sizeof(vertical_s), "%.10f", stats.vertical_entropy);

        const char *summary_row[] = 
        {
            basename_of(stats.path),
            stats.kind,
            size_s,
            entropy_s,
            max_s,
            abs_s,
            rel_s,
            stats.text_ok ? tokens_s : "",
            stats.text_ok ? token_entropy_s : "",
            stats.text_ok ? token_block2_s : "",
            stats.text_ok ? token_block3_s : "",
            stats.text_ok ? token_conditional_s : "",
            stats.image_ok ? width_s : "",
            stats.image_ok ? height_s : "",
            stats.image_ok ? pixel_s : "",
            stats.image_ok ? horizontal_s : "",
            stats.image_ok ? vertical_s : ""
        };
        if (!csv_write_row(&summary_csv, summary_row, 17)) file_ok = false;

        printf("Размер: %zu байт; H(байтов): %.6f бит/байт\n", stats.size, stats.byte_entropy);
        if (stats.text_ok)
        {
            printf("Python: токенов %zu; H1: %.6f бит/токен\n", stats.token_count, stats.token_entropy);

            printf("H2: %.6f бит/блок; H3: %.6f бит/блок\n", stats.token_block2_entropy, stats.token_block3_entropy);

            printf("H(X | предыдущий токен): %.6f бит/токен\n", stats.token_conditional_entropy);
        }
        if (stats.image_ok) {
            printf("Изображение: %d x %d; H(пикселей): %.6f бит/пиксель\n",
                   stats.width, stats.height, stats.pixel_entropy);
            printf("H(пиксель | слева): %.6f; H(пиксель | сверху): %.6f\n",
                   stats.horizontal_entropy, stats.vertical_entropy);
        }
        if (stats.compression_ok)
            printf("DEFLATE: %zu байт; сокращение %.2f%%\n",
                   stats.compressed_size, stats.reduction_percent);

        free(data);
        processed++;
        if (!file_ok) failures++;
    }

cleanup:
    if (summary_csv.file != NULL && !csv_close(&summary_csv)) failures++;
    if (frequency_csv.file != NULL && !csv_close(&frequency_csv)) failures++;
    if (image_csv.file != NULL && !csv_close(&image_csv)) failures++;
    if (compression_csv.file != NULL && !csv_close(&compression_csv)) failures++;
    if (validation_csv.file != NULL && !csv_close(&validation_csv)) failures++;

    printf("\nЗавершено. Обработано файлов: %zu; ошибок: %zu\n",
           processed, failures);
    printf("CSV-отчёты находятся в папке %s/.\n", RESULTS_DIRECTORY);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
