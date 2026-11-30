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
# Packs a mini-app bundle folder into a `<id>-<version>.beebundle` file, and unpacks one: BeeBEEP's own framed format (never a zip),
# the one BeeBEEP reads when a game is installed from a file or received from a contact.
#
#   "BEEBUNDLE" (9 raw bytes), a byte of format (2), then in QDataStream's big-endian form: a byte array of manifest.json exactly as
#   it was signed, one of manifest.json.sig (empty when unsigned), a uint32 of how many files, for each file a byte array of its
#   UTF-8 path and a uint32 of its size, then one byte array of every file's bytes one after the other, compressed together as
#   Qt's qCompress() makes it (4 bytes big-endian of the size, then zlib): files that share their text compress across each other.
#   Format 1 (each file compressed alone, before 6.0.0) is not read. The list's sizes are added up, and the stream's own size
#   checked against them, before anything is uncompressed.
#
# Usage:
#   sdk/bundle_archive.py pack <folder> <out.beebundle>   the folder's manifest, signature and listed files
#   sdk/bundle_archive.py unpack <file.beebundle> <folder> the files, every path checked as BeeBEEP checks it
#   sdk/bundle_archive.py list <file.beebundle>            what is inside
#   sdk/bundle_archive.py info <file.beebundle> [--json] [--icon <out.png>]
#                                                         what a download page shows: id, names and descriptions by language,
#                                                         version, author, homepage, license, release date, sdk, the file's
#                                                         size and SHA-256, whether it carries a signature (verified by
#                                                         BeeBEEP, not here); --icon writes the icon out once its SHA-256
#                                                         is the one the manifest lists
#   sdk/bundle_archive.py catalogue <folder> [--icons] [--screenshots] [--serial N]
#                                                         every .beebundle of the folder, its info as above with its file's name,
#                                                         in <folder>/catalogue.json sorted by id (what a download site lists);
#                                                         --icons writes each icon beside it as <id>.png, --screenshots each
#                                                         screenshot as <id>.webp, both with their size and SHA-256 in the
#                                                         entry; --serial writes the catalogue's serial number (signed by
#                                                         scripts/game_bundles.py update with sdk/sign_plugin.sh)
#
# The archive is not signed: the manifest in it is (sdk/sign_plugin.sh), and it lists every file's SHA-256.

import hashlib
import json
import os
import struct
import sys
import zlib

MAGIC = b'BEEBUNDLE'
FORMAT = 2
MAX_FILES = 1024
MAX_BYTES = 16 * 1024 * 1024  # BeeBEEP's [Plugins] bundleMaxBytes by default: every file together, uncompressed
CATALOGUE_KIND = 'net.beebeep.catalogue'  # so the signed catalogue can never be taken for a manifest, nor a manifest for it


def write_bytes(out, data):
    out.append(struct.pack('>I', len(data)))
    out.append(data)


def read_bytes(data, offset):
    (size,) = struct.unpack_from('>I', data, offset)
    offset += 4
    if size == 0xFFFFFFFF:  # Qt's null array
        return b'', offset
    if offset + size > len(data):
        raise ValueError('the file is cut short')
    return data[offset:offset + size], offset + size


def pack(folder, out_path):
    with open(os.path.join(folder, 'manifest.json'), 'rb') as handle:
        manifest_bytes = handle.read()
    manifest = json.loads(manifest_bytes)
    signature = b''
    signature_path = os.path.join(folder, 'manifest.json.sig')
    if os.path.exists(signature_path):
        with open(signature_path, 'rb') as handle:
            signature = handle.read()
    paths = sorted(manifest['bundle']['files'])
    chunks = [MAGIC, struct.pack('>B', FORMAT)]
    write_bytes(chunks, manifest_bytes)
    write_bytes(chunks, signature)
    chunks.append(struct.pack('>I', len(paths)))
    contents = []
    for path in paths:
        with open(os.path.join(folder, path), 'rb') as handle:
            contents.append(handle.read())
        write_bytes(chunks, path.encode('utf-8'))
        chunks.append(struct.pack('>I', len(contents[-1])))
    # Every file as one stream, as qCompress() writes it: the size uncompressed, big-endian, then zlib.
    joined = b''.join(contents)
    write_bytes(chunks, struct.pack('>I', len(joined)) + (zlib.compress(joined, 9) if joined else b''))
    with open(out_path, 'wb') as handle:
        handle.write(b''.join(chunks))
    return len(paths)


def read(path, max_bytes=MAX_BYTES):
    """The manifest's bytes, the signature's and the files [(path, bytes)] of a .beebundle; ValueError when it is not one or a
    bound is crossed. The list's sizes are added up, and the stream's own claim checked against them, before it is uncompressed."""
    with open(path, 'rb') as handle:
        data = handle.read()
    if not data.startswith(MAGIC):
        raise ValueError('not a BeeBEEP bundle file')
    try:
        (fmt,) = struct.unpack_from('>B', data, len(MAGIC))
        offset = len(MAGIC) + 1
        if fmt == 0:
            raise ValueError('the file is cut short')
        if fmt < FORMAT:
            raise ValueError('the file is of format %d, which is no longer read: make it again' % fmt)
        manifest, offset = read_bytes(data, offset)
        signature, offset = read_bytes(data, offset)
        (count,) = struct.unpack_from('>I', data, offset)
        offset += 4
        if count == 0 or count > MAX_FILES:
            raise ValueError('the file lists %d files' % count)
        listed = []
        total = 0
        for _ in range(count):
            raw_path, offset = read_bytes(data, offset)
            (size,) = struct.unpack_from('>I', data, offset)
            offset += 4
            total += size
            if total > max_bytes:
                raise ValueError('the bundle is over %d bytes' % max_bytes)
            listed.append((raw_path.decode('utf-8'), size))
        packed, offset = read_bytes(data, offset)
        (claimed,) = struct.unpack_from('>I', packed, 0)
    except struct.error:
        raise ValueError('the file is cut short')
    if claimed != total:
        raise ValueError('the packed files are not the ones its list says')
    try:
        joined = zlib.decompressobj().decompress(packed[4:], total + 1) if total else b''
    except zlib.error:
        raise ValueError('the files cannot be unpacked')
    if len(joined) != total:
        raise ValueError('the files cannot be unpacked')
    files = []
    for name, size in listed:
        files.append((name, joined[:size]))
        joined = joined[size:]
    return manifest, signature, files


def safe_path(path):
    parts = path.split('/')
    return bool(path) and not path.startswith('/') and '\\' not in path and ':' not in path and all(p not in ('', '.', '..') for p in parts)


def unpack(path, folder):
    manifest, signature, files = read(path)
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, 'manifest.json'), 'wb') as handle:
        handle.write(manifest)
    if signature:
        with open(os.path.join(folder, 'manifest.json.sig'), 'wb') as handle:
            handle.write(signature)
    for name, content in files:
        if not safe_path(name):
            raise ValueError('a path a bundle may not carry: %r' % name)
        target = os.path.join(folder, name)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, 'wb') as handle:
            handle.write(content)
    return len(files)


def listed_file(manifest, files, path, what):
    """The bytes of path in the bundle, once their SHA-256 is the one the manifest lists; ValueError otherwise."""
    listed = manifest.get('bundle', {}).get('files', {})
    content = dict(files).get(path)
    if content is None or hashlib.sha256(content).hexdigest() != str(listed.get(path, '')).lower():
        raise ValueError('the %s %s is not the one the manifest lists' % (what, path))
    return content


def info(path):
    """What a download page needs from a .beebundle file itself, as a dict; and the icon's bytes (None without one)."""
    result, icon, _screenshot = info_with_screenshot(path)
    return result, icon


def info_with_screenshot(path):
    """info(), and the screenshot's bytes too (None without one), each checked against the manifest's SHA-256."""
    with open(path, 'rb') as handle:
        raw = handle.read()
    manifest_bytes, signature, files = read(path)
    manifest = json.loads(manifest_bytes)
    icon_path = manifest.get('icon')
    icon = listed_file(manifest, files, icon_path, 'icon') if icon_path is not None else None
    screenshot = manifest.get('screenshot')
    screenshot_path = screenshot.get('file') if isinstance(screenshot, dict) else None
    screenshot_bytes = listed_file(manifest, files, screenshot_path, 'screenshot') if screenshot_path is not None else None
    result = {
        'id': manifest.get('id'),
        'name': manifest.get('name'),
        'description': manifest.get('description', {}),
        'version': manifest.get('version'),
        'author': manifest.get('author'),
        'homepage': manifest.get('homepage'),
        'license': manifest.get('license'),
        'released': manifest.get('released'),
        'sdk': manifest.get('sdk'),
        'icon': icon_path,
        'screenshot': screenshot.get('file') if isinstance(screenshot, dict) else None,
        'screenshotCaption': screenshot.get('caption', {}) if isinstance(screenshot, dict) else {},
        'size': len(raw),
        'sha256': hashlib.sha256(raw).hexdigest(),
        'signed': bool(signature),
    }
    return result, icon, screenshot_bytes


def catalogue_text(folder, icons=False, screenshots=False, serial=None):
    """The text of catalogue.json for the .beebundle files of folder, and the files to write beside it {name: bytes}."""
    entries = []
    for name in sorted(os.listdir(folder)):
        if not name.endswith('.beebundle'):
            continue
        try:
            result, icon, screenshot = info_with_screenshot(os.path.join(folder, name))
        except ValueError as error:
            raise ValueError('%s: %s' % (name, error))
        result['file'] = name
        entries.append((result, icon, screenshot))
    ids = [entry[0]['id'] for entry in entries]
    if len(set(ids)) != len(ids):
        raise ValueError('two files of one id: %s' % ', '.join(sorted(i for i in set(ids) if ids.count(i) > 1)))
    entries.sort(key=lambda entry: entry[0]['id'])
    beside = {}
    for result, icon, screenshot in entries:
        for wanted, content, key, extension in ((icons, icon, 'icon', '.png'), (screenshots, screenshot, 'screenshot', '.webp')):
            if wanted and content is not None:
                file_name = result['id'] + extension
                result[key + 'File'] = file_name
                result[key + 'Size'] = len(content)
                result[key + 'Sha256'] = hashlib.sha256(content).hexdigest()
                beside[file_name] = content
    document = {'kind': CATALOGUE_KIND, 'format': 1, 'bundles': [entry[0] for entry in entries]}
    if serial is not None:
        if not isinstance(serial, int) or isinstance(serial, bool) or serial < 1:
            raise ValueError('the serial is a whole number from 1: %r' % (serial,))
        document['serial'] = serial
    return json.dumps(document, indent=2, ensure_ascii=False, sort_keys=True) + '\n', beside


def catalogue(folder, icons=False, screenshots=False, serial=None):
    """Writes <folder>/catalogue.json: the info of every .beebundle in folder, by id, each with "file" (and, when asked and the
    bundle has one, "iconFile" written as <id>.png and "screenshotFile" as <id>.webp, each with its size and SHA-256); "kind" says
    what the file is, "serial" (when given) which catalogue it is, a number that only grows so a reader can refuse an older one.
    Nothing in it depends on the day or the machine: made again from the same files and serial, it is the same bytes. Raises
    ValueError, writing nothing, when a file is no bundle or carries an icon or a screenshot that is not its own."""
    text, beside = catalogue_text(folder, icons, screenshots, serial)
    for file_name, content in beside.items():
        with open(os.path.join(folder, file_name), 'wb') as handle:
            handle.write(content)
    with open(os.path.join(folder, 'catalogue.json'), 'w', encoding='utf-8') as handle:
        handle.write(text)
    return len(json.loads(text)['bundles'])


def main(argv):
    if len(argv) >= 4 and argv[1] == 'pack':
        print('%s: %d file(s)' % (argv[3], pack(argv[2], argv[3])))
        return 0
    if len(argv) >= 4 and argv[1] == 'unpack':
        print('%s: %d file(s)' % (argv[3], unpack(argv[2], argv[3])))
        return 0
    if len(argv) >= 3 and argv[1] == 'list':
        manifest, signature, files = read(argv[2])
        print('%s %s, %s, %d file(s)' % (json.loads(manifest)['id'], json.loads(manifest)['version'], 'signed' if signature else 'unsigned', len(files)))
        for name, content in files:
            print('  %8d  %s' % (len(content), name))
        return 0
    if len(argv) >= 3 and argv[1] == 'info':
        options = argv[3:]
        as_json = '--json' in options
        icon_out = options[options.index('--icon') + 1] if '--icon' in options and options.index('--icon') + 1 < len(options) else None
        if '--icon' in options and icon_out is None:
            print('--icon needs a file to write', file=sys.stderr)
            return 2
        try:
            result, icon = info(argv[2])
        except ValueError as error:
            print('%s: %s' % (argv[2], error), file=sys.stderr)
            return 1
        if icon_out is not None:
            if icon is None:
                print('%s has no icon' % argv[2], file=sys.stderr)
                return 1
            with open(icon_out, 'wb') as handle:
                handle.write(icon)
        if as_json:
            print(json.dumps(result, indent=2, ensure_ascii=False, sort_keys=True))
        else:
            for key in sorted(result):
                print('%s: %s' % (key, json.dumps(result[key], ensure_ascii=False)))
        return 0
    if len(argv) >= 3 and argv[1] == 'catalogue':
        options = argv[3:]
        serial = None
        if '--serial' in options:
            position = options.index('--serial') + 1
            if position >= len(options) or not options[position].isdigit():
                print('--serial needs a whole number', file=sys.stderr)
                return 2
            serial = int(options[position])
        try:
            count = catalogue(argv[2], '--icons' in options, '--screenshots' in options, serial)
        except ValueError as error:
            print(error, file=sys.stderr)
            return 1
        print('%s: %d bundle(s)' % (os.path.join(argv[2], 'catalogue.json'), count))
        return 0
    print(__doc__ if __doc__ else 'usage: bundle_archive.py pack|unpack|list|info|catalogue ...', file=sys.stderr)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv))
