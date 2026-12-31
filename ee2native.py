#!/usr/bin/env python3
"""Starts EE2Native. Run without arguments to open the app."""
import sys

if sys.version_info < (3, 9):
    sys.exit("EE2Native needs Python 3.9 or newer; this is " + sys.version.split()[0] + ".")

from ee2native.cli import main  # noqa: E402

sys.exit(main())
