#!/usr/bin/env python3
"""Export fitting records from a project database for CalibFingerprint.

The database is opened read-only. The output is a local file and must not be
committed, because it may contain customer calibration data.
"""
import argparse
import sqlite3
import struct

SEGMENTED_MODELS = {11, 12, 13}


def read_varint(data, pos):
    value, shift = 0, 0
    while True:
        byte = data[pos]
        pos += 1
        value |= (byte & 0x7F) << shift
        shift += 7
        if not byte & 0x80:
            return value, pos


def read_fields(data):
    """Yield (field number, wire type, value) from a protobuf message."""
    pos = 0
    while pos < len(data):
        tag, pos = read_varint(data, pos)
        field, wire = tag >> 3, tag & 7
        if wire == 0:
            value, pos = read_varint(data, pos)
        elif wire == 1:
            value, pos = data[pos : pos + 8], pos + 8
        elif wire == 2:
            size, pos = read_varint(data, pos)
            value, pos = data[pos : pos + size], pos + size
        elif wire == 5:
            value, pos = data[pos : pos + 4], pos + 4
        else:
            raise ValueError(f"Unsupported wire type {wire}")
        yield field, wire, value


def segment_settings(blob):
    """Return (segment start points, polynomial degree) from a stored blob.

    Reads both the pre-refactor messages (segments in field 1, degree in field
    2) and the current Coefficients message (segments in 2, degree in 3).
    """
    starts, degree = [], 2
    for _, wire, value in read_fields(blob):
        if wire == 0:
            degree = value
        elif wire == 2:
            for field, inner_wire, inner in read_fields(value):
                if field == 1 and inner_wire == 5:
                    starts.append(struct.unpack("<f", inner)[0])
    return starts, degree


def nearest_sample(value, samples):
    return min(samples, key=lambda sample: abs(sample - value))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("database")
    parser.add_argument("output")
    args = parser.parse_args()

    connection = sqlite3.connect(f"file:{args.database}?mode=ro&immutable=1", uri=True)
    with open(args.output, "w", encoding="ascii") as output:
        rows = connection.execute(
            "select id, calib_method, line_min, line_max, calib_para"
            " from d_fitting order by id"
        ).fetchall()
        for fitting_id, algo, low, high, blob in rows:
            points = connection.execute(
                "select solubility, reactivity from d_fitt_point"
                " where fitting_id = ? order by id",
                (fitting_id,),
            ).fetchall()
            if not points:
                continue
            knots, degree = [], 2
            if algo in SEGMENTED_MODELS and blob:
                starts, degree = segment_settings(blob)
                # Stored knots are floats; the fit requires exact calibrators.
                samples = [x for x, _ in points]
                knots = [nearest_sample(start, samples) for start in starts[1:]]
            fields = [f"db-{fitting_id}", algo, repr(low), repr(high), degree, len(knots)]
            fields += [repr(knot) for knot in knots]
            fields.append(len(points))
            for x, y in points:
                fields += [repr(x), repr(y)]
            output.write(" ".join(str(field) for field in fields) + "\n")


if __name__ == "__main__":
    main()
