#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

struct Pixel {
    std::uint8_t r, g, b;
};

struct Image {
    int width, height;
    std::vector<Pixel> pixels;
};

struct GrayImage {
    int width, height;
    std::vector<std::uint8_t> pixels;
};

std::uint8_t getIntense(const Pixel& pixel);
Image load_bmp(const std::filesystem::path& input_path);
GrayImage expandImage(const Image& img);
void save_image(const GrayImage& img, const std::filesystem::path& output_path);
