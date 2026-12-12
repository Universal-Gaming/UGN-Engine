#!/usr/bin/env python3
"""Publish checked preview assets; resume only a matching private draft."""

import hashlib
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

DIRECTORY = Path(sys.argv[1]).resolve()
REPOSITORY = os.environ["REPOSITORY"]
COMMIT = os.environ["SOURCE_COMMIT"]
VERSION = os.environ["PREVIEW_VERSION"]
TAG = f"ugn-v{VERSION}"


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def api(resource, method="GET", data=None, missing=False):
    request = urllib.request.Request(
        f"https://api.github.com/repos/{REPOSITORY}/{resource}",
        data=json.dumps(data).encode() if data is not None else None,
        method=method,
        headers={
            "Authorization": f"Bearer {os.environ['GH_TOKEN']}",
            "Accept": "application/vnd.github+json",
            "Content-Type": "application/json",
            "User-Agent": "UGN-preview-publisher",
        },
    )
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            return json.load(response)
    except urllib.error.HTTPError as error:
        if missing and error.code == 404:
            return None
        raise RuntimeError(f"GitHub {method} {resource} failed with HTTP {error.code}") from None


def find_release():
    # The by-tag endpoint is documented for published releases. Listing with the
    # workflow token also finds private drafts left by an interrupted upload.
    page = 1
    while True:
        releases = api(f"releases?per_page=100&page={page}")
        for release in releases:
            if release["tag_name"] == TAG:
                return release
        if len(releases) < 100:
            return None
        page += 1


def verify_tag(reference):
    require(
        reference["object"]["type"] == "commit" and reference["object"]["sha"] == COMMIT,
        "Existing tag does not point directly at this exact source commit; refusing to reuse or move it",
    )


def sha256(path):
    with path.open("rb") as stream:
        return "sha256:" + hashlib.file_digest(stream, "sha256").hexdigest()


def verify_assets(release, expected, require_complete=False):
    require(release["draft"] is True, "An existing public release must never be changed")
    found = set()
    for asset in release["assets"]:
        name = asset["name"]
        require(name in expected and name not in found, f"Unexpected or duplicate draft asset: {name}")
        found.add(name)
        path = expected[name]
        require(asset["state"] == "uploaded", f"Draft asset upload is incomplete: {name}")
        require(
            asset["size"] == path.stat().st_size and asset.get("digest") == sha256(path),
            f"Draft asset differs from the checked local file: {name}; refusing to overwrite it",
        )
    if require_complete:
        require(found == set(expected), "Some checked release assets are still missing")
    return found


def gh(*args):
    subprocess.run(["gh", *args, "--repo", REPOSITORY], check=True, cwd=DIRECTORY)


def main():
    require(re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+-preview\.[0-9]+", VERSION), "Invalid preview version")
    require(re.fullmatch(r"[0-9a-f]{40}", COMMIT), "Expected an exact source commit")
    expected = {
        path.name: path
        for path in DIRECTORY.iterdir()
        if path.suffix in (".zip", ".tpz") or path.name == "SHA256SUMS.txt"
    }
    require(expected and "SHA256SUMS.txt" in expected, "Checked release payloads are missing")
    release = find_release()
    if release:
        require(release["draft"] is True, "Release already public; no assets or metadata will be changed")
    reference = api(f"git/ref/tags/{TAG}", missing=True)
    if reference:
        verify_tag(reference)
    else:
        require(release is None, "A pre-existing draft without a source tag is not a resumable workflow draft")
        # POST fails on a conflicting tag. There is deliberately no PATCH/delete
        # or force path anywhere in this publisher.
        reference = api("git/refs", "POST", {"ref": f"refs/tags/{TAG}", "sha": COMMIT})
        verify_tag(reference)
    if release is None:
        gh(
            "release",
            "create",
            TAG,
            "--verify-tag",
            "--draft",
            "--prerelease",
            "--latest=false",
            "--target",
            COMMIT,
            "--title",
            f"UGN Engine {VERSION} — Windows x64 preview",
            "--notes-file",
            "release-notes.md",
        )
        release = find_release()
        require(release is not None, "The new private draft could not be retrieved")
    found = verify_assets(release, expected)
    missing = sorted(set(expected) - found)
    if missing:
        # No --clobber: a concurrent or conflicting asset cannot be overwritten.
        gh("release", "upload", TAG, *(str(expected[name]) for name in missing))
    release = api(f"releases/{release['id']}")
    verify_assets(release, expected, require_complete=True)
    verify_tag(api(f"git/ref/tags/{TAG}"))
    gh(
        "release",
        "edit",
        TAG,
        "--draft=false",
        "--prerelease",
        "--latest=false",
        "--verify-tag",
        "--title",
        f"UGN Engine {VERSION} — Windows x64 preview",
        "--notes-file",
        "release-notes.md",
    )
    published = api(f"releases/{release['id']}")
    require(published["draft"] is False and published["prerelease"] is True, "Prerelease publication was not confirmed")
    print(f"Published {published['html_url']} with {len(expected)} verified assets from {COMMIT}")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(f"::error::{error}", file=sys.stderr)
        raise
