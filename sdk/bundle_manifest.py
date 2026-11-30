#!/usr/bin/env python3
# ######################################################################
#
# BeeBEEP
#
# Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
#
# Copyright (C) 2010-2026 Marco Mastroddi
# SPDX-License-Identifier: GPL-3.0-only
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
# General Public License for more details. You should have received a
# copy of it along with this program (LICENSE); if not, see
# <https://www.gnu.org/licenses/>.
#
# Author: Marco Mastroddi <https://www.marcomastroddi.com>
#
# ######################################################################
#
# Writes the file list of a mini-app bundle into its manifest: every file of
# the folder except manifest.json and its signature, path -> SHA-256, under
# "bundle.files". The rest of the manifest (id, name, version, modes, the
# "bundle.entry") is the author's and is kept as it is. Sign the result with
#   sdk/sign_plugin.sh sign <folder>/manifest.json
# -- the signature covers the manifest, and the manifest every file.
#
# Usage:
#   sdk/bundle_manifest.py <folder>           rewrites <folder>/manifest.json
#   sdk/bundle_manifest.py --check <folder>   exits 1 when the manifest's list is not the folder's
#
# A file BeeBEEP would refuse to serve (a type outside its table, a name it
# keeps for itself) is reported and left out of the list: it never ships.
#
# Both forms also check what the manifest says of the bundle for a person,
# each field optional, before anything is signed: "icon" a PNG of exactly
# 256 x 256 and at most 24 KB, "screenshot" a WebP of 270 x 584 and at most
# 24 KB (both listed files), "description" and the screenshot's "caption"
# by language with "en", at most 120 characters each, "author" a name of at
# most 64 characters and an https "url", "homepage" https, "license" an SPDX
# expression, "released" a YYYY-MM-DD date. The images' headers are read,
# never decoded: no library beyond Python's own.

import datetime
import hashlib
import json
import os
import re
import struct
import sys

SERVED_EXTENSIONS = {'html', 'js', 'mjs', 'css', 'json', 'svg', 'png', 'jpg', 'jpeg', 'webp', 'woff2', 'txt'}
KEPT_NAMES = {'manifest.json', 'manifest.json.sig', 'beebeep.js'}
IMAGE_MAX_BYTES = 24 * 1024
ICON_SIZE = (256, 256)
SCREENSHOT_SIZE = (270, 584)
TEXT_MAX_CHARS = 120
AUTHOR_NAME_MAX_CHARS = 64
LICENSE_PATTERN = re.compile(r'^[A-Za-z0-9.+\-() ]{1,64}$')


def file_list(folder):
    files = {}
    for root, _dirs, names in os.walk(folder):
        for name in sorted(names):
            path = os.path.join(root, name)
            relative = os.path.relpath(path, folder).replace(os.sep, '/')
            if relative.lower() in KEPT_NAMES:  # case-blind, as BeeBEEP's reader and a Windows or macOS disk
                continue
            extension = name.rsplit('.', 1)[-1].lower() if '.' in name else ''
            if extension not in SERVED_EXTENSIONS:
                print('not shipped (type BeeBEEP does not serve): ' + relative, file=sys.stderr)
                continue
            with open(path, 'rb') as handle:
                files[relative] = hashlib.sha256(handle.read()).hexdigest()
    return dict(sorted(files.items()))


def png_size(data):
    """(width, height) of PNG bytes from their IHDR, or None when they are no PNG."""
    if len(data) < 24 or data[:8] != b'\x89PNG\r\n\x1a\n' or data[12:16] != b'IHDR':
        return None
    return struct.unpack('>II', data[16:24])


def webp_size(data):
    """(width, height) of WebP bytes from their first chunk (VP8, VP8L or VP8X), or None when they are no WebP."""
    if len(data) < 30 or data[:4] != b'RIFF' or data[8:12] != b'WEBP':
        return None
    chunk = data[12:16]
    if chunk == b'VP8 ' and data[23:26] == b'\x9d\x01\x2a':
        width, height = struct.unpack('<HH', data[26:30])
        return width & 0x3FFF, height & 0x3FFF
    if chunk == b'VP8L' and data[20] == 0x2F:
        bits = int.from_bytes(data[21:25], 'little')
        return (bits & 0x3FFF) + 1, ((bits >> 14) & 0x3FFF) + 1
    if chunk == b'VP8X':
        return int.from_bytes(data[24:27], 'little') + 1, int.from_bytes(data[27:30], 'little') + 1
    return None


def texts_problems(value, what):
    if not isinstance(value, dict) or 'en' not in value:
        return ['%s must be an object of languages with "en"' % what]
    return ['%s in "%s" is not a text of at most %d characters' % (what, language, TEXT_MAX_CHARS)
            for language, text in sorted(value.items())
            if not isinstance(text, str) or not text.strip() or len(text) > TEXT_MAX_CHARS]


def image_problems(folder, files, path, what, kind, size):
    if not isinstance(path, str) or path not in files:
        return ['%s must be a file of the bundle' % what]
    with open(os.path.join(folder, path), 'rb') as handle:
        data = handle.read()
    measured = png_size(data) if kind == 'png' else webp_size(data)
    problems = []
    if measured is None:
        problems.append('%s %s is not a %s' % (what, path, kind.upper() if kind == 'png' else 'WebP'))
    elif tuple(measured) != size:
        problems.append('%s %s is %d x %d, not %d x %d' % (what, path, measured[0], measured[1], size[0], size[1]))
    if len(data) > IMAGE_MAX_BYTES:
        problems.append('%s %s is %d bytes, over %d' % (what, path, len(data), IMAGE_MAX_BYTES))
    return problems


def face_problems(folder, manifest, files):
    """What is wrong with the fields a person reads (icon, screenshot, description, author, homepage, license, released); empty when nothing is."""
    problems = []
    if 'icon' in manifest:
        problems += image_problems(folder, files, manifest['icon'], '"icon"', 'png', ICON_SIZE)
    if 'screenshot' in manifest:
        shot = manifest['screenshot']
        if not isinstance(shot, dict):
            problems.append('"screenshot" must be an object { "file", "caption" }')
        else:
            problems += image_problems(folder, files, shot.get('file'), '"screenshot.file"', 'webp', SCREENSHOT_SIZE)
            problems += texts_problems(shot.get('caption'), '"screenshot.caption"')
    if 'description' in manifest:
        problems += texts_problems(manifest['description'], '"description"')
    if 'author' in manifest:
        author = manifest['author']
        name = author.get('name') if isinstance(author, dict) else None
        if not isinstance(name, str) or not name.strip() or len(name) > AUTHOR_NAME_MAX_CHARS:
            problems.append('"author.name" must be a text of at most %d characters' % AUTHOR_NAME_MAX_CHARS)
        if isinstance(author, dict) and 'url' in author and not is_https(author['url']):
            problems.append('"author.url" must be an https address')
    if 'homepage' in manifest and not is_https(manifest['homepage']):
        problems.append('"homepage" must be an https address')
    if 'license' in manifest and not (isinstance(manifest['license'], str) and LICENSE_PATTERN.match(manifest['license'])):
        problems.append('"license" must be an SPDX expression (GPL-3.0-only)')
    if 'released' in manifest and not is_date(manifest['released']):
        problems.append('"released" must be a date, YYYY-MM-DD')
    return problems


def is_https(value):
    return isinstance(value, str) and re.match(r'^https://[^\s/]+(/\S*)?$', value) is not None and len(value) <= 512


def is_date(value):
    if not isinstance(value, str) or not re.match(r'^\d{4}-\d{2}-\d{2}$', value):
        return False
    try:
        datetime.date.fromisoformat(value)
        return True
    except ValueError:
        return False


def main(argv):
    check = '--check' in argv
    arguments = [a for a in argv[1:] if a != '--check']
    if len(arguments) != 1:
        print(__doc__ if __doc__ else 'usage: bundle_manifest.py [--check] <folder>', file=sys.stderr)
        return 2
    folder = arguments[0]
    manifest_path = os.path.join(folder, 'manifest.json')
    with open(manifest_path, encoding='utf-8') as handle:
        manifest = json.load(handle)
    bundle = manifest.setdefault('bundle', {})
    files = file_list(folder)
    problems = face_problems(folder, manifest, files)
    for problem in problems:
        print(manifest_path + ': ' + problem, file=sys.stderr)
    if problems:
        return 1
    if check:
        if bundle.get('files') == files:
            return 0
        print(manifest_path + ': "bundle.files" is not the folder\'s: run sdk/bundle_manifest.py ' + folder, file=sys.stderr)
        return 1
    bundle['files'] = files
    with open(manifest_path, 'w', encoding='utf-8', newline='\n') as handle:
        json.dump(manifest, handle, indent=2, ensure_ascii=False)
        handle.write('\n')
    print('%s: %d file(s)' % (manifest_path, len(files)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
