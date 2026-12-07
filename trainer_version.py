"""Read the release version in a repository checkout or extracted source ZIP."""
import re
from pathlib import Path


def project_version(root: Path) -> str:
    version_file = root / "VERSION"
    if version_file.is_file():
        return version_file.read_text(encoding="utf-8").strip()
    readme = (root / "README.md").read_text(encoding="utf-8")
    match = re.search(r"^Version (\d+(?:\.\d+)+)\. ", readme, re.MULTILINE)
    if not match:
        raise ValueError("Release version missing from README.md")
    return match.group(1)
