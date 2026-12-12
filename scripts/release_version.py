"""Resolve a single release version for the Windows and macOS jobs."""
import os
import re
import subprocess

STABLE = r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)"


def next_rc(latest, tags, sha):
    match = re.fullmatch("v" + STABLE, latest)
    if not match:
        raise ValueError(f"Expected a stable vX.Y.Z release, got {latest!r}")
    major, minor, patch = match.groups()
    base = f"{major}.{minor}.{int(patch) + 1}"
    if "v" + base in tags:
        raise ValueError(f"v{base} is already tagged. Finish its stable release first.")
    highest = 0
    for tag, commit in tags.items():
        rc = re.fullmatch(re.escape(f"v{base}-rc.") + r"([1-9][0-9]*)", tag)
        if rc:
            if commit == sha:
                return tag[1:]  # Retry the same release without consuming another number.
            highest = max(highest, int(rc[1]))
    return f"{base}-rc.{highest + 1}"


def resolve(ref, requested, sha, tags, latest):
    version = requested.strip().removeprefix("v")
    if ref.startswith("refs/tags/"):
        tag = ref.removeprefix("refs/tags/v")
        if version and version != tag:
            raise ValueError("Version conflicts with the selected tag")
        version = tag
    if not version:
        version = next_rc(latest, tags, sha)
    if not re.fullmatch(STABLE + r"(-rc\.[1-9][0-9]*)?", version):
        raise ValueError("Expected X.Y.Z or X.Y.Z-rc.N")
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
    latest = ""
    if not requested.strip() and not ref.startswith("refs/tags/"):
        latest = output("gh", "api", f"repos/{os.environ['GITHUB_REPOSITORY']}/releases/latest",
                        "--jq", ".tag_name")
    version = resolve(ref, requested, os.environ["GITHUB_SHA"], tags, latest)
    print(f"Release v{version}")
    with open(os.environ["GITHUB_OUTPUT"], "a") as out:
        print(f"version={version}", file=out)
        print(f"prerelease={str('-rc.' in version).lower()}", file=out)
