#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "ImageEditor.h"
#include "PngWriter.h"

namespace fs = std::filesystem;

// Обрабатывает один файл: BMP -> интенсивность -> удвоение 2x -> PNG.
// Изображение существует только внутри этой функции, поэтому в памяти держится
// по одному изображению за раз (и в sequential, и в parallel: каждый поток
// обрабатывает свои файлы по одному).
void processFile(const fs::path& bmpPath, const fs::path& outputDir) {
    Image image = loadBmp(bmpPath);
    Intensity intensity = getIntense(image);
    Intensity scaled = scale2x(intensity);

    // Исходное имя файла сохраняется, расширение меняется на .png.
    fs::path pngPath = outputDir / bmpPath.stem();
    pngPath.replace_extension(".png");

    savePng(pngPath, scaled);
}

struct Options {
    bool parallel = false;
    std::size_t threads = 0;
    bool writeCsv = true;  // --no-csv: прогревочный запуск, строка в timings.csv не пишется
};

struct Range {
    std::size_t begin = 0;  // индекс первого файла диапазона
    std::size_t end = 0;    // индекс за последним файлом диапазона
};

struct FileError {
    std::size_t rangeIndex = 0;
    fs::path file;
    std::string message;
};

// Диапазон [begin, end) с равным числом файлов; остаток достаётся первым
// диапазонам, поэтому размеры отличаются максимум на 1.
std::vector<Range> buildRanges(std::size_t fileCount, std::size_t threadCount) {
    std::vector<Range> ranges(threadCount);
    const std::size_t base = fileCount / threadCount;
    const std::size_t remainder = fileCount % threadCount;

    std::size_t begin = 0;
    for (std::size_t i = 0; i < threadCount; ++i) {
        const std::size_t size = base + (i < remainder ? 1 : 0);
        ranges[i].begin = begin;
        ranges[i].end = begin + size;
        begin += size;
    }

    return ranges;
}

// Заголовок пишется один раз — если timings.csv ещё не существует или пустой.
// Строка: mode,files,threads,time_ms.
void appendTiming(const fs::path& csvPath, const std::string& mode,
                  std::size_t files, std::size_t threads, double milliseconds) {
    const bool needHeader = !fs::exists(csvPath) || fs::file_size(csvPath) == 0;

    std::ofstream file(csvPath, std::ios::app);
    if (!file) {
        std::cerr << "warning: cannot open " << csvPath << ": "
                  << std::strerror(errno) << "\n";
        return;
    }

    if (needHeader) {
        file << "mode,files,threads,time_ms\n";
    }

    file << mode << ',' << files << ',' << threads << ','
         << std::fixed << std::setprecision(1) << milliseconds << '\n';
}

Options parseArgs(int argc, char** argv) {
    Options options;
    bool threadsGiven = false;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];

        if (argument == "--mode") {
            if (i + 1 >= argc) {
                throw std::invalid_argument("--mode requires a value: sequential or parallel");
            }
            const std::string mode = argv[++i];
            if (mode == "sequential") {
                options.parallel = false;
            } else if (mode == "parallel") {
                options.parallel = true;
            } else {
                throw std::invalid_argument("unknown --mode value: '" + mode +
                                           "' (expected sequential or parallel)");
            }
        } else if (argument == "--threads") {
            if (i + 1 >= argc) {
                throw std::invalid_argument("--threads requires a positive number");
            }
            const std::string value = argv[++i];
            std::size_t position = 0;
            long count = 0;
            try {
                count = std::stoll(value, &position);
            } catch (const std::exception&) {
                throw std::invalid_argument("--threads expects a positive number, got '" + value + "'");
            }
            if (position != value.size()) {
                throw std::invalid_argument("--threads expects a positive number, got '" + value + "'");
            }
            if (count <= 0) {
                throw std::invalid_argument("--threads must be positive, got " + value);
            }
            options.threads = static_cast<std::size_t>(count);
            threadsGiven = true;
        } else if (argument == "--no-csv") {
            options.writeCsv = false;
        } else {
            throw std::invalid_argument("unknown argument: '" + argument + "'");
        }
    }

    if (!threadsGiven) {
        const unsigned int hardware = std::thread::hardware_concurrency();
        options.threads = (hardware == 0) ? 1 : static_cast<std::size_t>(hardware);
    }

    return options;
}

int main(int argc, char** argv) {
    try {
        const Options options = parseArgs(argc, argv);

        const fs::path inputDir = "input";
        const fs::path outputDir = options.parallel ? "output_parallel" : "output";

        if (!fs::exists(inputDir)) {
            std::cerr << "input folder not found: " << inputDir << "\n";
            return 1;
        }

        std::vector<fs::path> bmpFiles;
        for (const auto& entry : fs::directory_iterator(inputDir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".bmp") {
                bmpFiles.push_back(entry.path());
            }
        }

        // directory_iterator не гарантирует порядок, поэтому сортируем по имени.
        std::sort(bmpFiles.begin(), bmpFiles.end(),
                  [](const fs::path& a, const fs::path& b) {
                      return a.filename() < b.filename();
                  });

        if (bmpFiles.empty()) {
            std::cout << "No BMP files in " << inputDir << "\n";
            return 0;
        }

        // Папка результата создаётся заранее, до запуска потоков.
        fs::create_directories(outputDir);

        // Таймер запускается после подготовки списка файлов и выходной папки —
        // перед циклом обработки или созданием потоков.
        const auto start = std::chrono::steady_clock::now();

        std::vector<FileError> errors;
        std::size_t usedThreads = 1;  // sequential — фактически один поток
        double elapsedMs = 0.0;

        if (options.parallel) {
            const std::vector<Range> ranges = buildRanges(bmpFiles.size(), options.threads);

            std::cout << "mode: parallel, threads: " << options.threads
                      << ", files: " << bmpFiles.size() << "\n";
            for (std::size_t i = 0; i < ranges.size(); ++i) {
                std::cout << "  range " << i << ": files [" << ranges[i].begin << ", "
                          << ranges[i].end << ") = " << (ranges[i].end - ranges[i].begin)
                          << " file(s)\n";
            }

            std::vector<std::vector<FileError>> rangeErrors(ranges.size());
            std::vector<std::thread> workers;
            workers.reserve(ranges.size());

            // Один поток на каждый непустой диапазон, диапазоны не пересекаются.
            for (std::size_t i = 0; i < ranges.size(); ++i) {
                if (ranges[i].end == ranges[i].begin) {
                    continue;
                }
                workers.emplace_back([&, i]() {
                    for (std::size_t k = ranges[i].begin; k < ranges[i].end; ++k) {
                        try {
                            processFile(bmpFiles[k], outputDir);
                        } catch (const std::exception& error) {
                            rangeErrors[i].push_back({i, bmpFiles[k], error.what()});
                        }
                    }
                });
            }

            for (std::thread& worker : workers) {
                worker.join();
            }

            // Таймер останавливается после последнего join().
            usedThreads = workers.size();
            elapsedMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();

            // Отчёт собирается после join(), по каждому диапазону отдельно.
            for (std::size_t i = 0; i < rangeErrors.size(); ++i) {
                if (rangeErrors[i].empty()) {
                    continue;
                }
                std::cout << "errors in range " << i << " [" << ranges[i].begin << ", "
                          << ranges[i].end << "):\n";
                for (const FileError& error : rangeErrors[i]) {
                    std::cout << "  " << error.file.filename() << ": " << error.message << "\n";
                }
                errors.insert(errors.end(), rangeErrors[i].begin(), rangeErrors[i].end());
            }

            std::cout << "Done. Written: " << bmpFiles.size() - errors.size()
                      << ", failed: " << errors.size() << ", output: " << outputDir
                      << " (" << workers.size() << " thread(s) used)\n";
        } else {
            std::cout << "mode: sequential, files: " << bmpFiles.size() << "\n";

            std::size_t written = 0;
            for (std::size_t i = 0; i < bmpFiles.size(); ++i) {
                const fs::path& bmp = bmpFiles[i];
                fs::path pngPath = outputDir / bmp.stem();
                pngPath.replace_extension(".png");

                try {
                    processFile(bmp, outputDir);
                    ++written;
                    std::cout << "[" << i + 1 << "/" << bmpFiles.size() << "] "
                              << bmp.filename() << " -> " << pngPath << "\n";
                } catch (const std::exception& error) {
                    errors.push_back({0, bmp, error.what()});
                    std::cerr << "[" << i + 1 << "/" << bmpFiles.size() << "] "
                              << bmp.filename() << ": " << error.what() << "\n";
                }
            }

            // Таймер останавливается сразу после записи последнего PNG.
            elapsedMs = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - start).count();

            std::cout << "Done. Written: " << written << ", failed: " << errors.size()
                      << ", output: " << outputDir << "\n";
        }

        std::cout << "Time: " << std::fixed << std::setprecision(1) << elapsedMs << " ms\n";

        const std::string modeName = options.parallel ? "parallel" : "sequential";
        if (options.writeCsv) {
            appendTiming("timings.csv", modeName, bmpFiles.size(), usedThreads, elapsedMs);
        } else {
            std::cout << "(warm-up run: timings.csv not written)\n";
        }

        return errors.empty() ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << "\n";
        std::cerr << "Usage: " << (argc > 0 ? argv[0] : "main")
                  << " [--mode sequential|parallel] [--threads N] [--no-csv]\n";
        return 1;
    }
}
