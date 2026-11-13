#!/usr/bin/env python3
"""Reproducible real-world regression input for RealDataAudit.cpp.

Raw measurements are fetched from a PINNED public Rdatasets revision.
Every case is a subset of actual recorded rows; no random y or synthetic
curve is generated. Measurements sharing the same x within a subject are
averaged (replicates) before selecting distinct concentrations.
Subsets are NOT independent experiments or certified NIST benchmarks.
"""
import argparse
import collections
import csv
import hashlib
import io
import math
import random
import sys
import urllib.request

REVISION = "1dcc2bf5f955cc1224a3e1307256e1fe86b68dae"
BASE = "https://raw.githubusercontent.com/vincentarelbundock/Rdatasets/" + REVISION + "/csv/datasets/"

# (filename, x column, y column, independent-curve/subject grouping column)
MEASURED = (
    ("Puromycin", "conc", "rate", "state"),
    ("Orange", "age", "circumference", "Tree"),
    ("ChickWeight", "Time", "weight", "Chick"),
    ("Indometh", "time", "conc", "Subject"),
    ("Theoph", "Time", "conc", "Subject"),
    ("pressure", "temperature", "pressure", None),
    ("cars", "speed", "dist", None),
    ("faithful", "eruptions", "waiting", None),
    ("CO2", "time", "value", None),
    ("BOD", "Time", "demand", None),
    ("airquality", "Temp", "Ozone", None),
)

def load_dataset(name, xfield, yfield, groupfield):
    url = BASE + name + ".csv"
    request = urllib.request.Request(url, headers={"User-Agent": "FluorCalibTool-real-data-audit/1"})
    with urllib.request.urlopen(request, timeout=45) as response:
        raw = response.read()
    digest = hashlib.sha256(raw).hexdigest()
    reader = csv.DictReader(io.StringIO(raw.decode("utf-8-sig")))
    if xfield not in reader.fieldnames or yfield not in reader.fieldnames:
        raise RuntimeError("schema changed: " + name + str(reader.fieldnames))
    groups = collections.defaultdict(lambda: collections.defaultdict(list))
    read_rows = 0
    valid_rows = 0
    for row in reader:
        read_rows += 1
        try:
            x = float(row[xfield])
            y = float(row[yfield])
        except (ValueError, TypeError):
            continue
        if not (math.isfinite(x) and math.isfinite(y)):
            continue
        if abs(x) > 1e150 or abs(y) > 1e150:
            continue
        key = row[groupfield] if groupfield else "all"
        groups[key][x].append(y)
        valid_rows += 1
    curves = []
    for key, by_x in sorted(groups.items()):
        pairs = [(x, sum(ys) / len(ys)) for x, ys in sorted(by_x.items())]
        if len(pairs) >= 5:
            curves.append((name + "_" + str(key), pairs))
    print("SOURCE", name, "raw_rows", read_rows, "valid_rows", valid_rows,
          "independent_curves", len(curves), "sha256", digest, url,
          file=sys.stderr)
    return curves

def generate(curves, target, seed):
    rng = random.Random(seed)
    cases = []
    seen = set()
    # Full individual experimental curves of length <=16, if available.
    for name, rows in curves:
        if len(rows) <= 16:
            indices = tuple(range(len(rows)))
            seen.add((name, indices))
            cases.append((name, [rows[i] for i in indices]))
    # Distinct subsets/measurement windows, not fabricated or bootstrapped data.
    for _ in range(target * 60):
        if len(cases) >= target:
            break
        name, rows = rng.choice(curves)
        n = rng.randint(5, min(16, len(rows)))
        # Mix contiguous windows and sparse selection across the full range.
        if rng.random() < 0.35:
            start = rng.randrange(len(rows) - n + 1)
            selected = tuple(range(start, start + n))
        else:
            selected = tuple(sorted(rng.sample(range(len(rows)), n)))
        key = (name, selected)
        if key in seen:
            continue
        seen.add(key)
        cases.append((name, [rows[i] for i in selected]))
    if len(cases) < target:
        raise RuntimeError("not enough distinct measured-row subsets: %d/%d" % (len(cases), target))
    return cases[:target]

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cases", type=int, default=4000)
    parser.add_argument("--seed", type=int, default=20261113)
    args = parser.parse_args()
    if args.cases < 1:
        parser.error("--cases must be positive")
    curves = []
    for dataset in MEASURED:
        curves.extend(load_dataset(*dataset))
    if not curves:
        raise RuntimeError("no measured curves")
    examples = generate(curves, args.cases, args.seed)
    print("INPUT", "raw_source_datasets", len(MEASURED),
          "measured_curves", len(curves), "distinct_subsets", len(examples),
          "seed", args.seed, file=sys.stderr)
    for index, (name, pairs) in enumerate(examples):
        # No labels contain spaces. 17 significant digits ensure round-trip.
        fields = [name + "_case" + str(index), str(len(pairs))]
        for x, y in pairs:
            fields.extend((format(x, ".17g"), format(y, ".17g")))
        print(" ".join(fields))

if __name__ == "__main__":
    main()
