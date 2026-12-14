import csv
import subprocess
import sys
from datetime import datetime
from pathlib import Path
from statistics import mean

if len(sys.argv) != 3 or not sys.argv[2].isdigit() or not 1 <= int(sys.argv[2]) <= 100:
    sys.exit("Запуск: python3 measure.py ./build/main 4")

program = Path(sys.argv[1]).resolve()
threads = int(sys.argv[2])
source = Path("input").resolve()
names = {p.stem + ".png" for p in source.iterdir() if p.is_file() and p.suffix.lower() == ".bmp"}
if not program.is_file() or len(names) != 100:
    sys.exit("Проверьте путь к программе и наличие 100 BMP в input.")

folder = Path(datetime.now().strftime("run_%Y%m%d_%H%M%S"))
folder.mkdir()
print("Каталог результатов", folder, flush=True)

with (folder / "run.log").open("w", encoding="utf-8") as log:
    for i in range(7):
        for mode in ("sequential", "parallel"):
            args = [str(program), "--input", str(source), "--mode", mode]
            if mode == "parallel":
                args += ["--threads", str(threads)]
            if i < 2:
                args.append("--no-csv")
            title = f"Прогрев {i + 1}/2" if i < 2 else f"Замер {i - 1}/5"
            print(title, mode, flush=True)
            print(title, *args, file=log, flush=True)
            result = subprocess.run(args, cwd=folder, stdout=log, stderr=log)
            if result.returncode:
                sys.exit(f"Ошибка запуска. См. {folder}/run.log")

for subdir in ("output", "output_parallel"):
    if {p.name for p in (folder / subdir).glob("*.png")} != names:
        sys.exit(f"Неверный набор PNG в {subdir}")
for name in sorted(names):
    png = (folder / "output" / name).read_bytes()
    if png != (folder / "output_parallel" / name).read_bytes():
        sys.exit(f"Различаются файлы {name}")
    if (png[:8] != b"\x89PNG\r\n\x1a\n" or int.from_bytes(png[16:20], "big") != 3840
            or int.from_bytes(png[20:24], "big") != 2160 or png[24:26] != b"\x08\x00"):
        sys.exit(f"Неверный формат или размер {name}")

times = {"sequential": [], "parallel": []}
with (folder / "timings.csv").open(newline="") as file:
    for row in csv.DictReader(file):
        mode = row["mode"]
        expected = 1 if mode == "sequential" else threads
        if int(row["files"]) != 100 or int(row["threads"]) != expected:
            sys.exit("Проверьте параметры запуска в timings.csv")
        times[mode].append(float(row["time_ms"]))

lines = ["100 пар PNG совпадают, 3840×2160, 8 бит серого."]
for mode, values in times.items():
    if len(values) != 5 or min(values) <= 0:
        sys.exit("Нужны пять успешных замеров каждого режима.")
    count = 1 if mode == "sequential" else threads
    lines.append(f"{mode}, потоков {count}, среднее {mean(values):.2f} мс, минимум {min(values):.2f} мс")
speedup = mean(times["sequential"]) / mean(times["parallel"])
lines.append(f"Ускорение {speedup:.3f}×")
summary = "\n".join(lines)
(folder / "summary.txt").write_text(summary + "\n", encoding="utf-8")
print(summary)
