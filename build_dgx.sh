#!/usr/bin/env bash
# Положите скрипт рядом с lb7_my_solution, lb7_AI1 и lb7_qwen.
# bash build_dgx.sh          — собрать три программы
# bash build_dgx.sh --bench  — собрать и выполнить замеры на готовых BMP
set -euo pipefail
cd -- "$(dirname -- "$0")"

if [[ $(uname -s) != Linux || $(uname -m) != aarch64 ]]; then
    echo "Запустите скрипт на DGX Spark с Linux ARM64." >&2
    exit 1
fi
if (( $# > 1 )) || [[ ${1:-} != "" && $1 != --bench ]]; then
    echo "Использование: bash build_dgx.sh [--bench]" >&2
    exit 1
fi

projects=(lb7_my_solution lb7_AI1 lb7_qwen)
for project in "${projects[@]}"; do
    if [[ ! -f "$project/main.cpp" ]]; then
        echo "Рядом со скриптом не найден $project/main.cpp" >&2
        exit 1
    fi
done

g++ --version
flags=(-O3 -DNDEBUG -pthread)
png=(-lpng)

# Если системной libpng нет, используем локальные пакеты Ubuntu ARM64.
if ! echo '#include <png.h>' | g++ -x c++ -E - >/dev/null 2>&1 ||
   [[ $(g++ -print-file-name=libpng.so) == libpng.so ]]; then
    deps="$PWD/.dgx-deps"
    mkdir -p "$deps"
    (
        cd "$deps"
        for package in libpng-dev zlib1g-dev; do
            archives=("${package}"_*_arm64.deb)
            if [[ ! -f ${archives[0]} ]]; then
                apt-get download "$package:arm64"
                archives=("${package}"_*_arm64.deb)
            fi
            if (( ${#archives[@]} != 1 )); then
                echo "Оставьте одну версию $package в $deps." >&2
                exit 1
            fi
            dpkg-deb -x "${archives[0]}" root
        done
    )
    lib="$deps/root/usr/lib/aarch64-linux-gnu"
    flags+=(-I"$deps/root/usr/include")
    png=("$lib/libpng16.a" "$lib/libz.a" -lm)
fi

# Новая папка для каждой серии исключает смешивание старых и новых CSV.
run=$(mktemp -d "$PWD/dgx-XXXXXX")
echo "Каталог сборки и результатов: $run"
for project in "${projects[@]}"; do
    dest="$run/$project"
    mkdir "$dest"
    ln -s "$PWD/$project/input" "$dest/input"
    standard=c++20
    writer=PngWriter.cpp
    if [[ $project == lb7_my_solution ]]; then writer=ImageChanger.cpp; fi
    if [[ $project == lb7_AI1 ]]; then standard=c++17; fi
    echo "Сборка $project ($standard)"
    g++ -std="$standard" "${flags[@]}" "$project/main.cpp" "$project/$writer" "${png[@]}" -o "$dest/main"
done
echo "Собраны все три программы."
if [[ ${1:-} != --bench ]]; then
    printf 'Для ручного запуска перейдите в нужную папку, например\ncd %q\n' "$run/lb7_my_solution"
    exit 0
fi

shopt -s nullglob
for project in "${projects[@]}"; do
    files=("$run/$project/input/"*.bmp)
    if (( ${#files[@]} != 100 )); then
        echo "В $project/input ожидается 100 файлов .bmp, найдено ${#files[@]}." >&2
        exit 1
    fi
done

for project in "${projects[@]}"; do
    (
        cd "$run/$project"
        for mode in sequential parallel; do
            threads=1
            if [[ $mode == parallel ]]; then threads=4; fi
            echo "$project, $mode, потоков: $threads"
            args=(--mode "$mode" --threads "$threads")
            if [[ $project == lb7_qwen ]]; then
                # Qwen сам выполняет два прогрева.
                ./main "${args[@]}" --runs 5 | tee "$mode.log"
            else
                for i in 1 2; do ./main "${args[@]}" --no-csv; done
                for i in 1 2 3 4 5; do ./main "${args[@]}"; done
            fi
        done
    )
done
echo "Замеры завершены. В каждой подпапке $run есть timings.csv."
