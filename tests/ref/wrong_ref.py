"""A deliberately wrong reference decoder.

It exists so that ref_compare_detects_difference can prove that compare.sh
reports a mismatch. It ignores its arguments and prints a wrong report.
"""

import sys

print("# messages by type")
print("total 0")
sys.exit(0)
