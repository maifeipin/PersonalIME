"""Resolve a single release version for the Windows and macOS jobs."""
import os
import re
import subprocess

STABLE = r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)"


def stable_parts(version):
    match = re.fullmatch(STABLE, version)
    if not match:
        raise ValueError(f"Expected a stable X.Y.Z version, got {version!r}")
    return tuple(map(int, match.groups()))


def resolve(ref, requested, sha, tags, latest):
    current = stable_parts(latest.removeprefix("v"))
    version = requested.strip().removeprefix("v")
    if ref.startswith("refs/tags/"):
        tag = ref.removeprefix("refs/tags/v")
        if version and version != tag:
            raise ValueError("Version conflicts with the selected tag")
        version = tag
    if not version:
        major, minor, patch = current
        version = f"{major}.{minor}.{patch + 1}"
        # A retry must never release an older commit as a new patch.
        for tag, commit in tags.items():
            if commit == sha and re.fullmatch("v" + STABLE, tag):
                version = tag[1:]
                break
    if stable_parts(version) < current:
        raise ValueError("Refusing to move Latest backwards")
    if tags.get("v" + version, sha) != sha:
        raise ValueError("Release tag already points to another commit")
    return version


if __name__ == "__main__":
    def output(*args):
        return subprocess.check_output(args, text=True).strip()

    tags = {}
    for line in output("git", "show-ref", "--tags", "--dereference").splitlines():
        commit, ref = line.split()
        tags[ref.removeprefix("refs/tags/").removesuffix("^{}")] = commit
    ref = os.environ["GITHUB_REF"]
    requested = os.environ.get("REQUESTED_VERSION", "")
    latest = output("gh", "api", f"repos/{os.environ['GITHUB_REPOSITORY']}/releases/latest",
                    "--jq", ".tag_name")
    version = resolve(ref, requested, os.environ["GITHUB_SHA"], tags, latest)
    print(f"Release v{version}")
    with open(os.environ["GITHUB_OUTPUT"], "a") as out:
        print(f"version={version}", file=out)
