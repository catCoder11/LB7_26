#include "ImageChanger.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>

namespace fs = std::filesystem;

std::vector<fs::path> collectFiles(const fs::path& input) {
    std::vector<fs::path> files;
    std::set<fs::path> names;
    for (const auto& file : fs::directory_iterator(input)) {
        auto ext = file.path().extension().string();
        for (char& c : ext)
            c = std::tolower(static_cast<unsigned char>(c));
        if (!file.is_regular_file() || ext != ".bmp")
            continue;
        if (!names.insert(file.path().stem()).second)
            throw std::runtime_error("Duplicate BMP name: " + file.path().string());
        files.push_back(file.path());
    }
    if (files.empty())
        throw std::runtime_error("No BMP files in " + input.string());
    std::sort(files.begin(), files.end());
    return files;
}

void processFile(const fs::path& path, const fs::path& output) {
    auto image = load_bmp(path);
    auto result = expandImage(image);
    save_image(result, output / path.filename().replace_extension(".png"));
}

void processParallel(const std::vector<fs::path>& files, const fs::path& output, int count) {
    std::vector<std::thread> workers;
    std::vector<std::string> errors(count);
    workers.reserve(count);

    auto processRange = [&](int i) {
        std::size_t first = files.size() * i / count;
        std::size_t last = files.size() * (i + 1) / count;
        try {
            for (std::size_t j = first; j < last; ++j)
                processFile(files[j], output);
        } catch (const std::exception& e) {
            errors[i] = e.what();
        }
    };

    try {
        for (int i = 0; i < count; ++i)
            workers.emplace_back(processRange, i);
    } catch (...) {
        for (auto& worker : workers)
            worker.join();
        throw;
    }
    for (auto& worker : workers)
        worker.join();
    for (const auto& error : errors)
        if (!error.empty())
            throw std::runtime_error(error);
}

void saveTime(const std::string& mode, std::size_t files, int threads, double ms) {
    std::ofstream csv("timings.csv", std::ios::app);
    if (csv && fs::file_size("timings.csv") == 0)
        csv << "mode,files,threads,time_ms\n";
    csv << mode << ',' << files << ',' << threads << ',' << ms << '\n';
    csv.close();
    if (!csv)
        throw std::runtime_error("Cannot write timings.csv");
}

int main(int argc, char* argv[]) {
    try {
        fs::path input = "input", output;
        std::string mode = "sequential";
        int count = std::max(1u, std::thread::hardware_concurrency());
        bool writeCsv = true;

        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--help") {
                std::cout << "main [--mode sequential|parallel] [--threads N] "
                             "[--input dir] [--output dir] [--no-csv]\n";
                return 0;
            } else if (arg == "--no-csv") {
                writeCsv = false;
            } else if (i + 1 == argc) {
                throw std::runtime_error("Missing value for " + arg);
            } else if (arg == "--input") {
                input = argv[++i];
            } else if (arg == "--output") {
                output = argv[++i];
            } else if (arg == "--mode") {
                mode = argv[++i];
            } else if (arg == "--threads") {
                std::string value = argv[++i];
                std::size_t end;
                count = std::stoi(value, &end);
                if (count <= 0 || end != value.size())
                    throw std::runtime_error("Invalid thread count");
            } else {
                throw std::runtime_error("Unknown option: " + arg);
            }
        }
        if (mode != "sequential" && mode != "parallel")
            throw std::runtime_error("Invalid mode: " + mode);
        if (output.empty())
            output = mode == "sequential" ? "output" : "output_parallel";

        auto files = collectFiles(input);
        fs::create_directories(output);
        count = mode == "sequential" ? 1 : std::min(count, int(files.size()));

        const auto begin = std::chrono::steady_clock::now();
        if (mode == "sequential") {
            for (const auto& file : files)
                processFile(file, output);
        } else {
            processParallel(files, output, count);
        }
        const auto end = std::chrono::steady_clock::now();
        const double ms = std::chrono::duration<double, std::milli>(end - begin).count();
        std::cout << "Mode: " << mode << "\nFiles: " << files.size()
                  << "\nThreads: " << count << "\nTime: " << ms << " ms\n";

        if (writeCsv)
            saveTime(mode, files.size(), count, ms);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
