"""Hydrate only the Git LFS paths used by one CI job."""

import argparse
import json
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / ".github/ci-lfs-assets.json"


def paths_for_job(manifest, job):
    paths = list(manifest["common"])
    if job != "android-debug":
        paths.extend(manifest["native-host"])
    paths.extend(manifest["jobs"][job])
    if not paths or len(paths) != len(set(paths)):
        raise ValueError(f"{job} has an empty or duplicate LFS selection")
    return paths


def restore(paths):
    # A checkout can exclude large source assets by default. Override that
    # setting only for this explicit fetch, then materialize the same paths.
    subprocess.run(
        ["git", "-c", "lfs.fetchexclude=", "lfs", "fetch", "--include=" + ",".join(paths)],
        cwd=ROOT, check=True,
    )
    subprocess.run(["git", "lfs", "checkout", *paths], cwd=ROOT, check=True)


if __name__ == "__main__":
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("job", choices=manifest["jobs"])
    restore(paths_for_job(manifest, parser.parse_args().job))
