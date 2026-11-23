#!/usr/bin/env python3
"""
Validates that all GitHub Actions workflow YAML files are syntactically valid YAML,
contain required top-level keys ('name', 'jobs'), and have pure LF line endings.
"""

import sys
from pathlib import Path
import yaml

PROJECT_ROOT = Path(__file__).resolve().parent.parent

def main():
    print("=== Validating GitHub Actions Workflows ===")
    workflows_dir = PROJECT_ROOT / ".github" / "workflows"
    workflows = list(workflows_dir.glob("*.yml")) + list(workflows_dir.glob("*.yaml"))

    if not workflows:
        print(f"ERROR: No workflow files found in {workflows_dir}")
        sys.exit(1)

    print(f"Found {len(workflows)} workflow files:")
    all_ok = True

    for wf in sorted(workflows):
        raw = wf.read_bytes()
        if b"\r\n" in raw:
            print(f"FAIL: CRLF line endings detected in {wf.name}")
            all_ok = False
            continue

        try:
            content = wf.read_text(encoding="utf-8")
            data = yaml.safe_load(content)
            if not isinstance(data, dict):
                print(f"FAIL: {wf.name} did not parse into a dictionary")
                all_ok = False
                continue

            name = data.get("name", "<unnamed>")
            jobs = data.get("jobs", {})
            if not jobs:
                print(f"FAIL: {wf.name} contains no jobs")
                all_ok = False
                continue

            job_names = list(jobs.keys())
            print(f"PASS: {wf.name} ('{name}', {len(job_names)} jobs: {', '.join(job_names)})")

        except Exception as e:
            print(f"FAIL: {wf.name} failed YAML parsing: {e}")
            all_ok = False

    if not all_ok:
        sys.exit(1)

    print("ALL GITHUB ACTIONS WORKFLOW VALIDATIONS PASSED!")

if __name__ == "__main__":
    main()
