import importlib.util
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("check_doc_links", ROOT / "scripts/check-doc-links.py")
links = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(links)


class DocLinks(unittest.TestCase):
    def check(self, index):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "docs").mkdir()
            files = [root / "docs/README.md", root / "docs/ONE.md"]
            files[0].write_text(index, encoding="utf-8")
            files[1].write_text("[site](https://example.com) [part](README.md#top)", encoding="utf-8")
            return links.problems(root, files)

    def test_complete_index_passes(self):
        self.assertEqual(self.check("[one](ONE.md)"), [])

    def test_missing_file_and_unlisted_document_are_found(self):
        self.assertEqual(self.check("[two](TWO.md)"), ["docs/README.md: missing TWO.md", "docs/README.md: does not list ONE.md"])

    def test_repository_documents(self):
        self.assertEqual(links.problems(), [])


if __name__ == "__main__":
    unittest.main()
