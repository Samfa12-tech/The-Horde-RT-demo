import json
from pathlib import Path
import re
import runpy
import unittest
from unittest import mock


ROOT = Path(__file__).resolve().parents[1]
loader = runpy.run_path(str(ROOT / "tools/restore-ci-assets.py"))
manifest = json.loads(loader["MANIFEST"].read_text(encoding="utf-8"))


class CiAssetInventory(unittest.TestCase):
    def test_each_job_fetches_and_checks_out_its_own_bounded_paths(self):
        workflow = (ROOT / ".github/workflows/shared-simulation-host.yml").read_text(encoding="utf-8")
        jobs = re.split(r"^  ([\w-]+):\s*$", workflow.split("\njobs:\n", 1)[1], flags=re.M)
        steps = dict(zip(jobs[1::2], jobs[2::2]))
        for job in ("android-debug", "shared-gameplay", "selected-host-sanitizers", "player-vulkan-host"):
            with self.subTest(job=job):
                self.assertIn(f"run: python tools/restore-ci-assets.py {job}\n", steps[job])
                paths = loader["paths_for_job"](manifest, job)
                with mock.patch("subprocess.run") as git:
                    loader["restore"](paths)
                self.assertEqual(git.call_args_list, [
                    mock.call(["git", "-c", "lfs.fetchexclude=", "lfs", "fetch",
                               "--include=" + ",".join(paths)], cwd=ROOT, check=True),
                    mock.call(["git", "lfs", "checkout", *paths], cwd=ROOT, check=True),
                ])
                self.assertFalse(set(paths) & {"*", "**", "assets/**", "assets/textures/props/runtime/*.ktx2"})
                if job in ("shared-gameplay", "android-debug"):
                    for platform in ("android", "windows"):
                        self.assertIn(f"assets/textures/props/runtime/*.{platform}.ktx2", paths)
                if job == "shared-gameplay":
                    self.assertIn("assets/models/player/viewmodel/runtime/*.glb", paths)

    def test_duplicate_pattern_rejected(self):
        with self.assertRaises(ValueError):
            loader["paths_for_job"]({"common": ["a"], "jobs": {"android-debug": ["a"]}}, "android-debug")


if __name__ == "__main__":
    unittest.main()
