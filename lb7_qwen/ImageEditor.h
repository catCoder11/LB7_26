#ifndef IMAGE_EDITOR_H
#define IMAGE_EDITOR_H

#include <cstdint>
#include <vector>
#include <stdexcept>

// Структура для хранения цвета одного пикселя
struct Pixel {
    uint8_t r; // Красный канал
    uint8_t g; // Зеленый канал
    uint8_t b; // Синий канал

    Pixel() : r(0), g(0), b(0) {}
    Pixel(uint8_t r, uint8_t g, uint8_t b) : r(r), g(g), b(b) {}

    bool operator==(const Pixel& other) const {
        return r == other.r && g == other.g && b == other.b;
    }
};

// Класс для хранения изображения
class Image {
private:
    int width;
    int height;
    std::vector<Pixel> pixels;

    void checkCoordinates(int x, int y) const {
        if (x < 0 || x >= width || y < 0 || y >= height) {
            throw std::out_of_range("Координаты выходят за границы изображения");
        }
    }

    int getIndex(int x, int y) const {
        return y * width + x;
    }

public:
    Image(int width, int height) : width(width), height(height) {
        if (width <= 0 || height <= 0) {
            throw std::invalid_argument("Ширина и высота должны быть положительными числами");
        }
        pixels.resize(width * height, Pixel(0, 0, 0));
    }

    Image() : width(0), height(0) {}

    int getWidth() const { return width; }
    int getHeight() const { return height; }

    Pixel getPixel(int x, int y) const {
        checkCoordinates(x, y);
        return pixels[getIndex(x, y)];
    }

    void setPixel(int x, int y, const Pixel& pixel) {
        checkCoordinates(x, y);
        pixels[getIndex(x, y)] = pixel;
    }

    Pixel& operator()(int x, int y) {
        checkCoordinates(x, y);
        return pixels[getIndex(x, y)];
    }

    const Pixel& operator()(int x, int y) const {
        checkCoordinates(x, y);
        return pixels[getIndex(x, y)];
    }

    const std::vector<Pixel>& getData() const {
        return pixels;
    }
};

// Структура для хранения интенсивности (результат обработки)
struct Intensity {
    std::vector<uint8_t> data;
    int width;
    int height;

    Intensity() : width(0), height(0) {}
    Intensity(int w, int h, const std::vector<uint8_t>& d) : data(d), width(w), height(h) {}
};

/**
 * @brief Вычисляет интенсивность для каждого пикселя изображения
 */
inline Intensity getIntensity(const Image& image) {
    int w = image.getWidth();
    int h = image.getHeight();

    if (w <= 0 || h <= 0) {
        throw std::invalid_argument("Изображение имеет некорректные размеры");
    }

    std::vector<uint8_t> intensities;
    intensities.reserve(w * h);

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            Pixel p = image.getPixel(x, y);
            int intensity = (p.r + p.g + p.b) / 3;
            intensities.push_back(static_cast<uint8_t>(intensity));
        }
    }

    return Intensity(w, h, intensities);
}

/**
 * @brief Удваивает размер изображения интенсивности (2x scaling)
 */
inline Intensity scale2x(const Intensity& source) {
    if (source.width <= 0 || source.height <= 0) {
        throw std::invalid_argument("Исходная интенсивность имеет некорректные размеры");
    }

    int newWidth = source.width * 2;
    int newHeight = source.height * 2;

    Intensity result;
    result.width = newWidth;
    result.height = newHeight;
    result.data.resize(newWidth * newHeight);

    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            uint8_t val = source.data[y * source.width + x];
            int newX = x * 2;
            int newY = y * 2;

            result.data[newY * newWidth + newX] = val;
            result.data[newY * newWidth + newX + 1] = val;
            result.data[(newY + 1) * newWidth + newX] = val;
            result.data[(newY + 1) * newWidth + newX + 1] = val;
        }
    }

    return result;
}

#endif // IMAGE_EDITOR_H
