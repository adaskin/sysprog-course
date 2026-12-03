"""word_count.py: an IN-PROCESS plugin. agent.py imports this file and calls setup().

Fast (a plain function call), but it runs inside the harness with all of the
harness's rights: a buggy or evil plugin can crash or take over the harness.
"""
import pathlib


def setup(register):
    def word_count(path):
        text = pathlib.Path("workspace", path).read_text()   # (no workspace check: a bug!)
        return "%d lines, %d words, %d bytes" % (len(text.splitlines()), len(text.split()), len(text))

    register("word_count", "Count lines, words and bytes of a file in the project.",
             {"path": {"type": "string"}}, ["path"], word_count)
