import os

import lit.formats

config.name = "bounds-elision"
config.test_format = lit.formats.ShTest(execute_external=True)
config.test_source_root = os.path.dirname(__file__)
config.test_exec_root = os.path.abspath("build/lit")
config.suffixes = [".ll"]
config.substitutions = [
    ("%opt", "opt-18"),
    ("%check", "FileCheck-18"),
    ("%plugin", os.path.abspath("build/BoundsElision.so")),
]
