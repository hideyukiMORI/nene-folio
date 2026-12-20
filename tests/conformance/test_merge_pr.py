"""Observe the real merge command's external effects around Ready and failed CI (#769)."""

import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
TOOL = ROOT / "tools/merge-pr.ps1"
LIST_TOOL = ROOT / "tools/list-merged-worktrees.ps1"
FIXTURE_HEAD = "1111111111111111111111111111111111111111"
BRANCH = "fix/123-fixture"
PROBE = Path(__file__).with_name("merge_pr_probe.ps1")


def check(name, conclusion, *, started="9999-12-31T00:00:00Z", suite=2):
    return {"name": name, "status": "in_progress" if conclusion is None else "completed",
            "conclusion": conclusion, "suite": suite, "started": started}


def frame(conclusion, *, suite=2):
    return {"rows": [check("full-gate", conclusion, suite=suite),
                     check("check", conclusion, suite=suite)]}


class MergePrTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.shell = shutil.which("pwsh")
        if cls.shell is None:
            raise RuntimeError("PowerShell is required to verify the merge command")
        cls.test_root = Path(os.environ.get("NENEFOLIO_MERGE_TEST_ROOT", ROOT / "out/merge-pr-tests"))
        if not cls.test_root.is_absolute():
            raise ValueError("test root must be absolute")
        cls.test_root.mkdir(parents=True, exist_ok=True)

    def invoke(self, draft, frames, *, known_suites=(1,), suite_exit=0, later_suites=None,
               directory=None, cwd=None, head=FIXTURE_HEAD, cross_repository=False,
               merged_pulls=None, list_tool=False):
        # Keep raw logs and each scenario for the task owner's preservation and cleanup.
        if directory is None:
            directory = Path(tempfile.mkdtemp(prefix=self._testMethodName + "-", dir=self.test_root))
        scenario = directory / "scenario.json"
        calls = directory / "calls.jsonl"
        scenario.write_text(json.dumps({"draft": draft, "frames": frames,
                                        "knownSuites": known_suites, "suiteExit": suite_exit,
                                        "laterSuites": later_suites, "headRefOid": head,
                                        "crossRepository": cross_repository,
                                        "realGit": cwd is not None,
                                        "mergedPulls": merged_pulls or {}}),
                            encoding="utf-8")
        command = [self.shell, "-NoProfile", "-File", str(PROBE),
                   "-Tool", str(LIST_TOOL if list_tool else TOOL),
                   "-Scenario", str(scenario), "-Calls", str(calls)]
        if list_tool:
            command.append("-List")
        result = subprocess.run(command, cwd=cwd or directory, capture_output=True, timeout=60,
                                creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0)
        (directory / "stdout.log").write_bytes(result.stdout)
        (directory / "stderr.log").write_bytes(result.stderr)
        (directory / "process.json").write_text(
            json.dumps({"argv": command, "exitCode": result.returncode}), encoding="utf-8")
        recorded = [json.loads(line) for line in calls.read_text(encoding="utf-8-sig").splitlines()]
        return result, recorded

    def git(self, cwd, *arguments):
        command = ["git", "-c", "user.name=fixture", "-c", "user.email=fixture@example.invalid",
                   "-c", "commit.gpgsign=false", "-c", "core.autocrlf=false", *arguments]
        result = subprocess.run(command, cwd=cwd, capture_output=True, timeout=60,
                                creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0)
        self.assertEqual(0, result.returncode, result.stderr.decode("utf-8", errors="replace"))
        return result.stdout.decode("utf-8").strip()

    def fixture(self):
        """A real repository on main and an additional worktree on the pull request's branch."""
        directory = Path(tempfile.mkdtemp(prefix=self._testMethodName + "-", dir=self.test_root))
        repo, worktree = directory / "repo", directory / "worktree"
        repo.mkdir()
        self.git(repo, "init", "--quiet", "--initial-branch=main")
        (repo / ".gitignore").write_text("/build/\n", encoding="utf-8")
        (repo / "kept.txt").write_text("main\n", encoding="utf-8")
        self.git(repo, "add", "--all")
        self.git(repo, "commit", "--quiet", "--message", "fixture main")
        self.git(repo, "worktree", "add", "--quiet", "-b", BRANCH, str(worktree))
        (worktree / "change.txt").write_text("change\n", encoding="utf-8")
        self.git(worktree, "add", "--all")
        self.git(worktree, "commit", "--quiet", "--message", "fixture change")
        return directory, repo, worktree, self.git(worktree, "rev-parse", "HEAD")

    def merge_in(self, directory, repo, head, **options):
        result, calls = self.invoke(False, [frame("success")], directory=directory, cwd=repo,
                                    head=head, **options)
        self.assertEqual(0, result.returncode, result.stderr.decode("utf-8", errors="replace"))
        self.assertEqual(1, len(self.actions(calls, "gh", ["pr", "merge"])))
        payload = json.loads(result.stdout.decode("utf-8-sig"))
        self.assertTrue(payload["merged"])
        return payload["worktrees"], calls

    def expect_kept(self, worktrees, worktree, calls, reason):
        self.assertEqual(1, len(worktrees))
        self.assertFalse(worktrees[0]["removed"])
        self.assertIn(reason, worktrees[0]["reason"])
        self.assertTrue((worktree / "change.txt").is_file())
        self.assertEqual([], self.actions(calls, "git", ["worktree", "remove"]))

    def actions(self, recorded, program, prefix):
        return [row["arguments"] for row in recorded
                if row["program"] == program and row["arguments"][:len(prefix)] == prefix]

    def check_reads(self, recorded):
        return [args for args in self.actions(recorded, "gh", ["api"])
                if "/check-runs?" in args[1]]

    def expect_stopped(self, result, recorded, ready):
        self.assertEqual(1, result.returncode, result.stderr.decode("utf-8", errors="replace"))
        self.assertIn(b"checks failed:", result.stderr)
        self.assertEqual(ready, self.actions(recorded, "gh", ["pr", "ready"]))
        self.assertEqual([], self.actions(recorded, "gh", ["pr", "merge"]))
        self.assertEqual([], self.actions(recorded, "git", []))
        self.assertEqual([], self.actions(recorded, "gh", ["issue", "view"]))

    def expect_merged(self, result, recorded, ready):
        self.assertEqual(0, result.returncode, result.stderr.decode("utf-8", errors="replace"))
        self.assertEqual(b"", result.stderr)
        self.assertEqual(ready, self.actions(recorded, "gh", ["pr", "ready"]))
        self.assertEqual([["pr", "merge", "99", "--squash", "--subject",
                           "fix(tools): 確定した失敗で停止する (#123)"]],
                         self.actions(recorded, "gh", ["pr", "merge"]))
        self.assertEqual([["rev-parse", "--abbrev-ref", "HEAD"], ["pull", "--ff-only"],
                          ["worktree", "list", "--porcelain"]],
                         self.actions(recorded, "git", []))
        payload = json.loads(result.stdout.decode("utf-8-sig"))
        self.assertTrue(payload["merged"] and payload["mainSynced"])
        self.assertEqual([], payload["worktrees"])
        self.assertEqual([{"number": 123, "state": "CLOSED"}], payload["closedIssues"])

    def test_ready_failure_does_not_restart_ci(self):
        result, calls = self.invoke(True, [frame("failure")])
        self.expect_stopped(result, calls, [["pr", "ready", "99"]])
        self.assertEqual([], self.actions(calls, "sleep", []))

    def test_ready_cancellation_does_not_restart_ci(self):
        result, calls = self.invoke(True, [frame("cancelled")])
        self.expect_stopped(result, calls, [["pr", "ready", "99"]])
        self.assertEqual([], self.actions(calls, "sleep", []))

    def test_already_ready_ambiguous_failure_resynchronizes_only_once(self):
        result, calls = self.invoke(False, [frame("failure"), frame("failure", suite=3)],
                                    known_suites=(1, 2))
        self.expect_stopped(result, calls,
                            [["pr", "ready", "99", "--undo"], ["pr", "ready", "99"]])
        self.assertEqual(2, len(self.check_reads(calls)))

    def test_old_draft_failure_is_ignored_while_current_ci_finishes(self):
        stale = check("check", "failure", started="2000-01-01T00:00:00Z", suite=4)
        result, calls = self.invoke(True, [{"rows": [stale]},
                                          {"rows": [stale, check("full-gate", None)]},
                                          frame("success")])
        self.expect_merged(result, calls, [["pr", "ready", "99"]])
        self.assertEqual(3, len(self.check_reads(calls)))

    def test_known_draft_failure_inside_clock_tolerance_is_ignored(self):
        stale = frame("failure", suite=1)["rows"]
        result, calls = self.invoke(True, [{"rows": stale},
                                          {"rows": stale + frame(None)["rows"]},
                                          {"rows": stale + frame("success")["rows"]}])
        self.expect_merged(result, calls, [["pr", "ready", "99"]])
        self.assertEqual(3, len(self.check_reads(calls)))

    def test_known_success_cannot_hide_failure_of_new_run(self):
        stale = frame("success", suite=1)["rows"]
        result, calls = self.invoke(True, [{"rows": stale},
                                          {"rows": stale + frame(None)["rows"]},
                                          {"rows": stale + frame("failure")["rows"]}])
        self.expect_stopped(result, calls, [["pr", "ready", "99"]])
        self.assertEqual(3, len(self.check_reads(calls)))

    def test_suite_read_failure_prevents_ready_and_undo(self):
        for draft in (True, False):
            with self.subTest(draft=draft):
                result, calls = self.invoke(draft, [frame("failure")], suite_exit=1)
                self.assertEqual(1, result.returncode)
                self.assertIn(b"suite read failed", result.stderr)
                self.assertEqual([], self.actions(calls, "gh", ["pr", "ready"]))
                self.assertEqual([], self.actions(calls, "gh", ["pr", "merge"]))
                self.assertEqual([], self.actions(calls, "git", []))

    def test_queued_ci_is_not_cancelled_by_resending_ready(self):
        # #1328: Ready started CI, but its suite waits for a runner and has no check-run yet. The
        # tool must keep waiting, not resend Ready (concurrency would cancel the queued run).
        empty = {"rows": []}
        result, calls = self.invoke(True, [empty, empty, empty, frame("success")],
                                    known_suites=(1,), later_suites=(1, 2))
        self.assertEqual(0, result.returncode, result.stderr.decode("utf-8", errors="replace"))
        self.assertIn(b"a new check suite exists; waiting", result.stderr)
        self.assertEqual([["pr", "ready", "99"]], self.actions(calls, "gh", ["pr", "ready"]))
        self.assertEqual(1, len(self.actions(calls, "gh", ["pr", "merge"])))

    def test_ci_that_never_started_gets_ready_once_more(self):
        empty = {"rows": []}
        result, calls = self.invoke(True, [empty, empty, empty, frame("success")],
                                    known_suites=(1,), later_suites=(1,))
        self.assertEqual(0, result.returncode, result.stderr.decode("utf-8", errors="replace"))
        self.assertIn(b"resending ready once", result.stderr)
        self.assertEqual([["pr", "ready", "99"], ["pr", "ready", "99", "--undo"],
                          ["pr", "ready", "99"]], self.actions(calls, "gh", ["pr", "ready"]))
        self.assertEqual(1, len(self.actions(calls, "gh", ["pr", "merge"])))

    def test_already_ready_success_merges_without_restarting_ci(self):
        result, calls = self.invoke(False, [frame("success")])
        self.expect_merged(result, calls, [])
        self.assertEqual(1, len(self.check_reads(calls)))

    # #1538: after the merge, the tool removes the merged branch's additional worktree, without
    # force, only when nothing in it can be lost. Branches and commits stay.

    def test_clean_pushed_worktree_is_removed_and_its_branch_stays(self):
        directory, repo, worktree, head = self.fixture()
        (worktree / "build").mkdir()
        (worktree / "build" / "ignored.obj").write_text("output\n", encoding="utf-8")
        worktrees, calls = self.merge_in(directory, repo, head)
        self.assertEqual([{"path": worktree.as_posix(), "removed": True, "reason": ""}], worktrees)
        self.assertFalse(worktree.exists())
        self.assertEqual(1, len(self.actions(calls, "git", ["worktree", "remove"])))
        self.assertNotIn("--force", json.dumps(calls))
        self.assertEqual(head, self.git(repo, "rev-parse", BRANCH))
        self.assertTrue((repo / "kept.txt").is_file())

    def test_worktree_with_uncommitted_change_stays(self):
        directory, repo, worktree, head = self.fixture()
        (worktree / "change.txt").write_text("edited\n", encoding="utf-8")
        worktrees, calls = self.merge_in(directory, repo, head)
        self.expect_kept(worktrees, worktree, calls, "uncommitted changes or untracked files")
        self.assertEqual("edited\n", (worktree / "change.txt").read_text(encoding="utf-8"))

    def test_worktree_with_untracked_file_stays(self):
        directory, repo, worktree, head = self.fixture()
        (worktree / "notes.txt").write_text("only copy\n", encoding="utf-8")
        worktrees, calls = self.merge_in(directory, repo, head)
        self.expect_kept(worktrees, worktree, calls, "uncommitted changes or untracked files")
        self.assertTrue((worktree / "notes.txt").is_file())

    def test_worktree_with_unpushed_commit_stays(self):
        directory, repo, worktree, head = self.fixture()
        (worktree / "later.txt").write_text("later\n", encoding="utf-8")
        self.git(worktree, "add", "--all")
        self.git(worktree, "commit", "--quiet", "--message", "not pushed")
        worktrees, calls = self.merge_in(directory, repo, head)
        self.expect_kept(worktrees, worktree, calls, "is not the merged head")

    @unittest.skipUnless(os.name == "nt", "junctions are a Windows construct")
    def test_junction_target_survives_the_removal(self):
        import _winapi
        directory, repo, worktree, head = self.fixture()
        outputs = directory / "outputs"
        outputs.mkdir()
        (outputs / "evidence.txt").write_text("evidence\n", encoding="utf-8")
        _winapi.CreateJunction(str(outputs), str(worktree / "build"))
        worktrees, _ = self.merge_in(directory, repo, head)
        self.assertEqual([True], [row["removed"] for row in worktrees], worktrees)
        self.assertFalse(worktree.exists())
        self.assertEqual("evidence\n", (outputs / "evidence.txt").read_text(encoding="utf-8"))

    @unittest.skipUnless(os.name == "nt", "junctions are a Windows construct")
    def test_locked_worktree_stays_with_its_junction(self):
        # git refuses to remove a locked worktree; the junction must not be unlinked before that.
        import _winapi
        directory, repo, worktree, head = self.fixture()
        outputs = directory / "outputs"
        outputs.mkdir()
        (outputs / "evidence.txt").write_text("evidence\n", encoding="utf-8")
        _winapi.CreateJunction(str(outputs), str(worktree / "build"))
        self.git(repo, "worktree", "lock", str(worktree))
        worktrees, calls = self.merge_in(directory, repo, head)
        self.expect_kept(worktrees, worktree, calls, "locked")
        self.assertTrue((worktree / "build" / "evidence.txt").is_file())

    def test_untracked_file_hidden_by_configuration_still_blocks(self):
        directory, repo, worktree, head = self.fixture()
        self.git(repo, "config", "status.showUntrackedFiles", "no")
        (worktree / "notes.txt").write_text("only copy\n", encoding="utf-8")
        worktrees, calls = self.merge_in(directory, repo, head)
        self.expect_kept(worktrees, worktree, calls, "uncommitted changes or untracked files")
        self.assertTrue((worktree / "notes.txt").is_file())

    def test_change_hidden_by_index_flag_still_blocks(self):
        for flag in ("--skip-worktree", "--assume-unchanged"):
            with self.subTest(flag=flag):
                directory, repo, worktree, head = self.fixture()
                self.git(worktree, "update-index", flag, "change.txt")
                (worktree / "change.txt").write_text("edited\n", encoding="utf-8")
                worktrees, calls = self.merge_in(directory, repo, head)
                self.expect_kept(worktrees, worktree, calls, "hidden from git status")
                self.assertEqual("edited\n",
                                 (worktree / "change.txt").read_text(encoding="utf-8"))

    def test_missing_merged_head_removes_nothing_and_still_reports_the_merge(self):
        directory, repo, worktree, _ = self.fixture()
        worktrees, calls = self.merge_in(directory, repo, "")
        self.expect_kept(worktrees, worktree, calls, "merged head is unknown")

    def test_main_checkout_on_the_merged_branch_is_not_a_target(self):
        directory, repo, worktree, head = self.fixture()
        self.git(repo, "worktree", "remove", str(worktree))
        self.git(repo, "switch", "--quiet", BRANCH)
        worktrees, calls = self.merge_in(directory, repo, head)
        self.assertEqual([], worktrees)
        self.assertTrue((repo / "change.txt").is_file())
        self.assertEqual([], self.actions(calls, "git", ["worktree", "remove"]))

    def test_worktree_holding_the_current_directory_stays(self):
        directory, repo, worktree, head = self.fixture()
        worktrees, calls = self.merge_in(directory, worktree, head)
        self.expect_kept(worktrees, worktree, calls, "current directory is inside it")

    def test_fork_pull_request_leaves_same_named_worktree(self):
        directory, repo, worktree, head = self.fixture()
        worktrees, calls = self.merge_in(directory, repo, head, cross_repository=True)
        self.assertEqual([], worktrees)
        self.assertTrue(worktree.is_dir())
        self.assertEqual([], self.actions(calls, "git", ["worktree"]))

    def test_list_counts_only_worktrees_of_merged_branches(self):
        directory, repo, worktree, head = self.fixture()
        open_worktree = directory / "open"
        self.git(repo, "worktree", "add", "--quiet", "-b", "feat/7-open", str(open_worktree))
        self.git(repo, "worktree", "add", "--quiet", "--detach", str(directory / "release"))
        (worktree / "notes.txt").write_text("only copy\n", encoding="utf-8")
        pulls = {BRANCH: [{"number": 99, "headRefOid": head, "isCrossRepository": False}]}
        result, calls = self.invoke(False, [], directory=directory, cwd=repo, merged_pulls=pulls,
                                    list_tool=True)
        self.assertEqual(0, result.returncode, result.stderr.decode("utf-8", errors="replace"))
        payload = json.loads(result.stdout.decode("utf-8-sig"))
        self.assertEqual(1, payload["count"])
        self.assertEqual([{"path": worktree.as_posix(), "branch": BRANCH, "pr": 99,
                           "blocker": "it has uncommitted changes or untracked files"}],
                         payload["worktrees"])
        self.assertEqual([], self.actions(calls, "git", ["worktree", "remove"]))
        self.assertTrue(worktree.is_dir() and open_worktree.is_dir())


if __name__ == "__main__":
    unittest.main()
