#!/usr/bin/env python3
"""Reject tracked files that must never be committed to the repository."""

import argparse
import re
import subprocess
import sys

FORBIDDEN = (
    (r"(^|/)\.secrets(/|$)", "local credential directory"),
    (r"(^|/)gh-token$", "GitHub token file"),
    (r"(^|/)\.git-askpass(\.sh)?$", "Git askpass helper"),
    (r"\.pat$", "personal access token file"),
    (r"(^|/)id_(rsa|dsa|ecdsa|ed25519)$", "SSH private key"),
    (r"(^|/)\.env($|\.)", "environment file"),
    (r"(^|/)credentials\.json$", "credentials file"),
    (r"(^|/)service-account[^/]*\.json$", "service account key"),
)


def tracked_files(repo):
    output = subprocess.run(
        ["git", "-C", repo, "ls-files", "-z"],
        check=True,
        capture_output=True,
    ).stdout
    return [path.decode("utf-8", "replace") for path in output.split(b"\0") if path]


def find_violations(paths):
    violations = []
    for path in paths:
        for pattern, description in FORBIDDEN:
            if re.search(pattern, path):
                violations.append(f"{path} ({description})")
                break
    return violations


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", default=".")
    args = parser.parse_args(argv)
    try:
        violations = find_violations(tracked_files(args.repo))
    except subprocess.CalledProcessError as error:
        print(f"ERROR git ls-files failed: {error}", file=sys.stderr)
        return 2
    if violations:
        for violation in violations:
            print(f"FAIL tracked forbidden file: {violation}", file=sys.stderr)
        return 1
    print("No forbidden credential files are tracked.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
