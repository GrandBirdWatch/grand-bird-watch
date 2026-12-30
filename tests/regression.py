"""Run the complete Windows build/CI suite. Missing coverage must be visible."""
from pathlib import Path
import sys
import unittest


class RegressionResult(unittest.TextTestResult):
    def addSkip(self, test, reason):
        # A source ZIP has no Git index. All asset and runtime tests still apply.
        if test.id() == "test_source.Source.test_tracked_tree" and reason == "Unpacked archive":
            return super().addSkip(test, reason)
        error = AssertionError("Incomplete GBW regression run. " + reason)
        self.addFailure(test, (AssertionError, error, None))


def main():
    tests = Path(__file__).resolve().parent
    sys.path.insert(0, str(tests.parent))  # import the local installer from any working directory
    suite = unittest.defaultTestLoader.discover(str(tests))
    result = unittest.TextTestRunner(verbosity=2, resultclass=RegressionResult).run(suite)
    return 0 if result.testsRun and result.wasSuccessful() else 1


if __name__ == "__main__":
    sys.exit(main())
