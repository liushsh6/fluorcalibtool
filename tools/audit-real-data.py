#!/usr/bin/env python3
"""Build reproducible cases from pinned, publicly recorded measurements.

The checked-in corpus is offline and SHA-256 verified. Subsets are NOT new
experiments. Same-x replicates are averaged within a documented group, never
across subjects/treatments. No random responses or simulated noise are used.
"""
import argparse
import collections
import csv
import hashlib
import io
import json
import math
from pathlib import Path
import random
import sys
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
CORPUS = ROOT / "tests/data/real_fit"
REVISION = "1dcc2bf5f955cc1224a3e1307256e1fe86b68dae"


def read_manifest():
    manifest = json.loads((CORPUS / "manifest.json").read_text())
    if manifest["revision"] != REVISION:
        raise RuntimeError("unexpected corpus revision")
    return manifest


def load_dataset(source, cache_dir=CORPUS, offline=True):
    path = Path(cache_dir) / source["file"]
    if path.exists():
        raw = path.read_bytes()
    else:
        if offline:
            raise RuntimeError("missing offline source: " + str(path))
        request = urllib.request.Request(source["url"], headers={
            "User-Agent": "FluorCalibTool-real-data-audit/2"})
        with urllib.request.urlopen(request, timeout=45) as response:
            raw = response.read()
        if hashlib.sha256(raw).hexdigest() != source["sha256"]:
            raise RuntimeError("source checksum mismatch: " + source["id"])
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(raw)
    if hashlib.sha256(raw).hexdigest() != source["sha256"]:
        raise RuntimeError("source checksum mismatch: " + source["id"])
    reader = csv.DictReader(io.StringIO(raw.decode("utf-8-sig")))
    required = [source["x"], source["y"]] + source["group"]
    if not reader.fieldnames or not set(required) <= set(reader.fieldnames):
        raise RuntimeError("unexpected source schema: " + source["id"])
    groups = collections.defaultdict(lambda: collections.defaultdict(list))
    raw_rows = valid_rows = 0
    for row in reader:
        raw_rows += 1
        try:
            x, y = float(row[source["x"]]), float(row[source["y"]])
        except (ValueError, TypeError):
            continue
        if not (math.isfinite(x) and math.isfinite(y)):
            continue
        key = tuple(row[field] for field in source["group"]) or ("all",)
        groups[key][x].append((y, row["rownames"]))
        valid_rows += 1
    if raw_rows != source["raw_rows"]:
        raise RuntimeError("unexpected source row count: " + source["id"])
    curves = []
    for key, by_x in sorted(groups.items()):
        if len(by_x) < 5:
            continue
        rows = []
        for x, replicates in sorted(by_x.items()):
            rows.append({"x": x, "y": math.fsum(v[0] for v in replicates) /
                         len(replicates),
                         "source_rows": [v[1] for v in replicates]})
        curves.append({"id": source["id"] + ".g" + str(len(curves)),
                       "source": source["id"], "group": dict(zip(
                           source["group"], key)), "rows": rows})
    stats = {"source": source["id"], "raw_rows": raw_rows,
             "valid_rows": valid_rows, "groups": len(groups),
             "eligible_curves": len(curves),
             "groups_below_five_x": len(groups) - len(curves),
             "sha256": source["sha256"], "url": source["url"]}
    return curves, stats


def load_corpus(cache_dir=CORPUS, offline=True):
    curves, stats = [], []
    for source in read_manifest()["sources"]:
        found, detail = load_dataset(source, cache_dir, offline)
        curves.extend(found)
        stats.append(detail)
    if not curves:
        raise RuntimeError("no eligible measured curves")
    return curves, stats


def generate(curves, target, seed):
    rng = random.Random(seed)
    cases, seen = [], set()

    def add(curve, indices, selection):
        key = (curve["id"], tuple(indices))
        if key in seen:
            return
        seen.add(key)
        cases.append({"id": curve["id"] + ".case" + str(len(cases)),
                      "curve": curve["id"], "source": curve["source"],
                      "group": curve["group"], "selection": selection,
                      "indices": list(indices),
                      "points": [curve["rows"][i] for i in indices]})

    # Cover every eligible curve first. Long series use 16 evenly selected
    # observed rows, never interpolated values.
    for curve in curves:
        n = len(curve["rows"])
        indices = tuple(range(n)) if n <= 16 else tuple(
            round(i * (n - 1) / 15) for i in range(16))
        add(curve, indices, "full" if n <= 16 else "spanning_observed_16")
    for _ in range(target * 60):
        if len(cases) >= target:
            break
        curve = rng.choice(curves)
        nrows = len(curve["rows"])
        n = rng.randint(5, min(16, nrows))
        if rng.random() < 0.35:
            start = rng.randrange(nrows - n + 1)
            selected = tuple(range(start, start + n))
            selection = "window"
        else:
            selected = tuple(sorted(rng.sample(range(nrows), n)))
            selection = "subset"
        add(curve, selected, selection)
    if len(cases) < target:
        raise RuntimeError("not enough distinct measured subsets: %d/%d" %
                           (len(cases), target))
    # Small smoke runs intentionally cover fewer than all available curves.
    return cases[:target]


def write_cases(cases, stream):
    for case in cases:
        fields = [case["id"], str(len(case["points"]))]
        for point in case["points"]:
            fields.extend((format(point["x"], ".17g"),
                           format(point["y"], ".17g")))
        print(" ".join(fields), file=stream)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cases", type=int, default=4000)
    parser.add_argument("--seed", type=int, default=20261113)
    parser.add_argument("--cache-dir", type=Path, default=CORPUS)
    parser.add_argument("--download-missing", action="store_true",
                        help="download missing pinned CSVs; offline by default")
    parser.add_argument("--metadata", type=Path,
                        help="write provenance JSONL for individual input cases")
    parser.add_argument("--sources-json", type=Path)
    args = parser.parse_args()
    if args.cases < 1:
        parser.error("--cases must be positive")
    curves, stats = load_corpus(args.cache_dir, not args.download_missing)
    cases = generate(curves, args.cases, args.seed)
    for s in stats:
        print("SOURCE", json.dumps(s, sort_keys=True), file=sys.stderr)
    if args.metadata:
        with args.metadata.open("w") as f:
            for case in cases:
                f.write(json.dumps(case, sort_keys=True) + "\n")
    if args.sources_json:
        args.sources_json.write_text(json.dumps(stats, indent=2) + "\n")
    print("INPUT", json.dumps({"raw_source_datasets": len(stats),
          "available_measured_curves": len(curves),
          "covered_curves": len({c["curve"] for c in cases}),
          "distinct_subsets": len(cases), "seed": args.seed}), file=sys.stderr)
    write_cases(cases, sys.stdout)


if __name__ == "__main__":
    main()
