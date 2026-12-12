import unittest
from scripts.release_version import resolve


class ReleaseVersionTests(unittest.TestCase):
    def version(self, tags=None, requested="", latest="v1.1.7", ref="refs/heads/main"):
        return resolve(ref, requested, "head", tags or {}, latest)

    def test_next_patch(self):
        self.assertEqual(self.version(), "1.1.8")
        self.assertEqual(self.version(latest="v1.1.8"), "1.1.9")
        self.assertEqual(self.version({"v1.1.10-rc.1": "old"}, latest="v1.1.9"), "1.1.10")

    def test_retry(self):
        self.assertEqual(self.version({"v1.1.8": "head"}, latest="v1.1.8"), "1.1.8")
        with self.assertRaises(ValueError):
            self.version({"v1.1.7": "head"}, latest="v1.1.8")

    def test_explicit_stable(self):
        self.assertEqual(self.version(requested="v1.2.0"), "1.2.0")
        self.assertEqual(self.version(ref="refs/tags/v1.1.8"), "1.1.8")

    def test_reject_prereleases(self):
        with self.assertRaises(ValueError):
            self.version(requested="1.1.8-rc.1")
        with self.assertRaises(ValueError):
            self.version(ref="refs/tags/v1.1.8-rc.1")

    def test_reject_conflicts(self):
        with self.assertRaises(ValueError):
            self.version({"v1.1.8": "other"})
        with self.assertRaises(ValueError):
            self.version(requested="1.1.9", ref="refs/tags/v1.1.8")


if __name__ == "__main__":
    unittest.main()
