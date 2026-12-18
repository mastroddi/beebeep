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
"""The macOS disk image's window, read by dmgbuild (run by deploy_macos.sh).

  dmgbuild -s dmg_settings.py -D app=<BeeBEEP.app> -D background=<background.tiff> <volume name> <image>

**The positions are the picture's**: assets/macos/dmg/background.svg draws the
arrow between the two icons, so an icon moved here is a drawing changed there.
**BeeBEEP.app at the right**: its bee looks left, at the Applications folder.
"""

# dmgbuild runs this file with its -D options in "defines".
files = [(defines["app"], "BeeBEEP.app")]  # noqa: F821
symlinks = {"Applications": "/Applications"}
background = defines["background"]  # noqa: F821
format = "UDZO"
filesystem = "HFS+"

# **28 points higher than the 640x400 picture**: Finder's rectangle is the whole
# window, title bar included. The bar is 28 points or, on newer systems, 32:
# with the smaller one no empty strip ever shows below the picture.
window_rect = ((200, 120), (640, 428))
default_view = "icon-view"
show_toolbar = False
show_sidebar = False
show_status_bar = False
show_tab_view = False
show_pathbar = False

# Centres, in points from the top left corner of the window's content.
icon_size = 128
text_size = 13
icon_locations = {
    "Applications": (160, 190),
    "BeeBEEP.app": (480, 190),
}
