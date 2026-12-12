import unittest
from scripts.release_version import resolve


class ReleaseVersionTests(unittest.TestCase):
    def version(self, tags=None, requested="", latest="v1.1.7", ref="refs/heads/main"):
        return resolve(ref, requested, "head", tags or {}, latest)

    def test_next_patch_and_reset(self):
        self.assertEqual(self.version(), "1.1.8-rc.1")
        self.assertEqual(self.version({"v1.1.8-rc.9": "old"}, latest="v1.1.8"), "1.1.9-rc.1")

    def test_numeric_increment_and_retry(self):
        tags = {"v1.1.8-rc.9": "a", "v1.1.8-rc.10": "b"}
        self.assertEqual(self.version(tags), "1.1.8-rc.11")
        tags["v1.1.8-rc.11"] = "head"
        self.assertEqual(self.version(tags), "1.1.8-rc.11")

    def test_explicit_releases(self):
        self.assertEqual(self.version(requested="v1.1.8"), "1.1.8")
        self.assertEqual(self.version(ref="refs/tags/v1.1.8"), "1.1.8")
        self.assertEqual(self.version(ref="refs/tags/v1.1.8-rc.2"), "1.1.8-rc.2")

    def test_reject_conflicts(self):
        with self.assertRaises(ValueError):
            self.version({"v1.1.8": "other"}, requested="1.1.8")
        with self.assertRaises(ValueError):
            self.version(requested="1.1.8-rc.0")
        with self.assertRaises(ValueError):
            self.version(requested="1.1.9", ref="refs/tags/v1.1.8")


if __name__ == "__main__":
    unittest.main()
