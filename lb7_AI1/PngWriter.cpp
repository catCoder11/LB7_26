#include "PngWriter.h"

#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <string>

#include <png.h>

namespace {

// Контекст, который libpng передаёт обработчику ошибок: нужен, чтобы в тексте
// исключения был путь к файлу.
struct PngContext {
    const std::filesystem::path& path;
};

// Заодно следим за ресурсами: png-структуры и файл закрываются при любом выходе
// из savePng, включая выброс исключения.
struct WriteGuard {
    png_structp png = nullptr;
    png_infop info = nullptr;
    FILE* file = nullptr;

    WriteGuard() = default;
    WriteGuard(const WriteGuard&) = delete;
    WriteGuard& operator=(const WriteGuard&) = delete;

    ~WriteGuard() {
        if (png != nullptr) {
            png_destroy_write_struct(&png, (info != nullptr) ? &info : nullptr);
        }
        if (file != nullptr) {
            std::fclose(file);
        }
    }
};

std::string errorMessage(const std::filesystem::path& path, const std::string& detail) {
    return "savePng: " + path.string() + ": " + detail;
}

// Обработчик ошибок libpng. Замечание: канонический паттерн libpng — longjmp
// (setjmp + png_setjmp_fn), потому что этот обработчик вызывается из C-кода.
// Здесь он выбрасывает C++-исключение с путём к файлу; очистку обеспечивает
// WriteGuard. На GCC/Clang под Linux это работает, но формально раскрутка стека
// через C-кадры — undefined behaviour.
void handlePngError(png_structp png, png_const_charp message) {
    const PngContext& context = *static_cast<const PngContext*>(png_get_error_ptr(png));
    throw std::runtime_error(errorMessage(context.path, message));
}

// Предупреждения libpng ошибкой записи не считаются: запись продолжается.
void handlePngWarning(png_structp png, png_const_charp message) {
    (void)png;
    (void)message;
}

}  // namespace

void savePng(const std::filesystem::path& path, const Intensity& image) {
    const std::size_t pixels = static_cast<std::size_t>(image.width) *
                               static_cast<std::size_t>(image.height);

    if (image.width <= 0 || image.height <= 0) {
        throw std::invalid_argument(errorMessage(path, "nothing to write: empty image"));
    }
    if (image.iv.size() != pixels) {
        throw std::invalid_argument(errorMessage(
            path, "intensity array size " + std::to_string(image.iv.size()) +
                  " does not match width*height = " + std::to_string(pixels)));
    }

    PngContext context{path};
    WriteGuard guard;

    guard.file = std::fopen(path.string().c_str(), "wb");
    if (guard.file == nullptr) {
        throw std::runtime_error(errorMessage(path, "cannot open file for writing"));
    }

    guard.png = png_create_write_struct(PNG_LIBPNG_VER_STRING, &context,
                                        handlePngError, handlePngWarning);
    if (guard.png == nullptr) {
        throw std::runtime_error(errorMessage(path, "cannot create png write struct"));
    }

    guard.info = png_create_info_struct(guard.png);
    if (guard.info == nullptr) {
        throw std::runtime_error(errorMessage(path, "cannot create png info struct"));
    }

    png_init_io(guard.png, guard.file);

    // 8 бит, оттенки серого, без interlace: ровно один байт на пиксель.
    png_set_IHDR(guard.png, guard.info,
                 static_cast<png_uint_32>(image.width),
                 static_cast<png_uint_32>(image.height),
                 8, PNG_COLOR_TYPE_GRAY, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);

    png_write_info(guard.png, guard.info);

    for (int y = 0; y < image.height; ++y) {
        png_write_row(guard.png,
                      image.iv.data() + static_cast<std::size_t>(y) *
                                        static_cast<std::size_t>(image.width));
    }

    png_write_end(guard.png, guard.info);
    // WriteGuard закрывает FILE (flush) и освобождает структуры libpng.
}
