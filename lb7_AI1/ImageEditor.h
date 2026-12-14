#ifndef IMAGE_EDITOR_H
#define IMAGE_EDITOR_H

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

// Один пиксель: три канала, по одному байту на канал.
struct Pixel {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

// Изображение хранится как плоский массив пикселей (row-major):
// пиксель (x, y) лежит в pixels_[y * width + x], координаты начинаются с нуля.
class Image {
public:
    Image() : width_(0), height_(0) {}

    Image(int width, int height)
        : width_(width), height_(height), pixels_(checkedSize(width, height)) {}

    int getWidth() const { return width_; }
    int getHeight() const { return height_; }
    std::size_t size() const { return pixels_.size(); }

    // Проверка принадлежности координат изображению.
    bool contains(int x, int y) const {
        return x >= 0 && x < width_ && y >= 0 && y < height_;
    }

    // Доступ по координатам x (столбец) и y (строка), начиная с нуля.
    Pixel& getPixel(int x, int y) { return pixels_[index(x, y)]; }
    const Pixel& getPixel(int x, int y) const { return pixels_[index(x, y)]; }

    void setPixel(int x, int y, const Pixel& p) { pixels_[index(x, y)] = p; }
    void setPixel(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
        pixels_[index(x, y)] = Pixel{r, g, b};
    }

private:
    int width_;
    int height_;
    std::vector<Pixel> pixels_;

    static std::size_t checkedSize(int width, int height) {
        if (width < 0 || height < 0) {
            throw std::invalid_argument("Image: negative dimensions");
        }
        return static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    }

    std::size_t index(int x, int y) const {
        if (!contains(x, y)) {
            throw std::out_of_range("Image: pixel coordinates out of range");
        }
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
               static_cast<std::size_t>(x);
    }
};

// Читает 24-битный BMP (BI_RGB, без сжатия) и возвращает заполненный Image.
// Поддерживается любое разрешение; строки могут быть сохранены снизу вверх
// (положительный biHeight, стандарт) или сверху вниз (отрицательный biHeight).
inline Image loadBmp(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        throw std::runtime_error("loadBmp: cannot open file: " + path.string());
    }

    std::vector<char> buf((std::istreambuf_iterator<char>(ifs)),
                           std::istreambuf_iterator<char>());
    if (buf.size() < 54) {
        throw std::runtime_error("loadBmp: file is too small to be a BMP: " + path.string());
    }

    auto u32 = [&](std::size_t offset) -> std::uint32_t {
        return static_cast<std::uint32_t>(
            static_cast<unsigned char>(buf[offset]) |
            (static_cast<unsigned int>(static_cast<unsigned char>(buf[offset + 1])) << 8) |
            (static_cast<unsigned int>(static_cast<unsigned char>(buf[offset + 2])) << 16) |
            (static_cast<unsigned int>(static_cast<unsigned char>(buf[offset + 3])) << 24));
    };
    auto u16 = [&](std::size_t offset) -> std::uint16_t {
        return static_cast<std::uint16_t>(
            static_cast<unsigned char>(buf[offset]) |
            (static_cast<unsigned int>(static_cast<unsigned char>(buf[offset + 1])) << 8));
    };
    auto i32 = [&](std::size_t offset) -> std::int32_t {
        return static_cast<std::int32_t>(u32(offset));
    };

    if (buf[0] != 'B' || buf[1] != 'M') {
        throw std::runtime_error("loadBmp: not a BMP file (bad signature): " + path.string());
    }

    // BITMAPFILEHEADER: bfOffBits = 10. BITMAPINFOHEADER начинается с 14.
    const std::size_t dataOffset = u32(10);   // bfOffBits
    const std::size_t headerSize = u32(14);   // biSize
    if (headerSize < 40) {
        throw std::runtime_error("loadBmp: unsupported BMP header size: " + path.string());
    }

    const int width = i32(18);                // biWidth
    const int rawHeight = i32(22);            // biHeight (знак задаёт порядок строк)
    const std::uint16_t bitCount = u16(28);   // biBitCount
    const std::uint32_t compression = u32(30); // biCompression

    if (bitCount != 24) {
        throw std::runtime_error("loadBmp: only 24-bit BMP is supported, got " +
                                 std::to_string(bitCount) + " bit: " + path.string());
    }
    if (compression != 0) {  // BI_RGB
        throw std::runtime_error("loadBmp: only uncompressed (BI_RGB) BMP is supported: " +
                                 path.string());
    }
    if (width <= 0 || rawHeight == 0) {
        throw std::runtime_error("loadBmp: invalid image dimensions: " + path.string());
    }

    const int height = rawHeight < 0 ? -rawHeight : rawHeight;
    const bool topDown = rawHeight < 0;
    const std::size_t stride = (static_cast<std::size_t>(width) * 3 + 3) / 4 * 4;

    if (dataOffset + stride * static_cast<std::size_t>(height) > buf.size()) {
        throw std::runtime_error("loadBmp: pixel data is truncated: " + path.string());
    }

    Image image(width, height);
    for (int y = 0; y < height; ++y) {
        const std::size_t fileRow = topDown ? static_cast<std::size_t>(y)
                                            : static_cast<std::size_t>(height - 1 - y);
        const std::size_t rowStart = dataOffset + fileRow * stride;
        for (int x = 0; x < width; ++x) {
            const unsigned char* p =
                reinterpret_cast<const unsigned char*>(buf.data() + rowStart + 3 * static_cast<std::size_t>(x));
            // В BMP каналы идут в порядке BGR, в Pixel — в порядке RGB.
            image.setPixel(x, y, p[2], p[1], p[0]);
        }
    }

    return image;
}

// Результат работы getIntense(): значения Iv для всех пикселей в порядке
// обхода (row-major, тот же порядок, что и у Image), плюс размеры изображения.
struct Intensity {
    std::vector<std::uint8_t> iv;
    int width = 0;
    int height = 0;
};

// Iv пикселя = (Red + Green + Blue) / 3.
inline Intensity getIntense(const Image& image) {
    Intensity result;
    result.width = image.getWidth();
    result.height = image.getHeight();
    result.iv.reserve(image.size());

    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            const Pixel& p = image.getPixel(x, y);
            result.iv.push_back(
                static_cast<std::uint8_t>((p.r + p.g + p.b) / 3));
        }
    }

    return result;
}

// Удвоение размеров (nearest-neighbour): каждый пиксель source копируется в
// блок 2x2 с тем же значением интенсивности. Размеры результата: 2*width, 2*height.
inline Intensity scale2x(const Intensity& source) {
    Intensity result;
    result.width = source.width * 2;
    result.height = source.height * 2;
    result.iv.reserve(source.iv.size() * 4);

    for (int y = 0; y < source.height; ++y) {
        for (int dy = 0; dy < 2; ++dy) {
            for (int x = 0; x < source.width; ++x) {
                const std::uint8_t value =
                    source.iv[static_cast<std::size_t>(y) * static_cast<std::size_t>(source.width) + x];
                result.iv.push_back(value);
                result.iv.push_back(value);
            }
        }
    }

    return result;
}

#endif  // IMAGE_EDITOR_H
