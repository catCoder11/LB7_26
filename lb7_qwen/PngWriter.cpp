#include "PngWriter.h"
#include <png.h>
#include <cstdio>
#include <stdexcept>

void savePng(const fs::path& path, const Intensity& image) {
    if (image.width <= 0 || image.height <= 0) {
        throw std::runtime_error("Некорректные размеры изображения для сохранения: " + path.string());
    }

    FILE* file = std::fopen(path.string().c_str(), "wb");
    if (file == nullptr) {
        throw std::runtime_error("Не удалось открыть файл для записи: " + path.string());
    }

    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (png_ptr == nullptr) {
        std::fclose(file);
        throw std::runtime_error("Ошибка инициализации libpng (write struct): " + path.string());
    }

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (info_ptr == nullptr) {
        png_destroy_write_struct(&png_ptr, nullptr);
        std::fclose(file);
        throw std::runtime_error("Ошибка инициализации libpng (info struct): " + path.string());
    }

    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_write_struct(&png_ptr, &info_ptr);
        std::fclose(file);
        throw std::runtime_error("Ошибка записи PNG файла: " + path.string());
    }

    png_init_io(png_ptr, file);

    png_set_IHDR(png_ptr, info_ptr,
                 image.width,
                 image.height,
                 8,
                 PNG_COLOR_TYPE_GRAY,
                 PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT,
                 PNG_FILTER_TYPE_DEFAULT);

    png_write_info(png_ptr, info_ptr);
    for (int y = 0; y < image.height; ++y) {
        const png_byte* row = &image.data[y * image.width];
        png_write_row(png_ptr, row);
    }
    png_write_end(png_ptr, info_ptr);

    png_destroy_write_struct(&png_ptr, &info_ptr);
    if (std::fclose(file) != 0) {
        throw std::runtime_error("Ошибка сохранения PNG: " + path.string());
    }
}
