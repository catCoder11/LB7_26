#include <utility>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include "ImageChanger.h"
#include <chrono>
#include <filesystem>


int main() {
    const auto begin = std::chrono::steady_clock::now();
    for (const auto& file : std::filesystem::directory_iterator("input")) {
        auto image = load_bmp(file.path());
        expandImage(image, 20);
        save_image(image, "output/" + file.path().filename().string());
    }
    const auto end = std::chrono::steady_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - begin);
    std::cout << "Sequential: " << ms.count() << " ms ";
}