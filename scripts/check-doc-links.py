"""Check the documents: every relative link leads to a file and docs/README.md lists every current document."""
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
LINK = re.compile(r"\]\(<?([^)#>\s]+)[^)]*\)")


def problems(root=ROOT, files=None):
    if files is None:
        listed = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "*.md"], cwd=root, capture_output=True, text=True, check=True)
        files = [root / name for name in listed.stdout.splitlines()]
    files = [path for path in files if path.is_file()]
    found = []
    for path in files:
        for target in LINK.findall(path.read_text(encoding="utf-8")):
            if "://" not in target and not target.startswith("mailto:") and not (path.parent / target).exists():
                found.append(f"{path.relative_to(root).as_posix()}: missing {target}")
    index = root / "docs/README.md"
    linked = {(index.parent / target).resolve() for target in LINK.findall(index.read_text(encoding="utf-8")) if "://" not in target}
    for path in files:
        if path.parent == index.parent and path != index and path.resolve() not in linked:
            found.append(f"docs/README.md: does not list {path.name}")
    return found


if __name__ == "__main__":
    found = problems()
    print("\n".join(found) or "PASS document links and index")
    sys.exit(bool(found))
