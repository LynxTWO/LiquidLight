"""Read the same preset numbers, names and families as the Windows renderer."""
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'docs/images'
SAVER = ROOT / 'LiquidLight.scr'


def catalog():
    engine = (ROOT / 'src/engine.h').read_text('utf-8')
    groups = engine.split('families[] = {', 1)[1].split('};', 1)[0]
    families = re.findall(r'L"([^"]+)"', groups)
    text = (ROOT / 'src/presets.h').read_text('utf-8')
    rows = re.findall(r'^\{L"(\d+)\s+([^"]+)",L"[^"]+",(\d+),', text, re.M)
    if [int(r[0]) for r in rows] != list(range(1, 91)) or len(families) != 16:
        raise ValueError('Expected 90 numbered looks across 16 families.')
    return [(n, name, families[int(group)]) for n, name, group in rows]


def frames(exe, w, h, first, last, count, elapsed=0.0, rate=200):
    return subprocess.Popen([
        str(exe.resolve(strict=True)), '/frames', str(w), str(h),
        str(first - 1), str(last - 1), str(count), '-', str(1.8 + elapsed), str(rate)
    ], stdout=subprocess.PIPE, bufsize=1024 * 1024)
