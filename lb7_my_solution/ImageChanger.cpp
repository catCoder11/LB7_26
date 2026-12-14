#include "ImageChanger.h"
#include <cstdlib>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <png.h>

std::uint8_t getIntense(const Pixel& pixel) {
    return (pixel.r + pixel.g + pixel.b) / 3;
}

static int readInt(const unsigned char* p) {
    return p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24);
}

Image load_bmp(const std::filesystem::path& input_path) {
    std::ifstream file(input_path, std::ios::binary);
    unsigned char header[54];
    if (!file.read(reinterpret_cast<char*>(header), 54))
        throw std::runtime_error("Cannot read BMP: " + input_path.string());

    int offset = readInt(header + 10);
    int width = readInt(header + 18);
    int height = readInt(header + 22);
    int bits = header[28] + 256 * header[29];
    int headerSize = readInt(header + 14);
    if (header[0] != 'B' || header[1] != 'M' || headerSize < 40 ||
        offset < 54 || headerSize > offset - 14 || header[26] != 1 || header[27] != 0 ||
        (bits != 24 && bits != 32) || readInt(header + 30) != 0)
        throw std::runtime_error("Unsupported BMP: " + input_path.string());

    const int limit = std::numeric_limits<int>::max() / 2;
    if (width <= 0 || width > limit || height == 0 || height < -limit || height > limit)
        throw std::runtime_error("Invalid BMP size: " + input_path.string());

    // Строка BMP дополняется до кратного 4 числа байтов.
    int bytes = bits / 8;
    std::size_t rowSize = (std::size_t(width) * bytes + 3) / 4 * 4;
    if (offset + rowSize * std::abs(height) > std::filesystem::file_size(input_path))
        throw std::runtime_error("Incomplete BMP: " + input_path.string());

    Image img{width, std::abs(height), {}};
    img.pixels.resize(std::size_t(width) * img.height);
    std::vector<unsigned char> row(rowSize);
    file.seekg(offset);
    for (int i = 0; i < img.height; ++i) {
        if (!file.read(reinterpret_cast<char*>(row.data()), rowSize))
            throw std::runtime_error("Cannot read BMP: " + input_path.string());

        int y = height > 0 ? img.height - 1 - i : i;
        for (int x = 0; x < width; ++x) {
            std::size_t k = std::size_t(x) * bytes;
            img.pixels[std::size_t(y) * width + x] = {row[k + 2], row[k + 1], row[k]};
        }
    }
    return img;
}

GrayImage expandImage(const Image& img) {
    GrayImage result{img.width * 2, img.height * 2, {}};
    result.pixels.resize(std::size_t(result.width) * result.height);

    for (int y = 0; y < img.height; ++y) {
        for (int x = 0; x < img.width; ++x) {
            auto value = getIntense(img.pixels[std::size_t(y) * img.width + x]);
            std::size_t pos = std::size_t(2 * y) * result.width + 2 * x;
            result.pixels[pos] = value;
            result.pixels[pos + 1] = value;
            result.pixels[pos + result.width] = value;
            result.pixels[pos + result.width + 1] = value;
        }
    }
    return result;
}

void save_image(const GrayImage& img, const std::filesystem::path& output_path) {
    png_image png{};
    png.version = PNG_IMAGE_VERSION;
    png.width = img.width;
    png.height = img.height;
    png.format = PNG_FORMAT_GRAY;
    if (!png_image_write_to_file(&png, output_path.string().c_str(), 0, img.pixels.data(), 0, nullptr))
        throw std::runtime_error("Cannot save PNG: " + output_path.string());
}
