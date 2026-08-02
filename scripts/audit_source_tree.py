#!/usr/bin/env python3
"""Reject local state, generated binaries, secrets, and personal paths.

Forbidden runtime files are checked by path only and are never opened. This is
important when the audit runs in a developer workspace that contains a real
settings.ini beside the source tree.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path, PurePosixPath


FORBIDDEN_BASENAMES = {
    ".ds_store",
    "accessibility-authorization-history",
    "credential.dpapi",
    "install-mode.txt",
    "last-status.txt",
    "password.txt",
    "plaintext-risk-acknowledged",
    "settings.ini",
}
FORBIDDEN_DIRECTORY_NAMES = {
    ".idea",
    ".vs",
    "build",
    "cmake-build-debug",
    "cmake-build-release",
    "deriveddata",
    "node_modules",
}
FORBIDDEN_SUFFIXES = {
    ".app",
    ".cer",
    ".crt",
    ".dll",
    ".dmg",
    ".dylib",
    ".exe",
    ".ilk",
    ".key",
    ".lib",
    ".mobileprovision",
    ".msi",
    ".obj",
    ".p12",
    ".pdb",
    ".pfx",
    ".pkg",
}
TEXT_SUFFIXES = {
    "",
    ".c",
    ".cc",
    ".cmake",
    ".cpp",
    ".h",
    ".hpp",
    ".in",
    ".ini",
    ".iss",
    ".json",
    ".md",
    ".mm",
    ".plist",
    ".props",
    ".ps1",
    ".py",
    ".rc",
    ".resw",
    ".sh",
    ".sln",
    ".swift",
    ".txt",
    ".vcxproj",
    ".xaml",
    ".xcconfig",
    ".xcstrings",
    ".xml",
    ".yaml",
    ".yml",
}
SECRET_PATTERNS = (
    re.compile(r"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----"),
    re.compile(r"\bgithub_pat_[A-Za-z0-9_]{20,}\b"),
    re.compile(r"\bghp_[A-Za-z0-9]{20,}\b"),
    re.compile(r"\bAKIA[0-9A-Z]{16}\b"),
)
PERSONAL_PATH_PATTERNS = (
    re.compile("/" + r"Users/(?!runner(?:/|$)|Shared(?:/|$)|[^/]*<)[^/$\s`\"']+/"),
    re.compile(r"[A-Za-z]:\\" + r"Users\\(?!runneradmin\\|Public\\|<)[^\\\s`\"']+\\"),
)


def tracked_paths(root: Path) -> list[Path]:
    try:
        output = subprocess.check_output(
            ["git", "ls-files", "-z"], cwd=root, stderr=subprocess.PIPE
        )
    except (OSError, subprocess.CalledProcessError) as error:
        raise ValueError("--tracked requires a Git worktree") from error
    return [root / os.fsdecode(value) for value in output.split(b"\0") if value]


def workspace_paths(root: Path) -> list[Path]:
    paths: list[Path] = []
    for directory, names, files in os.walk(root):
        relative_directory = Path(directory).relative_to(root)
        names[:] = [
            name
            for name in names
            if name != ".git"
            and name.lower() not in FORBIDDEN_DIRECTORY_NAMES
            and not (
                len(relative_directory.parts) >= 2
                and relative_directory.parts[0] == ".scratch"
                and name == "evidence"
            )
        ]
        paths.extend(Path(directory) / name for name in files)
    return paths


def path_problem(relative: PurePosixPath) -> str | None:
    lowered_parts = tuple(part.lower() for part in relative.parts)
    if any(part in FORBIDDEN_DIRECTORY_NAMES for part in lowered_parts):
        return "IDE or build-cache path"
    if (
        ".scratch" in lowered_parts
        and "evidence" in lowered_parts[lowered_parts.index(".scratch") + 1 :]
    ):
        return "personal scratch evidence"
    if relative.name.lower() in FORBIDDEN_BASENAMES:
        return "runtime data"
    if relative.suffix.lower() in FORBIDDEN_SUFFIXES:
        return "generated binary or signing material"
    return None


def content_problems(path: Path) -> list[str]:
    if path.suffix.lower() not in TEXT_SUFFIXES or path.stat().st_size > 2 * 1024 * 1024:
        return []
    try:
        text = path.read_text(encoding="utf-8")
    except (OSError, UnicodeDecodeError):
        return []
    problems: list[str] = []
    if any(pattern.search(text) for pattern in SECRET_PATTERNS):
        problems.append("secret-like material")
    if any(pattern.search(text) for pattern in PERSONAL_PATH_PATTERNS):
        problems.append("personal absolute path")
    return problems


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument(
        "--tracked",
        action="store_true",
        help="audit exactly the paths returned by git ls-files",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    root = args.root.resolve()
    try:
        paths = tracked_paths(root) if args.tracked else workspace_paths(root)
    except ValueError as error:
        print(f"source audit error: {error}", file=sys.stderr)
        return 2

    failures: list[str] = []
    for path in paths:
        try:
            relative = PurePosixPath(path.relative_to(root).as_posix())
        except ValueError:
            failures.append(f"path outside repository: {path}")
            continue
        problem = path_problem(relative)
        if problem is not None:
            failures.append(f"{relative}: {problem}")
            continue
        if not path.is_file():
            continue
        for content_problem in content_problems(path):
            failures.append(f"{relative}: {content_problem}")

    if failures:
        for failure in sorted(set(failures)):
            print(f"source audit error: {failure}", file=sys.stderr)
        return 2
    print(f"source tree audit passed ({len(paths)} paths)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
