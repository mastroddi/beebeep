//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

import QtQml

// The sentence that says what a peer reached through the BeeBEEP 5.x bridge
// means: the "5.x" tag's tooltip and accessible description, the note at
// the top of the chat and the notice on the contact's detail. One place
// decides it, so the three never disagree on the version they name.
//
// **The real version only while it is known**: the one the peer announced
// on its current connection (Core::legacyPeerVersion(), the legacyVersion
// role), "5.x" otherwise -- a text shown must be true, never a version
// remembered from an earlier connection, which the peer may no longer run.
QtObject
{
  id: legacy_peer_note

  /** The person the sentence is about. */
  required property string personName
  /** The version the peer announced on its current connection, or empty when none is known now. */
  property string version
  /** Whether the peer is a pre-native BeeBEEP 6, the 5.99.0 beta, met as a 5.x (Core::isLegacyPeerPreNative(), legacyPreNative). */
  property bool preNative: false
  /** Whether the peer runs a 5.x before 5.8.6, which BeeBEEP no longer supports (Core::isLegacyPeerTooOld(), legacyTooOld). */
  property bool tooOld: false

  /** version when known, "5.x" otherwise: a name, not a phrase, never translated. */
  readonly property string versionText: version.length > 0 ? version : "5.x"
  readonly property string text: preNative
                                 ? qsTr( "%1 uses the BeeBEEP %2 beta: messages, files and voice messages travel with BeeBEEP 5.x's weaker encryption until %1 updates BeeBEEP." )
                                   .arg( personName ).arg( versionText )
                                 : tooOld
                                 ? qsTr( "%1 uses BeeBEEP %2, a version too old: some things may not work. Ask to update to 5.8.6 or later, or to the new BeeBEEP." )
                                   .arg( personName ).arg( versionText )
                                 : qsTr( "%1 uses BeeBEEP %2: messages, files and voice messages travel with that version's weaker encryption." )
                                   .arg( personName ).arg( versionText )
}
