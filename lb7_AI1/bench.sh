#!/usr/bin/env bash
set -u
B=/tmp/main_bench
run() {
  name="$1"; shift
  for i in 1 2 3; do "$B" "$@" --no-csv >/dev/null; done
  : > "/tmp/bench_${name}.txt"
  for i in 1 2 3 4 5; do
    t=$("$B" "$@" | awk '/^Time: /{print $2}')
    echo "$i $t" >> "/tmp/bench_${name}.txt"
  done
  echo "done: $name"
}
run sequential      --mode sequential
run parallel4       --mode parallel --threads 4
run parallel8       --mode parallel --threads 8
run parallel16      --mode parallel --threads 16
run parallel20      --mode parallel --threads 20
run parallelDefault --mode parallel
