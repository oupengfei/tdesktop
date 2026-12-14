#!/usr/bin/env bash
set -euo pipefail

event="${GITHUB_EVENT_NAME:-}"
base=""
upstream_ref="${UPSTREAM_REF:-origin/dev}"

git fetch --no-tags origin dev:refs/remotes/origin/dev >/dev/null 2>&1 || true

if [[ "$event" == "pull_request" || "$event" == "pull_request_target" ]]; then
  base="$(python3 -c 'import json, os; print(json.load(open(os.environ["GITHUB_EVENT_PATH"]))["pull_request"]["base"]["sha"])')"
elif [[ "$event" == "push" ]]; then
  base="$(python3 -c 'import json, os; print(json.load(open(os.environ["GITHUB_EVENT_PATH"]))["before"])')"
fi

if [[ -z "$base" || "$base" =~ ^0+$ ]]; then
  base="$(git merge-base HEAD "$upstream_ref")"
fi

echo "$base"
