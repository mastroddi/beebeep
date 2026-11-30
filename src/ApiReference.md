# API reference

The reference of BeeBEEP's C++ code, generated from the comments in its
sources at each release. BeeBEEP is a secure messenger that needs no
server and no Internet: see the [README](README.md) for what it is and
`BUILDING.md` for how to build it.

## Where to start

- **Core**: the centre of BeeBEEP, on its own thread, separate from
  **NetworkManager**'s; it owns the people BeeBEEP knows.
- **Message** and **Connection**: what travels between two BeeBEEPs and
  the link it travels on.
- **PluginInterface**: what a plugin is to BeeBEEP, a manifest and a
  factory for sessions; the examples are in `sdk/`.

The source: https://github.com/mastroddi/beebeep. The site:
https://www.beebeep.net.
