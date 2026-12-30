#!/usr/bin/env python3
"""Run the same source and byte-identity audit for both viewer editions."""
from pathlib import Path
import subprocess
import sys
ROOT = Path(__file__).resolve().parents[1]
for edition in ('dos', 'nt'):
    subprocess.run([sys.executable, '-I', str(ROOT / edition / 'tools/audit.py'), *sys.argv[1:]], check=True)
