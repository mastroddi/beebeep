# BeeBEEP

BeeBEEP is a secure messenger that needs no server and no internet. The
people on the same local network -- an office, a school, a ship, a home --
find each other by themselves, chat one to one or in groups, and send each
other files. Every message and every file is encrypted from end to end.
When the Wi-Fi is gone, devices nearby keep talking over Bluetooth (not yet
on Windows).

BeeBEEP has been around for twenty years. Today's BeeBEEP is rewritten
from scratch on Qt 6 by its author.

## What it does

- **No server, no account, no cloud.** Each BeeBEEP finds the others on the
  local network, and your messages, your name and your contacts never leave
  it. BeeBEEP asks its website whether a new version exists and, on
  Android once you have opened it, for the catalogue of Mini Apps; what it
  sends is on https://www.beebeep.net/docs/what-is-beebeep. No tracking.
- **Encrypted end to end.** Messages, group chats and file transfers are
  protected with AES-256-GCM over an X25519 key exchange, through OpenSSL 3.
- **Wi-Fi, LAN and Bluetooth.** It talks over the local network and falls
  back to Bluetooth Low Energy between devices close to each other: on
  Android, and as an experiment on macOS and Linux; not yet on Windows. A
  peer that reaches two others that cannot see each other may pass messages
  on for them.
- **Chats and files.** One-to-one chats, groups with administrators, BEEP (the
  room of whoever is online now), voice messages, file transfers checked
  with SHA-256.
- **Plugins.** Signed plugins add voice calls and screen sharing; HTML5 Mini
  Apps, card games among them, are used alone or with others.
- **A console** for programs: a local socket through which a script or a bot
  drives a running BeeBEEP.
- **A node without a window**, `beebeep-relay`, for a computer that should
  keep a network's messages moving with nobody in front of it. It is in the
  source; its packages are not published yet.
- **It talks to BeeBEEP 5.x** during the move from the previous generation.

## Platforms

Windows, macOS and Linux on computers; Android on phones and tablets. For
iPhone and iPad, not yet: BeeBEEP for them comes later.

## Download

The packages of every release are published in two places, the same files
in both:

- GitHub: https://github.com/mastroddi/beebeep/releases
- SourceForge: https://sourceforge.net/projects/beebeep/files/

The website, https://www.beebeep.net, lists each file with its checksum.

To build BeeBEEP yourself, read [BUILDING.md](BUILDING.md).

## Reporting a bug

Open an [issue](https://github.com/mastroddi/beebeep/issues/new/choose) in
this repository: the form asks what is needed. Without a GitHub account,
write to support@beebeep.net, or open a ticket on SourceForge:
https://sourceforge.net/p/beebeep/tickets/.

An issue and a ticket are public: send a log, or anything personal, by mail
to support@beebeep.net. A security problem is never reported in public: read
[SECURITY.md](SECURITY.md).

## Contributing

Code contributions are not accepted yet: [CONTRIBUTING.md](CONTRIBUTING.md)
says why and what you can do instead.

## About the source

This repository holds what builds and packages BeeBEEP: the source, its
assets and translations, the build, and the scripts needed to build and
package it. The plugin SDK is in [`sdk/`](sdk/): the example mini-app, the
test host of the JavaScript bridge and the signing script.

The design documents, the plans and the development history are not
published. The code does not need them: each comment says the reason for
what it explains, in place. The API reference generated from those
comments is published with every release.

## License

BeeBEEP is free software, released under the **GNU General Public License,
version 3 only** (`GPL-3.0-only`): see [`LICENSE`](LICENSE) for the full
text. Every source file says so in its own header.

The third-party components BeeBEEP builds on -- Qt, OpenSSL, SQLite and
the others -- keep their own licenses, whose full texts are in
[`assets/licenses/`](assets/licenses/) and in the app's Credits screen.
The call plugin carries the texts of the audio libraries inside it in its
own `licenses/` folder.

## Sponsors

BeeBEEP is made by one person. If it is useful to you or to your
organization, you can support its development through GitHub Sponsors:
https://github.com/sponsors/mastroddi. Thank you to everyone who does.
