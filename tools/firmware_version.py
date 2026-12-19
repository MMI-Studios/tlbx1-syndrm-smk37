"""Public release identity shared by the SMK and simulator builds."""
import json
from pathlib import Path
import re

VERSION = json.loads((Path(__file__).resolve().parents[1] / 'package.json').read_text(encoding='utf8'))['version']
LABEL = 'SynDRM ' + VERSION
if not re.fullmatch(r'(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}', VERSION) or len(LABEL) >= 32:
    raise ValueError('Expected MAJOR.MINOR.PATCH fitting the 32-byte SMK version field')
VERSION_FLAG = '-DTLBX_VERSION="' + VERSION + '"'
