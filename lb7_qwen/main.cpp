#include "PngWriter.h"
#include "ImageLoader.h"
#include <filesystem>
#include <vector>
#include <algorithm>
#include <iostream>
#include <thread>
#include <mutex>
#include <exception>
#include <string>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <numeric>

namespace fs = std::filesystem;

std::mutex coutMutex;

void processFile(const fs::path& inputPath, const fs::path& outputDir) {
    try {
        Image image = loadBMP(inputPath);
        Intensity intensity = getIntensity(image);
        Intensity scaledIntensity = scale2x(intensity);
        
        fs::path outputPath = outputDir / inputPath.stem();
        outputPath += ".png";
        
        savePng(outputPath, scaledIntensity);
        
        {
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "Успешно обработан: " << inputPath.filename() << " -> " << outputPath.filename() << std::endl;
        }
        
    } catch (const std::exception& e) {
        throw;
    }
}

void threadWorker(const std::vector<fs::path>& files, const fs::path& outputDir, std::exception_ptr* errorPtr) {
    try {
        for (const auto& file : files) {
            processFile(file, outputDir);
        }
    } catch (...) {
        *errorPtr = std::current_exception();
    }
}

double runBenchmark(const std::vector<fs::path>& bmpFiles, const fs::path& outputDir, const std::string& mode, int threads) {
    bool failed = false;

    // Запуск таймера
    auto start = std::chrono::steady_clock::now();

    if (mode == "sequential") {
        for (const auto& bmpFile : bmpFiles) {
            try {
                processFile(bmpFile, outputDir);
            } catch (const std::exception& e) {
                failed = true;
                std::cerr << "Ошибка при обработке файла " << bmpFile.filename() << ": " << e.what() << std::endl;
            }
        }
    } else {
        // Параллельный режим
        std::vector<std::thread> threads_vec;
        std::vector<std::exception_ptr> errors(threads, nullptr);

        size_t filesPerThread = bmpFiles.size() / threads;
        size_t remainder = bmpFiles.size() % threads;

        size_t startIndex = 0;
        for (int i = 0; i < threads; ++i) {
            size_t count = filesPerThread + (i < remainder ? 1 : 0);
            if (count == 0) continue;

            std::vector<fs::path> threadFiles(bmpFiles.begin() + startIndex, bmpFiles.begin() + startIndex + count);
            startIndex += count;

            threads_vec.emplace_back(threadWorker, threadFiles, outputDir, &errors[i]);
        }

        for (auto& t : threads_vec) {
            t.join();
        }

        for (int i = 0; i < threads; ++i) {
            if (errors[i] != nullptr) {
                failed = true;
                try {
                    std::rethrow_exception(errors[i]);
                } catch (const std::exception& e) {
                    std::cerr << "Ошибка в потоке " << i << ": " << e.what() << std::endl;
                }
            }
        }
    }

    // Остановка таймера
    auto end = std::chrono::steady_clock::now();
    std::chrono::duration<double, std::milli> elapsed = end - start;
    return failed ? -1 : elapsed.count();
}

int main(int argc, char* argv[]) {
    std::string mode = "sequential";
    int threads = 1;
    int numRuns = 5;
    int warmupRuns = 2;

    // Парсинг аргументов командной строки
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--mode" && i + 1 < argc) {
            mode = argv[++i];
        } else if (arg == "--threads" && i + 1 < argc) {
            try {
                threads = std::stoi(argv[++i]);
            } catch (const std::exception&) {
                std::cerr << "Ошибка: значение --threads должно быть числом." << std::endl;
                return 1;
            }
        } else if (arg == "--runs" && i + 1 < argc) {
            try {
                numRuns = std::stoi(argv[++i]);
            } catch (const std::exception&) {
                std::cerr << "Ошибка: значение --runs должно быть числом." << std::endl;
                return 1;
            }
        }
    }

    // Проверка корректности параметров
    if (mode != "sequential" && mode != "parallel") {
        std::cerr << "Ошибка: режим должен быть 'sequential' или 'parallel'." << std::endl;
        return 1;
    }

    if (mode == "parallel" && threads <= 0) {
        std::cerr << "Ошибка: количество потоков должно быть положительным числом." << std::endl;
        return 1;
    }

    if (numRuns <= 0) {
        std::cerr << "Количество замеров должно быть положительным." << std::endl;
        return 1;
    }

    fs::path inputDir = "input";
    fs::path outputDir = mode == "sequential" ? "output" : "output_parallel";

    if (!fs::exists(inputDir) || !fs::is_directory(inputDir)) {
        std::cerr << "Папка '" << inputDir.string() << "' не найдена." << std::endl;
        return 1;
    }

    std::vector<fs::path> bmpFiles;
    for (const auto& entry : fs::directory_iterator(inputDir)) {
        if (entry.is_regular_file() && entry.path().extension() == ".bmp") {
            bmpFiles.push_back(entry.path());
        }
    }
    std::sort(bmpFiles.begin(), bmpFiles.end());

    if (bmpFiles.empty()) {
        std::cerr << "BMP файлы не найдены в " << inputDir.string() << std::endl;
        return 1;
    }

    threads = mode == "sequential" ? 1 : std::min(threads, static_cast<int>(bmpFiles.size()));
    fs::create_directories(outputDir);

    std::cout << "=== Запуск бенчмарка ===" << std::endl;
    std::cout << "Режим: " << mode << std::endl;
    std::cout << "Потоков: " << threads << std::endl;
    std::cout << "Прогрев: " << warmupRuns << " запусков" << std::endl;
    std::cout << "Замеров: " << numRuns << std::endl;

    // Прогревочные запуски (чтобы файловая система и кэш были готовы)
    std::cout << "Прогрев..." << std::endl;
    for (int i = 0; i < warmupRuns; ++i) {
        if (runBenchmark(bmpFiles, outputDir, mode, threads) < 0) {
            std::cerr << "Ошибка при прогреве. Замеры отменены." << std::endl;
            return 1;
        }
    }
    std::cout << "Прогрев завершен." << std::endl;

    // Основные замеры
    std::vector<double> times;
    for (int i = 0; i < numRuns; ++i) {
        double timeMs = runBenchmark(bmpFiles, outputDir, mode, threads);
        if (timeMs < 0) {
            std::cerr << "Ошибка при замере. Результаты серии не записаны." << std::endl;
            return 1;
        }
        times.push_back(timeMs);
        std::cout << "Замер " << (i + 1) << ": " << std::fixed << std::setprecision(2) << timeMs << " мс" << std::endl;
    }

    // Расчет статистики
    double sum = std::accumulate(times.begin(), times.end(), 0.0);
    double avg = sum / times.size();
    double minTime = *std::min_element(times.begin(), times.end());

    std::cout << "\n=== Результаты ===" << std::endl;
    std::cout << "Среднее время: " << std::fixed << std::setprecision(2) << avg << " мс" << std::endl;
    std::cout << "Минимальное время: " << std::fixed << std::setprecision(2) << minTime << " мс" << std::endl;

    // Запись результатов в CSV
    std::string csvFilename = "timings.csv";
    bool needHeader = !fs::exists(csvFilename) || fs::file_size(csvFilename) == 0;
    std::ofstream csvFile(csvFilename, std::ios::app);
    if (needHeader) {
        csvFile << "mode,files,threads,runs,avg_ms,min_ms\n";
    }
    csvFile << mode << "," << bmpFiles.size() << "," << threads << "," << times.size() << ","
            << std::fixed << std::setprecision(2) << avg << "," << minTime << "\n";
    csvFile.close();
    if (!csvFile) {
        std::cerr << "Ошибка записи в " << csvFilename << std::endl;
        return 1;
    }
    std::cout << "Результаты записаны в " << csvFilename << std::endl;

    return 0;
}
