import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import change_gate  # noqa: E402
import check_tracked_paths  # noqa: E402

GOOD_RECORD = """# 变更记录

## 变更摘要
测试用变更。

## 修改内容
- 修改了测试文件。

## 验证
本地门禁脚本通过。

## 影响与回滚
仅测试环境，回滚为删除本提交。
"""


class GateTestCase(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.repo = self.temp.name
        self.git("init", "-q")
        self.git("config", "user.email", "test@example.com")
        self.git("config", "user.name", "Test")
        self.write("HANDOFF.md", "# Handoff\n\n基线。\n")
        self.write("docs/changes/20260101-baseline.md", GOOD_RECORD)
        self.write("src/app.cpp", "int main() { return 0; }\n")
        self.base = self.commit("baseline")
        self.git("branch", "dev", self.base)
        self.branch = self.git("rev-parse", "--abbrev-ref", "HEAD").strip()

    def tearDown(self):
        self.temp.cleanup()

    def git(self, *args):
        result = subprocess.run(
            ["git", "-C", self.repo, *args],
            capture_output=True,
            text=True,
            encoding="utf-8",
        )
        if result.returncode != 0:
            self.fail(f"git {' '.join(args)} failed: {result.stderr}")
        return result.stdout

    def write(self, path, content):
        target = Path(self.repo) / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(content, encoding="utf-8")

    def commit(self, message):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message)
        return self.git("rev-parse", "HEAD").strip()

    def errors(self, head="HEAD"):
        result, _, _, _, _ = change_gate.check_range(
            self.repo, self.base, head, "dev"
        )
        return result

    def good_change(self, message="good change"):
        self.write("src/app.cpp", "int main() { return 1; }\n")
        self.write("HANDOFF.md", "# Handoff\n\n已更新。\n")
        self.write("docs/changes/20260102-good.md", GOOD_RECORD)
        return self.commit(message)


class DocsGateTests(GateTestCase):
    def test_good_commit_passes(self):
        self.good_change()
        self.assertEqual(self.errors(), [])

    def test_missing_change_record_fails(self):
        self.write("src/app.cpp", "int main() { return 1; }\n")
        self.write("HANDOFF.md", "# Handoff\n\n已更新。\n")
        self.commit("change without record")
        errors = self.errors()
        self.assertTrue(any("no change record" in error for error in errors), errors)

    def test_missing_handoff_fails(self):
        self.write("src/app.cpp", "int main() { return 1; }\n")
        self.write("docs/changes/20260102-good.md", GOOD_RECORD)
        self.commit("change without handoff")
        errors = self.errors()
        self.assertTrue(any("HANDOFF.md was not updated" in error for error in errors), errors)

    def test_incomplete_change_record_fails(self):
        self.write("src/app.cpp", "int main() { return 1; }\n")
        self.write("HANDOFF.md", "# Handoff\n\n已更新。\n")
        self.write(
            "docs/changes/20260102-bad.md",
            "# 变更记录\n\n## 变更摘要\n\n## 修改内容\n改了。\n",
        )
        self.commit("change with incomplete record")
        errors = self.errors()
        self.assertTrue(any("missing required sections" in error for error in errors), errors)

    def test_docs_only_commit_still_needs_record_and_handoff(self):
        self.write("HANDOFF.md", "# Handoff\n\n文档更新。\n")
        self.write("docs/changes/20260102-docs.md", GOOD_RECORD)
        self.commit("docs only")
        self.assertEqual(self.errors(), [])

    def test_upstream_commits_are_skipped(self):
        self.git("checkout", "-q", "dev")
        self.write("src/upstream.cpp", "int upstream() { return 1; }\n")
        upstream = self.commit("upstream change without handoff")
        result, commits, skipped, _, _ = change_gate.check_range(
            self.repo, self.base, upstream, "dev"
        )
        self.assertEqual(result, [])
        self.assertEqual(commits, [])
        self.assertEqual(skipped, [upstream])

    def test_merge_with_docs_passes(self):
        self.git("checkout", "-q", "dev")
        self.write("src/upstream.cpp", "int upstream() { return 1; }\n")
        self.commit("upstream change")
        self.git("checkout", "-q", self.branch)
        self.good_change()
        self.git("merge", "--no-ff", "--no-commit", "dev")
        self.write("HANDOFF.md", "# Handoff\n\n已合并上游。\n")
        self.write("docs/changes/20260102-merge.md", GOOD_RECORD)
        self.commit("merge upstream")
        self.assertEqual(self.errors(), [])

    def test_merge_without_docs_fails(self):
        self.git("checkout", "-q", "dev")
        self.write("src/upstream.cpp", "int upstream() { return 1; }\n")
        self.commit("upstream change")
        self.git("checkout", "-q", self.branch)
        self.good_change()
        self.git("merge", "--no-ff", "--no-commit", "dev")
        self.commit("merge upstream without docs")
        errors = self.errors()
        self.assertTrue(any("merge upstream without docs" in error for error in errors), errors)


class BuildNeededTests(GateTestCase):
    def test_code_change_needs_build(self):
        self.good_change()
        self.assertTrue(change_gate.build_needed(self.repo, self.base, "HEAD"))

    def test_docs_only_does_not_need_build(self):
        self.write("HANDOFF.md", "# Handoff\n\n文档更新。\n")
        self.write("docs/changes/20260102-docs.md", GOOD_RECORD)
        self.commit("docs only")
        self.assertFalse(change_gate.build_needed(self.repo, self.base, "HEAD"))


class TrackedPathTests(unittest.TestCase):
    def test_allowed_public_certificate(self):
        self.assertEqual(
            check_tracked_paths.find_violations(
                ["Telegram/Resources/update/root-public.pem", "docs/PROCESS.md"]
            ),
            [],
        )

    def test_forbidden_credential_paths(self):
        paths = [
            ".secrets/gh-token",
            "gh-token",
            ".git-askpass.sh",
            "foo.pat",
            "keys/id_rsa",
            ".env",
            "config/.env.local",
            "credentials.json",
            "service-account-prod.json",
        ]
        violations = check_tracked_paths.find_violations(paths)
        self.assertEqual(len(violations), len(paths))


if __name__ == "__main__":
    unittest.main()
