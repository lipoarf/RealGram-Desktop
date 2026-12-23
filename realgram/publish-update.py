#!/usr/bin/env python3
"""Publishes a RealGram build for Windows, so the installed ones learn of it and update themselves.

    python realgram/publish-update.py <GitHub Actions run id>
    python realgram/publish-update.py <GitHub Actions run id> --dry-run     packs and checks, publishes nothing

The versions come from realgram_releases.cpp; the newest one is the build's. The program becomes a release of
UPDATES_REPO, and the "windows" part of updates.json there tells the program about it. The rest of updates.json is the
iPhone's and is left as it is.

Needs `gh`, signed in to the account that owns UPDATES_REPO.
"""
import base64
import hashlib
import json
import pathlib
import subprocess
import sys
import tempfile
import zipfile

BUILD_REPO = "lipoarf/RealGram-Desktop"
UPDATES_REPO = "lipoarf/RealGram-updates"
ROOT = pathlib.Path(__file__).resolve().parent.parent
RELEASES = ROOT / "Telegram/SourceFiles/realgram/realgram_releases.cpp"
# What RealGram accepts: realgram_installer.cpp, realgram_updates.cpp.
PROGRAM = "RealGram.exe"
MAX_FILES = 100


def gh(*args, check=True, stdin=None):
    result = subprocess.run(["gh", *args], capture_output=True, input=stdin)
    if check and result.returncode != 0:
        sys.exit(f"gh {' '.join(args[:3])}: {result.stderr.decode('utf-8', 'replace').strip()}")
    return result.stdout.decode("utf-8") if result.returncode == 0 else None


def read_releases():
    source = RELEASES.read_text(encoding="utf-8")
    return json.loads(source[source.index('R"json(') + 7:source.index(')json"')])


def pack(folder, target):
    files = sorted(path for path in folder.rglob("*") if path.is_file())
    names = [path.relative_to(folder).as_posix() for path in files]
    if PROGRAM not in names or len(names) > MAX_FILES:
        sys.exit(f"This is not a build of RealGram: {names[:10]}")
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path, name in zip(files, names):
            archive.write(path, name)
    with zipfile.ZipFile(target) as archive:
        if archive.testzip() is not None:
            sys.exit("The archive is damaged")


def main():
    arguments = [argument for argument in sys.argv[1:] if argument != "--dry-run"]
    if len(arguments) != 1:
        sys.exit(__doc__)
    run_id = arguments[0]
    dry_run = "--dry-run" in sys.argv
    releases = read_releases()
    newest = max(releases, key=lambda release: release["number"])
    run = json.loads(gh("run", "view", run_id, "-R", BUILD_REPO, "--json", "conclusion,headSha"))
    if run["conclusion"] != "success":
        sys.exit(f"Run {run_id} did not succeed: {run['conclusion']}")

    # A tag of its own: v1.8 is the iPhone's.
    tag = f"windows-v{newest['version']}"
    name = f"RealGram-{newest['version']}-Windows.zip"
    with tempfile.TemporaryDirectory() as temporary:
        build = pathlib.Path(temporary) / "build"
        print("Downloading the build…")
        gh("run", "download", run_id, "-R", BUILD_REPO, "-n", "RealGram-Windows", "-D", str(build))
        archive = pathlib.Path(temporary) / name
        pack(build, archive)
        data = archive.read_bytes()
        package = {
            "number": newest["number"],
            "url": f"https://github.com/{UPDATES_REPO}/releases/download/{tag}/{name}",
            "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
        }
        if dry_run:
            print(json.dumps(package, indent=2))
            return
        notes = f"## {newest['title']}\n\n" + "\n".join(f"- **{item['title']}.** {item['text']}" for item in newest["items"])
        print(f"Publishing {tag} ({len(data) // 1024 // 1024} MB)…")
        if gh("release", "view", tag, "-R", UPDATES_REPO, check=False) is None:
            # Not the latest one: that is what people with an iPhone open.
            gh("release", "create", tag, str(archive), "-R", UPDATES_REPO, "--latest=false",
               "--title", f"RealGram {newest['version']} для Windows", "--notes", notes)
        else:
            gh("release", "upload", tag, str(archive), "-R", UPDATES_REPO, "--clobber")

    # Last: the program must not hear of a build that is not there yet.
    current = json.loads(gh("api", f"repos/{UPDATES_REPO}/contents/updates.json"))
    manifest = json.loads(base64.b64decode(current["content"]))
    manifest["windows"] = {"releases": releases, "package": package}
    content = json.dumps(manifest, ensure_ascii=False, indent=2).encode("utf-8")
    # The repository is public: GitHub's own address, not the account's.
    user = json.loads(gh("api", "user"))
    author = {"name": user["login"], "email": f"{user['id']}+{user['login']}@users.noreply.github.com"}
    body = {
        "message": f"RealGram {newest['version']} for Windows",
        "content": base64.b64encode(content).decode("ascii"),
        "sha": current["sha"],
        "author": author,
        "committer": author,
    }
    gh("api", "-X", "PUT", f"repos/{UPDATES_REPO}/contents/updates.json", "--input", "-",
       stdin=json.dumps(body).encode("utf-8"))
    print(f"RealGram {newest['version']} for Windows is published.")


if __name__ == "__main__":
    main()
