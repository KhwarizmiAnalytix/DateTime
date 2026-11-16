"""Regression tests for setup argument handling and subprocess boundaries."""

import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[2]


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "Scripts" / (name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class SetupTests(unittest.TestCase):
    def test_cmake_preserves_paths_with_spaces_and_literal_definitions(self):
        module = load("setup")
        args = module.parser().parse_args(["config.build.test", "--build-dir=build with spaces", "-DVALUE=literal;$HOME"])
        commands = list(module.commands(args))
        self.assertIn(str(Path("build with spaces").resolve()), commands[0])
        self.assertIn("-DVALUE=literal;$HOME", commands[0])
        self.assertEqual(commands[1][0:2], ["cmake", "--build"])
        self.assertEqual(commands[2][0], "ctest")

    def test_invalid_action_is_rejected_before_any_command(self):
        module = load("setup")
        with self.assertRaises(ValueError):
            list(module.commands(module.parser().parse_args(["build.unknown"])))

    def test_bazel_startup_flags_precede_command(self):
        module = load("setup_bazel")
        args = module.parser().parse_args(["build.test", "--batch", "--output-root=output with spaces", "--linkage=shared", "--cxx-standard=17"])
        commands = list(module.commands(args))
        self.assertEqual(commands[0][1], "--batch")
        self.assertTrue(commands[0][2].startswith("--output_user_root="))
        self.assertEqual(commands[0][3], "build")
        self.assertIn("--define=build_shared_libs=true", commands[1])
        self.assertIn("--define=datetime_cxx_standard=17", commands[1])

    def test_bazel_install_requires_explicit_destination(self):
        module = load("setup_bazel")
        args = module.parser().parse_args(["install"])
        with self.assertRaises(ValueError):
            list(module.commands(args))


if __name__ == "__main__":
    unittest.main()
