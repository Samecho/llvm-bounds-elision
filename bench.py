import json
import subprocess
from pathlib import Path


def run(*command):
    return subprocess.check_output(command, text=True).strip()


def size(path, function):
    for row in run("llvm-nm-18", "--print-size", "--radix=d", path).splitlines():
        fields = row.split()
        if fields[-1] == function:
            return int(fields[1])
    raise ValueError(f"missing symbol {function}")


def main():
    report = {
        "llvm": run("opt-18", "--version").splitlines()[0],
        "boundary_inputs_per_function": 400,
        "builds": {},
    }
    checksums = set()
    builds = ("o2", "pass")
    for build in builds:
        report["builds"][build] = {
            "traps": int(run(f"out/{build}", "check")),
            "scan_bytes": size(f"out/{build}.o", "scan"),
            "retained_trap_function_bytes": size(f"out/{build}.o", "barely_short"),
            "ns_per_call": [],
        }
    for i in range(7):
        for build in builds if i % 2 == 0 else reversed(builds):
            elapsed, check = run(f"out/{build}", "bench").split()
            checksums.add(check)
            report["builds"][build]["ns_per_call"].append(float(elapsed))
    assert len(checksums) == 1, checksums
    assert report["builds"]["o2"]["traps"] == report["builds"]["pass"]["traps"]
    Path("out/results.json").write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
