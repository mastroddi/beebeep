<!--
  BeeBEEP

  Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.

  Copyright (C) 2010-2026 Marco Mastroddi
  SPDX-License-Identifier: GPL-3.0-only

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License version 3 as
  published by the Free Software Foundation.

  This program is distributed in the hope that it will be useful, but
  WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
  General Public License for more details. You should have received a
  copy of it along with this program (LICENSE); if not, see
  <https://www.gnu.org/licenses/>.

  Author: Marco Mastroddi <https://www.marcomastroddi.com>
-->

# Security

## Reporting a vulnerability

If you find a weakness in BeeBEEP -- in its encryption, its authentication,
the way it handles what arrives from the network, its plugins or its
console -- tell its author privately, in either of two ways:

- **by mail**: Marco Mastroddi, **support\@beebeep.net**, with
  **Security** in the subject;
- **on GitHub**: the **Report a vulnerability** button on the
  repository's **Security** tab,
  https://github.com/mastroddi/beebeep/security/advisories/new -- only
  the author sees what you write there.

**Never in a public ticket, a discussion or a pull request**: a problem
described in public can be used against every user before a fixed version
exists.

Please say:

- which version you found it in (**About**, or `beebeep --version`) and on
  which system;
- what an attacker can do, and from where (the same network, over
  Bluetooth, a plugin, a local program);
- how to reproduce it, as precisely as you can.

You will get an answer. Once a fixed version is released, the problem is
described in its release notes, with your name if you wish.

## Supported versions

Fixes are made on the latest release of BeeBEEP 6.
