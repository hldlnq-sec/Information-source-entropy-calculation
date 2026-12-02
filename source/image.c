#include "../include/image.h"
#include "../include/entropy.h"
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image.h"

bool image_load_grayscale(const char *file_path, ImageData *image)
{
    if (file_path == NULL) return false;
    if (image == NULL) return false;

    int width = 0;
    int height = 0;
    int channels = 0;

    unsigned char *source_pixels = stbi_load(file_path, &width, &height, &channels, 1);

    if (source_pixels == NULL) return false;

    if (width <= 0 || height <= 0) 
    {
        stbi_image_free(source_pixels);
        return false;
    }

    size_t pixel_count = (size_t)width * (size_t)height;

    if (pixel_count > INT_MAX || (size_t)width > SIZE_MAX / sizeof(int) / (size_t)height)
    {
        stbi_image_free(source_pixels);
        return false;
    }

    int *pixels = malloc(pixel_count * sizeof(int));

    if (pixels == NULL)
    {
        stbi_image_free(source_pixels);
        return false;
    }

    for (size_t i = 0; i < pixel_count; i++)
    {
        pixels[i] = source_pixels[i];
    }

    stbi_image_free(source_pixels);

    image->width = width;
    image->height = height;
    image->pixels = pixels;

    return true;
}

void image_free(ImageData *image)
{
    if (image == NULL) {
        return;
    }

    free(image->pixels);

    image->pixels = NULL;
    image->width = 0;
    image->height = 0;
}

bool image_calculate_histogram(const ImageData *image, int histogram[256])
{
    if (image == NULL) return false;
    if (histogram == NULL) return false;
    if (image->pixels == NULL) return false;
    if (image->width <= 0 || image->height <= 0) return false;

    for (unsigned int i = 0; i < 256; i++)
    {
        histogram[i] = 0;
    }

    size_t pixel_count = (size_t)image->height * (size_t)image->width;

    for (size_t i = 0; i < pixel_count; i++)
    {
        int x = image->pixels[i];
        if (x < 0 || x > 255) return false;
        histogram[x]++;
    }

    return true;
}

static bool image_calculate_spatial_entropy(const ImageData *image, bool horizontal, double *entropy)
{
    if (image == NULL) return false;
    if (image->pixels == NULL) return false;
    if (image->width <= 0 || image->height <= 0) return false;
    if (horizontal && image->width < 2) return false;
    if (!horizontal && image->height < 2) return false;

    size_t width = image->width;
    size_t height = image->height;

    if (width > SIZE_MAX / height) return false;

    size_t *joint_counts = calloc(256 * 256, sizeof(size_t));
    if (joint_counts == NULL) return false;

    size_t context_counts[256] = {0};

    for (size_t y = 0; y < height; y++)
    {
        for (size_t x = 0; x < width; x++)
        {
            size_t neighbor_index;
            size_t current_index;

            if (horizontal)
            {
                if (x == 0) continue;

                neighbor_index = y * width + (x - 1);
                current_index = y * width + x;
            }
            else
            {
                if (y == 0) continue;

                neighbor_index = (y - 1) * width + x;
                current_index = y * width + x;
            }

            int neighbor = image->pixels[neighbor_index];
            int current = image->pixels[current_index];

            if (neighbor < 0 || neighbor > 255 || current < 0 || current > 255) 
            {
                free(joint_counts);
                return false;
            }

            size_t joint_index = (size_t)neighbor * 256 + (size_t)current;

            joint_counts[joint_index]++;
            context_counts[neighbor]++;
        }
    }

    double joint_entropy;
    double context_entropy;

    int joint_status = entropy_from_counts(joint_counts, 256 * 256, &joint_entropy);
    int context_status = entropy_from_counts(context_counts, 256, &context_entropy);

    free(joint_counts);
    if (joint_status != 0 || context_status != 0) return false;

    *entropy = joint_entropy - context_entropy;
    if (*entropy < 0.0 && *entropy > -1e-10) *entropy = 0.0;

    return true;
}


bool image_calculate_horizontal_entropy(const ImageData *image, double *entropy)
{
    return image_calculate_spatial_entropy(image, true, entropy);
}

bool image_calculate_vertical_entropy(const ImageData *image, double *entropy)
{
    return image_calculate_spatial_entropy(image, false, entropy);
}