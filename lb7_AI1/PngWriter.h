#ifndef PNG_WRITER_H
#define PNG_WRITER_H

#include <filesystem>

#include "ImageEditor.h"  // Intensity

// Записывает Intensity как 8-битное PNG-изображение в оттенках серого
// (1 байт на пиксель) через libpng.
// При любой ошибке выбрасывается std::runtime_error с путём к файлу.
void savePng(const std::filesystem::path& path, const Intensity& image);

#endif  // PNG_WRITER_H
