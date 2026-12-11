"""Normalize official-JAR compatibility evidence; never count aliases as tests."""
import argparse
import csv
import json
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def first(row, names, default=None):
    return next((row[k] for k in names if k in row), default)


def collect(root):
    evidence = root / "compat-evidence"
    catalog = []
    for era in ("legacy", "modern"):
        document = json.loads((root / "version" / era / "releases.json").read_text())
        catalog.extend((era, item) for item in document["releases"])
    aggregate = evidence / "legacy_late" / "report.json"
    late = ({row["version"]: row for row in json.loads(aggregate.read_text())["versions"]}
            if aggregate.is_file() else {})
    results = []
    for era, item in catalog:
        release = item["id"]
        paths = list(evidence.glob(f"*/{release}.json"))
        if len(paths) > 1:
            raise ValueError(f"multiple reports for {release}: {paths}")
        sha = (item["server"] or {}).get("sha1", "")
        points, mismatches, status, note, source = 0, "", "not-tested", "", ""
        if release in late and paths:
            raise ValueError(f"duplicate evidence for {release}")
        if paths or release in late:
            path = paths[0] if paths else aggregate
            report = json.loads(path.read_text()) if paths else late[release]
            source = path.relative_to(root).as_posix()
            if first(report, ["id", "release", "version"]) != release:
                raise ValueError(f"misnamed report: {path}")
            actual_sha = first(report, ["serverSha1", "server_sha1"])
            if actual_sha != sha:
                status, note = "unverified-jar", f"reported {actual_sha!r}, expected {sha}"
            else:
                points = first(report, ["samples", "official_blocks", "testedCoordinateCount", "compared", "samples_compared"], 0)
                mismatches = first(report, ["mismatches", "mismatchCount", "mismatch_count"], "")
                lookup = first(report, ["nativeLookup", "native_lookup", "native_release", "native_version"])
                if isinstance(points, dict): points = sum(points.values())
                if isinstance(mismatches, dict): mismatches = sum(mismatches.values())
                batch_mismatches = report.get("batch_mismatches", 0)
                if batch_mismatches:
                    mismatches = (mismatches or 0) + (len(batch_mismatches) if isinstance(batch_mismatches, list) else batch_mismatches)
                rawstate = str(report.get("status", ""))
                if points and isinstance(mismatches, int):
                    # Exact-lookup status is separately reported if known to the harness.
                    status = "sample-mismatch" if mismatches else "sample-match"
                    if lookup is not None and lookup != release:
                        status, note = "family-only", f"native lookup: {lookup}"
                else:
                    status = rawstate or "not-tested"
                    note = str(first(report, ["error", "reason", "notes"], ""))
        results.append(dict(release=release, era=era, recipe=item["recipe"], server_sha1=sha,
            comparisons=points, mismatches=mismatches, status=status, evidence=source, note=note))
    return results


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--root", type=Path, default=ROOT)
    p.add_argument("--output", type=Path, default=ROOT / "compat-evidence" / "matrix.csv")
    args = p.parse_args()
    results = collect(args.root)
    with args.output.open("w", newline="") as f:
        w = csv.DictWriter(f, results[0].keys(), lineterminator="\n")
        w.writeheader()
        w.writerows(results)
    print(" / ".join(f"{count} {status}" for status, count in sorted(Counter(r["status"] for r in results).items())))
