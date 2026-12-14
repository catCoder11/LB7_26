#ifndef IMAGE_LOADER_H
#define IMAGE_LOADER_H

#include "ImageEditor.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <stdexcept>
#include <cstdint>

namespace fs = std::filesystem;

#pragma pack(push, 1)
struct BITMAPFILEHEADER {
    uint16_t bfType;
    uint32_t bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;
};

struct BITMAPINFOHEADER {
    uint32_t biSize;
    int32_t  biWidth;
    int32_t  biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    uint32_t biCompression;
    uint32_t biSizeImage;
    int32_t  biXPelsPerMeter;
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportant;
};
#pragma pack(pop)

Image loadBMP(const fs::path& path) {
    if (!fs::exists(path)) {
        throw std::runtime_error("Файл не найден: " + path.string());
    }

    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Не удалось открыть файл: " + path.string());
    }

    BITMAPFILEHEADER fileHeader;
    if (!file.read(reinterpret_cast<char*>(&fileHeader), sizeof(BITMAPFILEHEADER))) {
        throw std::runtime_error("Ошибка чтения заголовка файла: " + path.string());
    }

    if (fileHeader.bfType != 0x4D42) {
        throw std::runtime_error("Файл не является BMP изображением");
    }

    BITMAPINFOHEADER infoHeader;
    if (!file.read(reinterpret_cast<char*>(&infoHeader), sizeof(BITMAPINFOHEADER))) {
        throw std::runtime_error("Ошибка чтения заголовка изображения: " + path.string());
    }

    if (infoHeader.biBitCount != 24) {
        throw std::runtime_error("Поддерживается только 24-битный BMP");
    }
    if (infoHeader.biCompression != 0) {
        throw std::runtime_error("Сжатые BMP изображения не поддерживаются");
    }
    if (infoHeader.biHeight == 0) {
        throw std::runtime_error("Высота изображения равна нулю");
    }

    int width = infoHeader.biWidth;
    int height = std::abs(infoHeader.biHeight);

    Image image(width, height);

    int rowSize = (width * 3 + 3) & ~3;
    std::vector<uint8_t> rowBuffer(rowSize);

    bool isBottomUp = infoHeader.biHeight > 0;

    for (int y = 0; y < height; ++y) {
        int fileRowIndex;
        if (isBottomUp) {
            fileRowIndex = height - 1 - y;
        } else {
            fileRowIndex = y;
        }

        file.seekg(fileHeader.bfOffBits + fileRowIndex * rowSize);
        if (!file.read(reinterpret_cast<char*>(rowBuffer.data()), rowSize)) {
            throw std::runtime_error("Ошибка чтения пикселей: " + path.string());
        }

        for (int x = 0; x < width; ++x) {
            uint8_t b = rowBuffer[x * 3];
            uint8_t g = rowBuffer[x * 3 + 1];
            uint8_t r = rowBuffer[x * 3 + 2];
            image.setPixel(x, y, Pixel(r, g, b));
        }
    }

    file.close();
    return image;
}

#endif // IMAGE_LOADER_H
