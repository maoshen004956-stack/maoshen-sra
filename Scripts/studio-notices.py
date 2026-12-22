#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Collect notices from the pinned sfizz source tree and CPM dependency cache."""
from pathlib import Path
import sys
sfizz,cache,out=map(Path,sys.argv[1:])
parts=[]
for lib in [sfizz,*sorted((sfizz/'external').glob('*')),*sorted(cache.glob('*/*'))]:
    if not lib.is_dir():continue
    for f in sorted(lib.iterdir()):
        if f.is_file() and f.stem.lower() in ('license','copying','authors','notice'):
            name=lib.parent.name if lib.parent.parent==cache else lib.name
            parts.append(name+' / '+f.name+'\n'+f.read_text(errors='replace'))
(out/'Credits'/'sfizz-licenses.txt').write_text('\n\n'.join(parts))
