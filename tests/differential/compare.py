#!/usr/bin/env python3
"""Compare two CalibFingerprint outputs. Every difference needs an allowed rule."""
import argparse
import collections
import struct
import sys

LINEAR_RANGE_CLAMPED = {6, 7, 10}  # Logist3P, Logist4P, MMF
EXP, POWER, LOGIST4P, LOGIST5P, EXP5P, MMF = 3, 4, 7, 8, 9, 10


def parse_values(text):
    pairs = []
    for item in filter(None, text.split(";")):
        key, value = item.split(":")
        pairs.append((float.fromhex(key), float.fromhex(value)))
    return pairs


def read_rows(path):
    rows = {}
    with open(path, encoding="ascii") as stream:
        for line in stream:
            row = dict(token.split("=", 1) for token in line.split())
            row["algo"] = int(row["algo"])
            row["low"] = float.fromhex(row["low"])
            row["high"] = float.fromhex(row["high"])
            rows[row["case"]] = row
    return rows


def narrowed(value):
    return struct.unpack("f", struct.pack("f", value))[0]


def is_endpoint(row, value):
    return value in (narrowed(row["low"]), narrowed(row["high"]))


def same(a, b):
    return (a != a and b != b) or a == b


def text_lines(text):
    return bytes.fromhex(text).decode("utf-8").split("\n")


def swapped_l4p_labels(text):
    swap = {"b=": "c=", "c=": "b="}
    return [swap.get(line[:2], line[:2]) + line[2:] for line in text_lines(text)]


# Each rule receives the case, the field, the input value and both results.
def forward_no_clamp(row, field, key, old, new):
    if row["algo"] not in LINEAR_RANGE_CLAMPED:
        return False
    if field in ("saveR", "reloadR"):
        return True
    return field == "fwd" and not narrowed(row["low"]) <= key <= narrowed(row["high"])


def mmf_blank(row, field, key, old, new):
    if row["algo"] != MMF:
        return False
    if field == "ok":
        return (old, new) == ("0", "1")
    return row["case"].startswith("blank-") or (field == "fwd" and key == 0.0)


def mmf_descending_inverse(row, field, key, old, new):
    return (
        row["algo"] == MMF
        and field == "inv"
        and is_endpoint(row, old)
        and is_endpoint(row, new)
    )


def exp_power_nonpositive(row, field, key, old, new):
    return (
        row["algo"] in (EXP, POWER)
        and field == "inv"
        and key <= 0.0
        and old != old
        and is_endpoint(row, new)
    )


def exp5p_bisection_step(row, field, key, old, new):
    if row["algo"] != EXP5P or field != "inv":
        return False
    return abs(old - new) <= (narrowed(row["high"]) - narrowed(row["low"])) / 2**31


def hill_qr_lm(row, field, key, old, new):
    # Deliberate Hill optimizer replacement; other algorithms remain unchanged.
    return row["algo"] == 5


def sorted_rows(row, field, key, old, new):
    return row["algo"] in (LOGIST4P, LOGIST5P) and row["case"].startswith("rev-")


def l4p_labels(row, field, key, old, new):
    return (
        row["algo"] == LOGIST4P
        and field == "text"
        and sorted(swapped_l4p_labels(old)) == sorted(text_lines(new))
    )


RULES = {
    "forward-no-clamp": forward_no_clamp,
    "mmf-blank": mmf_blank,
    "mmf-descending-inverse": mmf_descending_inverse,
    "exp-power-nonpositive": exp_power_nonpositive,
    "exp5p-bisection-step": exp5p_bisection_step,
    "sorted-rows": sorted_rows,
    "hill-qr-lm": hill_qr_lm,
    "l4p-labels": l4p_labels,
}


class Report:
    def __init__(self, active):
        self.active = active
        self.allowed = collections.Counter()
        self.unexplained = collections.Counter()
        self.examples = []

    def difference(self, row, field, key, old, new):
        for name in self.active:
            if RULES[name](row, field, key, old, new):
                self.allowed[name] += 1
                return
        self.unexplained[(row["algo"], field)] += 1
        if len(self.examples) < 20:
            self.examples.append((row["case"], field, key, old, new))


def compare_row(old, new, report):
    for field in ("ok", "saved", "loaded"):
        if old.get(field) != new.get(field):
            report.difference(old, field, None, old.get(field), new.get(field))
            return
    if old["ok"] != "1" or old.get("loaded") != "1":
        return
    for field in ("saveR", "reloadR"):
        a, b = float.fromhex(old[field]), float.fromhex(new[field])
        if not same(a, b):
            report.difference(old, field, None, a, b)
    for field in ("fwd", "inv"):
        for (key, a), (_, b) in zip(parse_values(old[field]), parse_values(new[field])):
            if not same(a, b):
                report.difference(old, field, key, a, b)
    if old["text"] != new["text"]:
        report.difference(old, "text", None, old["text"], new["text"])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("baseline")
    parser.add_argument("current")
    parser.add_argument("--rules", help="file listing the active rule names")
    args = parser.parse_args()

    active = []
    if args.rules:
        with open(args.rules, encoding="utf-8") as stream:
            active = [line.strip() for line in stream if line.strip()]
    unknown = [name for name in active if name not in RULES]
    if unknown:
        sys.exit(f"Unknown rules: {unknown}")

    old_rows, new_rows = read_rows(args.baseline), read_rows(args.current)
    if old_rows.keys() != new_rows.keys():
        sys.exit("The two runs do not contain the same cases")

    report = Report(active)
    for name, old in old_rows.items():
        compare_row(old, new_rows[name], report)

    succeeded = sum(row["ok"] == "1" for row in new_rows.values())
    print(f"cases={len(old_rows)} fitted={succeeded}")
    for name, count in sorted(report.allowed.items()):
        print(f"allowed {name}: {count}")
    if report.unexplained:
        print("UNEXPLAINED DIFFERENCES")
        for (algo, field), count in sorted(report.unexplained.items()):
            print(f"  algo={algo} field={field}: {count}")
        for example in report.examples:
            print("  example", example)
        return 1
    print("PASS: no unexplained differences")
    return 0


if __name__ == "__main__":
    sys.exit(main())
