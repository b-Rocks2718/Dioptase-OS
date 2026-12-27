"""The hill of home.py on the morning after: the same stones under another sky."""

from pathlib import Path
import runpy


def build(r):
    """Hand over to the night's builder."""
    runpy.run_path(str(Path(__file__).with_name("home.py")))["build"](r, dawn=True)
