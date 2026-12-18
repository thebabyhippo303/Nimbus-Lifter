#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Contact sheets for host PAM and oracle PNG shots (Nimbus 2.2, taught by UN5).

Why: UN5 used separate host/oracle sheet scripts; put selection, labels, scale
and the existing oracle crop in one tool without game or machine paths.
Does: read P7 RGB/RGB_ALPHA PAM or PNG, optionally trim PNG window/black borders,
natural-sort inputs, every-Nth then last-N, label/scale tiles and write new PNG.
Usage: python3 -I shotsheet.py --output SHEET.png [--columns 6] [--scale .5]
       [--label name|stem|index|none] [--every N] [--last N] INPUT...
Inputs may be files, nonrecursive folders or quoted globs. Pillow is the only
extra dependency, already used by the two source scripts. See shotsheet.md.
"""
import argparse
import glob
import math
from pathlib import Path
import re
import sys

from PIL import Image, ImageDraw


PNG_BOX = (0, 22, 1050, 640)  # codex-src/osheet.py; override for another window layout
BACKGROUND = (32, 32, 32)
LABEL_HEIGHT = 14


def natural_key(path):
    return tuple((0, int(part)) if part.isdigit() else (1, part.casefold())
                 for part in re.split(r'(\d+)', str(path)))


def select_inputs(inputs, every=1, last=None):
    if type(every) is not int or every < 1 or (last is not None and (type(last) is not int or last < 1)):
        raise ValueError('every and last must be positive integers')
    files = set()
    for value in inputs:
        path = Path(value).expanduser()
        matches = [path] if path.exists() else [Path(p) for p in glob.glob(str(path))]
        if not matches:
            raise ValueError('input path or glob has no matches: ' + str(path))
        for match in matches:
            candidates = list(match.iterdir()) if match.is_dir() else [match]
            added = 0
            for candidate in candidates:
                if candidate.is_file() and candidate.suffix.lower() in ('.pam', '.png'):
                    files.add(candidate.resolve())
                    added += 1
                elif not match.is_dir():
                    raise ValueError('input must be a PAM/PNG file or shot folder: ' + str(candidate))
            if match.is_dir() and not added:
                raise ValueError('shot folder contains no PAM/PNG files: ' + str(match))
    selected = sorted(files, key=lambda path: (natural_key(path), str(path)))[::every]
    if last is not None:
        selected = selected[-last:]
    if not selected:
        raise ValueError('no PAM/PNG files selected')
    return selected


def read_pam(path):
    """One 8-bit P7 RGB/RGB_ALPHA image, with a line-parsed header (not a byte search)."""
    with Path(path).open('rb') as source:
        if source.readline() not in (b'P7\n', b'P7\r\n'):
            raise ValueError('PAM must begin with P7')
        header = {}
        while True:
            raw = source.readline(65537)
            if not raw or len(raw) > 65536:
                raise ValueError('missing ENDHDR or oversized PAM header line')
            line = raw.split(b'#', 1)[0].strip()
            if line == b'ENDHDR':
                break
            if not line:
                continue
            fields = line.decode('ascii').split(None, 1)
            if len(fields) != 2 or fields[0] not in ('WIDTH', 'HEIGHT', 'DEPTH', 'MAXVAL', 'TUPLTYPE'):
                raise ValueError('unsupported or malformed PAM header field')
            key, value = fields
            if key in header:
                raise ValueError('duplicate PAM header field: ' + key)
            header[key] = value
        if not {'WIDTH', 'HEIGHT', 'DEPTH', 'MAXVAL'} <= header.keys():
            raise ValueError('PAM needs WIDTH, HEIGHT, DEPTH and MAXVAL')
        width, height, depth, maximum = (int(header[key]) for key in ('WIDTH', 'HEIGHT', 'DEPTH', 'MAXVAL'))
        if width < 1 or height < 1 or depth not in (3, 4) or maximum != 255:
            raise ValueError('PAM supports positive dimensions, DEPTH 3/4 and MAXVAL 255 only')
        tuple_type = 'RGB' if depth == 3 else 'RGB_ALPHA'
        if header.get('TUPLTYPE', tuple_type) != tuple_type:
            raise ValueError('PAM TUPLTYPE must match RGB / RGB_ALPHA depth')
        expected = width * height * depth
        payload = source.read(expected + 1)
        if len(payload) != expected:
            raise ValueError('PAM payload length does not match dimensions/depth')
    return Image.frombytes('RGB' if depth == 3 else 'RGBA', (width, height), payload)


def nonblack_bbox(image):
    if image.mode == 'RGBA':
        black = Image.new('RGBA', image.size, (0, 0, 0, 255))
        visible = Image.alpha_composite(black, image).convert('RGB')
    else:
        visible = image.convert('RGB')
    return visible.getbbox()


def read_image(path, png_crop='oracle', png_box=PNG_BOX):
    path = Path(path)
    if path.suffix.lower() == '.pam':
        return read_pam(path)
    if path.suffix.lower() != '.png':
        raise ValueError('only PAM and PNG inputs are supported')
    with Image.open(path) as original:
        if original.format != 'PNG':
            raise ValueError('PNG input does not contain a PNG image')
        alpha = 'A' in original.getbands() or 'transparency' in original.info
        image = original.convert('RGBA' if alpha else 'RGB')
    if png_crop not in ('oracle', 'nonblack', 'none'):
        raise ValueError('unknown PNG crop mode')
    if png_crop == 'oracle':
        left, top, right, bottom = png_box
        if left < 0 or top < 0 or right <= left or bottom <= top:
            raise ValueError('PNG box needs nonnegative left/top and increasing right/bottom')
        clipped = (left, top, min(right, image.width), min(bottom, image.height))
        if clipped[0] >= clipped[2] or clipped[1] >= clipped[3]:
            raise ValueError('PNG window box does not intersect image; change --png-box or --png-crop')
        image = image.crop(clipped)
    if png_crop != 'none':
        box = nonblack_bbox(image)
        if box is not None:
            image = image.crop(box)
    return image


def label_for(path, index, mode):
    if mode == 'name':
        return Path(path).name
    if mode == 'stem':
        return Path(path).stem
    if mode == 'index':
        return str(index + 1)
    if mode == 'none':
        return ''
    raise ValueError('unknown label mode')


def make_sheet(paths, columns=6, scale=1.0, label='name', png_crop='oracle', png_box=PNG_BOX):
    if type(columns) is not int or columns < 1 or not math.isfinite(scale) or scale <= 0:
        raise ValueError('columns must be positive; scale must be positive and finite')
    if not paths:
        raise ValueError('cannot make an empty sheet')
    label_for(paths[0], 0, label)
    images = []
    for path in paths:
        image = read_image(path, png_crop, png_box)
        size = (max(1, int(image.width * scale)), max(1, int(image.height * scale)))
        if image.size != size:
            resampling = getattr(Image, 'Resampling', Image).LANCZOS
            image = image.resize(size, resampling)
        images.append(image)
    width = max(image.width for image in images)
    height = max(image.height for image in images)
    label_height = 0 if label == 'none' else LABEL_HEIGHT
    cell_height = height + label_height
    sheet = Image.new('RGB', (columns * width, ((len(images) + columns - 1) // columns) * cell_height), BACKGROUND)
    for index, (path, image) in enumerate(zip(paths, images)):
        x, y = index % columns * width, index // columns * cell_height
        if label_height:
            strip = Image.new('RGB', (width, label_height), BACKGROUND)
            ImageDraw.Draw(strip).text((2, 1), label_for(path, index, label), fill=(255, 255, 0))
            sheet.paste(strip, (x, y))
        sheet.paste(image, (x, y + label_height), image.getchannel('A') if image.mode == 'RGBA' else None)
    return sheet


def write_sheet(sheet, output):
    output = Path(output)
    if output.suffix.lower() != '.png':
        raise ValueError('output must have a .png extension')
    # Exclusive creation protects inputs and earlier sheets, including symlinks.
    with output.open('xb') as stream:
        sheet.save(stream, format='PNG')


def positive(value):
    number = int(value)
    if number < 1:
        raise argparse.ArgumentTypeError('must be a positive integer')
    return number


def positive_scale(value):
    number = float(value)
    if not math.isfinite(number) or number <= 0:
        raise argparse.ArgumentTypeError('must be positive and finite')
    return number


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('inputs', nargs='+', metavar='INPUT', help='PAM/PNG file, folder or quoted glob; natural order')
    parser.add_argument('--output', required=True, help='new output PNG; existing paths are refused')
    parser.add_argument('--columns', type=positive, default=6)
    parser.add_argument('--scale', type=positive_scale, default=1.0)
    parser.add_argument('--label', choices=('name', 'stem', 'index', 'none'), default='name')
    parser.add_argument('--every', type=positive, default=1, help='take the first, then every Nth shot')
    parser.add_argument('--last', type=positive, help='keep the last N after thinning with --every')
    parser.add_argument('--png-crop', choices=('oracle', 'nonblack', 'none'), default='oracle')
    parser.add_argument('--png-box', type=int, nargs=4, default=PNG_BOX, metavar=('LEFT', 'TOP', 'RIGHT', 'BOTTOM'),
                        help='oracle-mode window box before non-black trim (default 0 22 1050 640)')
    parser.add_argument('--dry-run', action='store_true', help='print selection/options without reading pixels or writing')
    args = parser.parse_args(argv)
    try:
        output = Path(args.output).expanduser().absolute()
        if output.exists() or output.is_symlink():
            raise ValueError('output exists; choose a new path')
        if output.suffix.lower() != '.png':
            raise ValueError('output must have a .png extension')
        if not output.parent.is_dir():
            raise ValueError('output parent does not exist')
        if args.png_box[0] < 0 or args.png_box[1] < 0 or args.png_box[2] <= args.png_box[0] or args.png_box[3] <= args.png_box[1]:
            raise ValueError('invalid --png-box; need nonnegative left/top and increasing right/bottom')
        paths = select_inputs(args.inputs, args.every, args.last)
        if args.dry_run:
            print(f'DRY RUN: {len(paths)} shots; no pixels read or files written.')
            for path in paths:
                print(path)
            print(f'columns={args.columns} scale={args.scale:g} label={args.label} png_crop={args.png_crop} png_box={tuple(args.png_box)}')
            print('output=' + str(output))
            return 0
        sheet = make_sheet(paths, args.columns, args.scale, args.label, args.png_crop, args.png_box)
        write_sheet(sheet, output)
        print(f'Saved {output}: {len(paths)} shots, {sheet.width}x{sheet.height}')
        return 0
    except (OSError, ValueError, OverflowError) as exc:
        print('shotsheet.py: stopped: ' + str(exc), file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
