"""Encode a silent 60 fps, 90-chapter walkthrough from the renderer."""
from argparse import ArgumentParser
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

from catalog import SAVER, catalog, frames

# Begin these shots a little before their coatings open. Other presets
# advance from a fresh start, including all continuously integrated volumes.
START = {32: 5.95, 33: 7.25, 34: 1.25, 35: 4.95,
         37: 2.10, 38: 1.25, 39: 2.05, 41: 5.20}
WIDTH, HEIGHT, FPS, SECONDS = 1720, 720, 60, 3


def encode(exe, target, encoder):
    if target.exists():
        raise FileExistsError(target)
    rows = catalog()
    count = FPS * SECONDS
    with TemporaryDirectory() as tmp:
        chapters = Path(tmp) / 'chapters.txt'
        meta = [';FFMETADATA1']
        for i, (n, name, _) in enumerate(rows):
            meta.extend(['[CHAPTER]', 'TIMEBASE=1/1000', f'START={3000*i}',
                         f'END={3000*(i+1)}', f'title={n}   {name}'])
        chapters.write_text('\n'.join(meta) + '\n', encoding='utf-8')
        opts = (['-preset', 'p5', '-rc', 'vbr', '-cq', '17', '-b:v', '0']
                if encoder == 'h264_nvenc' else ['-preset', 'medium', '-crf', '17'])
        args = ['ffmpeg', '-nostdin', '-v', 'error', '-n', '-f', 'rawvideo',
                '-pixel_format', 'bgra', '-video_size', f'{WIDTH}x{HEIGHT}',
                '-framerate', str(FPS), '-i', 'pipe:0', '-i', str(chapters),
                '-map', '0:v:0', '-an', '-map_chapters', '1', '-vf',
                'scale=in_range=full:out_range=tv:out_color_matrix=bt709,format=yuv420p',
                '-color_primaries', 'bt709', '-color_trc', 'bt709', '-colorspace', 'bt709',
                '-c:v', encoder, *opts, '-g', str(count), '-movflags', '+faststart', str(target)]
        with subprocess.Popen(args, stdin=subprocess.PIPE) as mux:
            first = 1
            while first <= len(rows):
                last = first
                while first not in START and last < len(rows) and last + 1 not in START:
                    last += 1
                print(f'Rendering {first:02} to {last:02}', flush=True)
                with frames(exe, WIDTH, HEIGHT, first, last, count, START.get(first, 0), FPS) as source:
                    shutil.copyfileobj(source.stdout, mux.stdin, length=1024 * 1024)
                    if source.wait():
                        raise RuntimeError(f'Failed to render group beginning at {first}')
                first = last + 1
            mux.stdin.close()
            if mux.wait():
                raise RuntimeError('FFmpeg failed to encode the tour')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('movie', type=Path)
    parser.add_argument('--saver', type=Path, default=SAVER)
    parser.add_argument('--encoder', choices=['libx264', 'h264_nvenc'], default='libx264')
    options = parser.parse_args()
    encode(options.saver, options.movie, options.encoder)
