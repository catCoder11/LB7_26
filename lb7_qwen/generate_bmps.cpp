#include "ImageLoader.h"
#include <charconv>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;

/**
 * @brief Создает цветное изображение с градиентом, полосами и фигурами
 */
Image generateImage(int number, std::mt19937& generator) {
    const int width = 1920;
    const int height = 1080;
    Image image(width, height);

    // Цвет верхнего левого угла различается у всех 100 изображений.
    Pixel startColor;
    startColor.r = 20 + number;
    startColor.g = generator() % 128;
    startColor.b = 128 + generator() % 128;

    Pixel endColor;
    endColor.r = 155 + generator() % 101;
    endColor.g = 128 + generator() % 128;
    endColor.b = generator() % 128;
    int stripeWidth = 40 + generator() % 121;
    int length = width + height - 2;

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int position = x + y;
            Pixel pixel;
            pixel.r = startColor.r + (endColor.r - startColor.r) * position / length;
            pixel.g = startColor.g + (endColor.g - startColor.g) * position / length;
            pixel.b = startColor.b + (endColor.b - startColor.b) * position / length;

            // Наклонные полосы
            if (((x + 2 * y) / stripeWidth) % 2 == 1) {
                pixel.r = pixel.r * 3 / 4;
                pixel.g = pixel.g * 3 / 4;
                pixel.b = pixel.b * 3 / 4;
            }
            image.setPixel(x, y, pixel);
        }
    }

    // Рисуем круги, ромбы и квадраты
    for (int i = 0; i < 15; ++i) {
        int radius = 40 + generator() % 141;
        int centerX = radius + 1 + generator() % (width - 2 * radius - 1);
        int centerY = radius + 1 + generator() % (height - 2 * radius - 1);
        Pixel color;
        color.r = generator() % 256;
        color.g = generator() % 256;
        color.b = generator() % 256;

        for (int y = -radius; y <= radius; ++y) {
            for (int x = -radius; x <= radius; ++x) {
                if (i % 3 == 0 && x * x + y * y > radius * radius) {
                    continue;
                }
                if (i % 3 == 1 && std::abs(x) + std::abs(y) > radius) {
                    continue;
                }
                image.setPixel(centerX + x, centerY + y, color);
            }
        }
    }

    return image;
}

// Создаем только новый файл. В MinGW режим "wbx" доступен не всегда.
FILE* createFile(const fs::path& path) {
#ifdef _WIN32
    int fd = _wopen(path.c_str(), _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (fd == -1) {
        return nullptr;
    }
    FILE* file = _fdopen(fd, "wb");
    if (!file) {
        _close(fd);
    }
    return file;
#else
    return std::fopen(path.c_str(), "wbx");
#endif
}

/**
 * @brief Сохраняет изображение в формате BMP (24 бита, без сжатия)
 */
void saveBMP(const fs::path& path, const Image& image) {
    int width = image.getWidth();
    int height = image.getHeight();
    int rowSize = (width * 3 + 3) & ~3;

    BITMAPINFOHEADER infoHeader{};
    infoHeader.biSize = sizeof(BITMAPINFOHEADER);
    infoHeader.biWidth = width;
    infoHeader.biHeight = height;
    infoHeader.biPlanes = 1;
    infoHeader.biBitCount = 24;
    infoHeader.biSizeImage = rowSize * height;

    BITMAPFILEHEADER fileHeader{};
    fileHeader.bfType = 0x4D42;
    fileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    fileHeader.bfSize = fileHeader.bfOffBits + infoHeader.biSizeImage;

    std::vector<uint8_t> rowBuffer(rowSize, 0);
    FILE* file = createFile(path);
    if (!file) {
        throw std::runtime_error("Не удалось создать файл: " + path.string());
    }

    bool success = std::fwrite(&fileHeader, sizeof(fileHeader), 1, file) == 1 &&
                   std::fwrite(&infoHeader, sizeof(infoHeader), 1, file) == 1;

    // Строки BMP записываются снизу вверх, каналы в порядке BGR.
    for (int y = height - 1; y >= 0 && success; --y) {
        for (int x = 0; x < width; ++x) {
            Pixel pixel = image.getPixel(x, y);
            rowBuffer[x * 3] = pixel.b;
            rowBuffer[x * 3 + 1] = pixel.g;
            rowBuffer[x * 3 + 2] = pixel.r;
        }
        success = std::fwrite(rowBuffer.data(), 1, rowBuffer.size(), file) == rowBuffer.size();
    }

    if (std::fclose(file) != 0 || !success) {
        throw std::runtime_error("Ошибка записи файла: " + path.string());
    }
}

int main(int argc, char* argv[]) {
    try {
        if (argc > 3 || (argc > 1 && std::string(argv[1]) == "--help")) {
            std::cout << "Использование: generate_bmps [папка] [seed]" << std::endl;
            return argc > 3 ? 1 : 0;
        }

        fs::path outputDir = argc > 1 ? argv[1] : "input";
        uint32_t seed = 42;
        if (argc == 3) {
            std::string value = argv[2];
            const char* end = value.data() + value.size();
            auto result = std::from_chars(value.data(), end, seed);
            if (result.ec != std::errc() || result.ptr != end) {
                throw std::invalid_argument("seed должен быть целым числом от 0 до 4294967295");
            }
        }

        fs::create_directories(outputDir);
        if (!fs::is_empty(outputDir)) {
            throw std::runtime_error("Папка не пуста: " + outputDir.string());
        }

        std::mt19937 generator(seed);
        const int imageCount = 100;
        for (int i = 1; i <= imageCount; ++i) {
            std::ostringstream filename;
            filename << "img_" << std::setw(3) << std::setfill('0') << i << ".bmp";
            fs::path path = outputDir / filename.str();

            Image image = generateImage(i, generator);
            saveBMP(path, image);

            // Проверяем файл тем же загрузчиком, что и в основной программе.
            Image loadedImage = loadBMP(path);
            if (loadedImage.getWidth() != image.getWidth() ||
                loadedImage.getHeight() != image.getHeight() ||
                loadedImage.getData() != image.getData()) {
                throw std::runtime_error("Ошибка проверки изображения: " + path.string());
            }
        }

        std::cout << "Успешно создано изображений: " << imageCount << std::endl;
        std::cout << "Папка: " << outputDir << ", seed: " << seed << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
