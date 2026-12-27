"""Render a full-resolution SDR still with the local Liquid Light executable."""
from argparse import ArgumentParser
from pathlib import Path
import math
import subprocess

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]


def render(exe, preset, width, height, elapsed=0.0, deep=False):
    hz = 60 if deep else 200
    steps = round(elapsed * hz) + 1
    index = str(preset - 1)
    args = [str(exe.resolve(strict=True)), '/frames', str(width), str(height),
            index, index, str(steps), '-', '1.8', str(hz),
            'deep' if deep else 'standard', 'last']
    data = subprocess.check_output(args)
    if len(data) != width * height * 4:
        raise RuntimeError('Unexpected byte count. Check the saver version and requested size.')
    return Image.frombytes('RGB', (width, height), data, 'raw', 'BGRX')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('preset', type=int, help='preset number, 1 through 90')
    parser.add_argument('output', type=Path, help='output PNG file')
    parser.add_argument('--size', default='3840x2160', help='pixel dimensions, e.g. 3440x1440')
    parser.add_argument('--seconds', type=float, default=0,
                        help='elapsed time from a fresh start, rounded to a simulation step')
    parser.add_argument('--deep', action='store_true', help='use the 60 fps Deep profile')
    parser.add_argument('--saver', type=Path, default=ROOT / 'LiquidLight.scr')
    args = parser.parse_args()
    try:
        w, h = map(int, args.size.lower().split('x'))
    except ValueError:
        parser.error('Use WIDTHxHEIGHT, e.g. 7680x4320.')
    if not 1 <= min(w, h) <= max(w, h) <= 16384:
        parser.error('Each dimension must be from 1 to 16384.')
    if not 1 <= args.preset <= 90:
        parser.error('Choose a preset from 1 to 90.')
    if not math.isfinite(args.seconds) or args.seconds < 0:
        parser.error('Use a finite, nonnegative elapsed time.')
    if args.output.suffix.lower() != '.png' or args.output.exists():
        parser.error('Choose a new .png file.')
    if not args.saver.is_file():
        parser.error('Build LiquidLight.scr or point --saver at your downloaded copy.')
    image = render(args.saver, args.preset, w, h, args.seconds, args.deep)
    with args.output.open('xb') as output:
        image.save(output, format='PNG', compress_level=4)
    print(f'{args.output} · {w} × {h} · preset {args.preset:02}')


if __name__ == '__main__':
    main()
