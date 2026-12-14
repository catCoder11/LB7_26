#ifndef PNG_WRITER_H
#define PNG_WRITER_H

#include <filesystem>
#include "ImageEditor.h"

namespace fs = std::filesystem;

void savePng(const fs::path& path, const Intensity& image);

#endif // PNG_WRITER_H
