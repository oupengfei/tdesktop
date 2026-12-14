#!/usr/bin/env python3
"""Enforce the change-record and handoff rules for the custom client branch."""

import argparse
import os
import subprocess
import sys

HANDOFF_PATH = "HANDOFF.md"
CHANGE_RECORD_DIR = "docs/changes/"
REQUIRED_SECTIONS = ("变更摘要", "修改内容", "验证", "影响与回滚")
DOC_ONLY_PATHS = (HANDOFF_PATH, "README.md")


class GateError(RuntimeError):
    pass


def git(repo, *args):
    result = subprocess.run(
        ["git", "-C", repo, *args],
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    if result.returncode != 0:
        raise GateError(f"git {' '.join(args)} failed: {result.stderr.strip()}")
    return result.stdout


def existing_commit(repo, ref):
    try:
        return git(repo, "rev-parse", "--verify", f"{ref}^{{commit}}").strip()
    except GateError as error:
        raise GateError(f"cannot resolve commit {ref!r}: {error}") from error


def is_ancestor(repo, commit, ref):
    result = subprocess.run(
        ["git", "-C", repo, "merge-base", "--is-ancestor", commit, ref],
        capture_output=True,
        text=True,
    )
    if result.returncode not in (0, 1):
        raise GateError(
            f"git merge-base --is-ancestor failed: {result.stderr.strip()}"
        )
    return result.returncode == 0


def select_commits(repo, base, head, upstream_ref):
    commits = git(repo, "rev-list", "--reverse", f"{base}..{head}").split()
    selected = []
    skipped = []
    for commit in commits:
        if is_ancestor(repo, commit, upstream_ref):
            skipped.append(commit)
        else:
            selected.append(commit)
    return selected, skipped


def first_parent_changes(repo, commit):
    line = git(repo, "rev-list", "--parents", "-n", "1", commit)
    parents = line.split()[1:]
    if parents:
        output = git(
            repo, "diff", "--name-status", "--find-renames", parents[0], commit
        )
    else:
        output = git(
            repo,
            "diff-tree",
            "--root",
            "--no-commit-id",
            "--name-status",
            "-r",
            commit,
        )
    entries = {}
    for line in output.splitlines():
        if not line.strip():
            continue
        parts = line.split("\t")
        entries[parts[-1]] = parts[0]
    return entries


def parse_sections(text):
    sections = {}
    current = None
    for line in text.splitlines():
        if line.startswith("## "):
            current = line[3:].strip().rstrip("#").strip()
            sections.setdefault(current, "")
        elif current is not None:
            sections[current] += line + "\n"
    return sections


def change_record_problems(text):
    sections = parse_sections(text)
    if not text.strip():
        return ["change record is empty"]
    missing = [
        section
        for section in REQUIRED_SECTIONS
        if not sections.get(section, "").strip()
    ]
    if missing:
        return ["change record is missing required sections: " + ", ".join(missing)]
    return []


def check_commit(repo, commit):
    entries = first_parent_changes(repo, commit)
    problems = []

    handoff_status = entries.get(HANDOFF_PATH)
    if handoff_status is None or handoff_status[0] not in "AMR":
        problems.append(f"{HANDOFF_PATH} was not updated")

    records = [
        path
        for path, status in entries.items()
        if path.startswith(CHANGE_RECORD_DIR)
        and path.endswith(".md")
        and status[0] in "AMR"
    ]
    if not records:
        problems.append(f"no change record under {CHANGE_RECORD_DIR} was added or updated")
    else:
        record_errors = []
        for path in sorted(records):
            try:
                text = git(repo, "show", f"{commit}:{path}")
            except GateError as error:
                record_errors.append(f"{path}: cannot read at this commit: {error}")
                continue
            issues = change_record_problems(text)
            if not issues:
                break
            record_errors.extend(f"{path}: {issue}" for issue in issues)
        else:
            problems.extend(record_errors)

    return problems


def check_range(repo, base, head, upstream_ref):
    base_sha = existing_commit(repo, base)
    head_sha = existing_commit(repo, head)
    upstream_sha = existing_commit(repo, upstream_ref)
    commits, skipped = select_commits(repo, base_sha, head_sha, upstream_sha)
    errors = []
    for commit in commits:
        problems = check_commit(repo, commit)
        if problems:
            subject = git(repo, "show", "-s", "--format=%s", commit).strip()
            for problem in problems:
                errors.append(f"{commit[:12]} ({subject}): {problem}")
    return errors, commits, skipped, base_sha, head_sha


def build_needed(repo, base, head):
    base_sha = existing_commit(repo, base)
    head_sha = existing_commit(repo, head)
    changed = git(repo, "diff", "--name-only", base_sha, head_sha).splitlines()
    for path in changed:
        if path in DOC_ONLY_PATHS or path.startswith("docs/"):
            continue
        return True
    return False


def emit_output(key, value):
    print(f"{key}={value}")
    output = os.environ.get("GITHUB_OUTPUT")
    if output:
        with open(output, "a", encoding="utf-8") as stream:
            stream.write(f"{key}={value}\n")


def command_docs(args):
    errors, commits, skipped, base, head = check_range(
        args.repo, args.base, args.head, args.upstream_ref
    )
    print(f"Docs gate: {base}..{head}")
    print(f"Checked {len(commits)} commit(s), skipped {len(skipped)} upstream commit(s).")
    for commit in skipped:
        print(f"  skipped upstream: {commit[:12]}")
    if errors:
        for error in errors:
            print(f"FAIL {error}", file=sys.stderr)
        return 1
    print("Docs gate passed.")
    return 0


def command_build_needed(args):
    needed = build_needed(args.repo, args.base, args.head)
    emit_output("build", "true" if needed else "false")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    subparsers = parser.add_subparsers(dest="command", required=True)

    docs = subparsers.add_parser("docs", help="check change records and handoff")
    docs.add_argument("--repo", default=".")
    docs.add_argument("--base", required=True)
    docs.add_argument("--head", default="HEAD")
    docs.add_argument("--upstream-ref", default="origin/dev")
    docs.set_defaults(handler=command_docs)

    needed = subparsers.add_parser(
        "build-needed", help="detect if a build is required for a change"
    )
    needed.add_argument("--repo", default=".")
    needed.add_argument("--base", required=True)
    needed.add_argument("--head", default="HEAD")
    needed.set_defaults(handler=command_build_needed)

    args = parser.parse_args(argv)
    try:
        return args.handler(args)
    except GateError as error:
        print(f"ERROR {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
