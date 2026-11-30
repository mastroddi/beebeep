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
# Builds a mini-app bundle from its source folder:
# copies the page and what it imports (a folder per source directory the
# bundle names, tests and tools left out), writes manifest.json from the
# bundle's manifest.template.json with every file's SHA-256 (the same
# list sdk/bundle_manifest.py writes), and -- with --sign, or when the
# signing key is on this machine -- the manifest's signature
# (sdk/sign_plugin.sh), so one signature covers the whole bundle.
#
# Usage:
#   scripts/build_miniapp_bundle.py <bundle> <out-dir> [--sign | --no-sign]
#
# <bundle> is a key of BUNDLES, which a bundle's own build script fills
# before calling main(): this tree carries the builder, not the bundles.
# A bundle's entry may name a `prepare` function, called with the folder
# once the files are copied and before the manifest lists them: several
# bundles made from one source tree each keep only their own part there.
#
# <out-dir> is emptied of the bundle's own files first (never of anything
# else) and is then a folder BeeBEEP loads as a plugin: put it under the
# data folder's plugins/, or give it to a loader with a test key.

import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CODE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(CODE, 'sdk'))
import bundle_manifest  # noqa: E402

# What each bundle is made of: the source folder, the entry files copied to the root as they are, and the folders copied whole.
BUNDLES = {}

# Never part of a bundle: tests, build tools, the package files of node, anything a browser would not run or show.
EXCLUDED_DIRS = {'test', 'tools', '__pycache__', 'node_modules'}
EXCLUDED_NAMES = {'package.json', 'manifest.template.json'}
EXCLUDED_SUFFIXES = ('.py', '.md', '.test.mjs')


def copy_tree(source, destination):
    for root, dirs, files in os.walk(source):
        dirs[:] = sorted(d for d in dirs if d not in EXCLUDED_DIRS)
        relative = os.path.relpath(root, source)
        target = destination if relative == '.' else os.path.join(destination, relative)
        os.makedirs(target, exist_ok=True)
        for name in sorted(files):
            if name in EXCLUDED_NAMES or name.endswith(EXCLUDED_SUFFIXES):
                continue
            shutil.copyfile(os.path.join(root, name), os.path.join(target, name))


def main(argv):
    parser = argparse.ArgumentParser(description='Builds a mini-app bundle folder (see the header).')
    parser.add_argument('bundle', choices=sorted(BUNDLES))
    parser.add_argument('out', help='the folder the bundle is written to')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--sign', action='store_true', help='sign the manifest (fails without the key)')
    group.add_argument('--no-sign', action='store_true', help='never sign')
    args = parser.parse_args(argv[1:])

    spec = BUNDLES[args.bundle]
    out = os.path.abspath(args.out)
    for stale in spec['folders'] + spec['root_files'] + ['manifest.json', 'manifest.json.sig']:
        path = os.path.join(out, stale)
        if os.path.isdir(path):
            shutil.rmtree(path)
        elif os.path.exists(path):
            os.remove(path)
    os.makedirs(out, exist_ok=True)
    for name in spec['root_files']:
        shutil.copyfile(os.path.join(spec['source'], name), os.path.join(out, name))
    for folder in spec['folders']:
        copy_tree(os.path.join(spec['source'], folder), os.path.join(out, folder))

    if spec.get('prepare') is not None:
        spec['prepare'](out)
    shutil.copyfile(os.path.join(spec['source'], spec['template']), os.path.join(out, 'manifest.json'))
    status = bundle_manifest.main(['bundle_manifest.py', out])
    if status != 0:
        return status

    manifest = os.path.join(out, 'manifest.json')
    key = os.environ.get('BEEBEEP_PLUGIN_SIGNING_KEY', os.path.expanduser('~/.config/beebeep/plugin-signing-key.pem'))
    if args.sign or (not args.no_sign and os.path.exists(key)):
        status = subprocess.call([os.path.join(CODE, 'sdk', 'sign_plugin.sh'), 'sign', manifest])
        if status != 0:
            return status
    else:
        print('not signed (no key at %s): the bundle loads where AllowUnsigned is set' % key)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
