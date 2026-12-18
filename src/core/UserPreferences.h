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

#ifndef MM_USERPREFERENCES_H
#define MM_USERPREFERENCES_H

#include "CircleList.h"
#include "LinkCapability.h"
#include "NodeClass.h"
#include "PluginCapability.h"

#include <QByteArray>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

/**
 * @class UserPreferences
 * @brief What a user is willing to participate in -- declared to peers, not just kept locally.
 *
 * A third aggregate on `User`, alongside `UserProfile` (mutable,
 * user-editable identity) and `UserSystemInfo` (stable diagnostic
 * facts): this one is neither -- it is a set of choices this user wants
 * every peer to know about, since the choice only makes sense if the
 * *other side* honors it (a peer can't "not send me to the default chat"
 * unless it knows I opted out). See UserPreferencesPayload for how this
 * travels over the wire.
 *
 * The legacy codebase never had an equivalent: it broadcast default-chat
 * messages to every live Connection and never asked whether a peer wanted
 * file/voice transfers, so every field here defaults to "yes, opted in" --
 * matching that old behavior until a peer explicitly says otherwise.
 *
 * **relayMode**: whether this user forwards relay envelopes for others,
 * and for whom. Announced to peers so an origin only ever picks a next
 * hop that relays at all, and prefers one that relays for everyone.
 * **Deliberately defaults to Everyone here**, the same "opted in until
 * told otherwise" posture as the three booleans: a peer's own
 * UserPreferences always reaches us on the same connection before its
 * gossip does, so the default is never what routing actually sees for a
 * live hop. The *local* installation's own first-run default is
 * platform-dependent instead -- see LocalUserStore.
 *
 * **pluginCapabilities**: the plugins this user has, with their versions,
 * announced so a peer's participant picker knows whom it can invite
 * before any button is shown. Not a choice but a fact about the
 * installation, riding here because UserPreferencesPayload is the one
 * message sent on every connect and on every change; **persisted with the
 * User** like the rest, since a correspondence invite goes to a contact
 * that is offline now. Empty for every peer that never sent it (an older
 * build, or one with no plugin).
 *
 * **circles**: the circles this user is in; with any, it sees only the
 * people who share one (CircleSight). Declared so that each side judges
 * sight with both halves, and persisted with the User so that an offline
 * peer still sits in its circles. Empty for a peer that never sent them.
 * The local list may be locked by the administrator's rc, so it changes
 * only through Core::setCircles(), never through
 * Core::updateLocalPreferences().
 *
 * **nodeClass**: what kind of node the sender is -- NodeClass::Relay for
 * the headless relay product, which every installation accepts whatever
 * its circles. Like pluginCapabilities a fact, not a choice, riding here
 * for a peer that arrives without an Announce; persisted with the User.
 * The local one is Core's (Core::setLocalNodeClass()), set on what is
 * sent, never read from here.
 *
 * **subjectTokens**: the user's own list of circle tokens, bound to it
 * alone (CircleSubjectToken): what a peer list carries of the user to
 * whoever it reaches, judged there against the receiver's circles. The
 * same bytes for every peer, so the preferences stay one byte string.
 * **Kept as received, never read here**: a hop copies it into its gossip
 * entry without judging it, and the receiver decides. Not persisted: the
 * next link brings it again. The local one is Core's, made from its
 * circles and key on what is sent, never read from here.
 *
 * **linkCapabilities**: the LinkCapability bits this user's installation
 * announced, what it can open or understand beyond the LAN. Like nodeClass
 * a fact, not a choice, and persisted with the User. **Kept as received,
 * unknown bits included**: a newer build's abilities are not garbage, and
 * hasLinkCapability() answers only for the bits this build knows. The
 * local ones are Core's (Core::localLinkCapabilities()), set on what is
 * sent, never read from here.
 *
 * **readableImageTypes**: the MIME types of the pictures this user's
 * installation can draw (its QImageReader::supportedMimeTypes(), "image/heic"
 * on Apple systems only), so a sender converts a picture its recipient
 * cannot read. Like linkCapabilities a fact, persisted with the User.
 * **Deliberately a list, not a bit per format**: a new format tomorrow
 * needs no new bit. Empty means unknown -- the relay, a 5.x -- which a
 * sender takes as reading none. The local one is Core's
 * (Core::setLocalReadableImageTypes(), handed in by the interface, which
 * links the decoders), set on what is sent, never read from here.
 */
class UserPreferences
{
public:
  /** @brief Who this user forwards relay envelopes for. Append-only: persisted by name and sent over the wire as a quint8. */
  enum class RelayMode : quint8
  {
    Off = 0,          /**< Forwards nothing; never picked as a next hop. */
    ContactsOnly = 1, /**< Forwards only when the envelope's origin or final recipient is a favorite or shares a custom group with this user. */
    Everyone = 2,     /**< Forwards for any peer. */
    NumRelayModes     /**< Sentinel one past the last real mode -- range check only, never stored. */
  };

  UserPreferences() = default;

  /** @brief Whether this user wants to be included in the Default group (see GroupManager). */
  [[nodiscard]] inline bool participatesInDefaultChat() const noexcept;
  inline void setParticipatesInDefaultChat( bool value ) noexcept;

  /** @brief Whether this user is willing to receive file transfer offers. */
  [[nodiscard]] inline bool acceptsFileTransfers() const noexcept;
  inline void setAcceptsFileTransfers( bool value ) noexcept;

  /** @brief Whether this user is willing to receive voice messages. */
  [[nodiscard]] inline bool acceptsVoiceMessages() const noexcept;
  inline void setAcceptsVoiceMessages( bool value ) noexcept;

  /** @brief Who this user forwards relay envelopes for -- see this class's own comment. */
  [[nodiscard]] inline RelayMode relayMode() const noexcept;
  inline void setRelayMode( RelayMode value ) noexcept;

  /** @brief The persisted/console name of mode: "Off", "ContactsOnly" or "Everyone". */
  [[nodiscard]] static inline QString relayModeToString( RelayMode mode );

  /**
   * @brief Parses a name produced by relayModeToString().
   * @param text The name to parse, case-sensitive.
   * @param ok Optional output flag, false if text names no mode.
   * @return The parsed mode; Everyone on failure.
   */
  [[nodiscard]] static inline RelayMode relayModeFromString( const QString& text, bool* ok = nullptr );

  /** @brief The plugins this user has, each with its version -- see this class's own comment. */
  [[nodiscard]] inline const QList<PluginCapability>& pluginCapabilities() const noexcept;
  inline void setPluginCapabilities( const QList<PluginCapability>& capabilities );

  /** @brief The circles this user is in -- see this class's own comment. */
  [[nodiscard]] inline const CircleList& circles() const noexcept;
  inline void setCircles( const CircleList& circles );

  /** @brief The user's own list of circle tokens, at most CircleSubjectToken::c_maxCount -- see this class's own comment. */
  [[nodiscard]] inline const QList<QByteArray>& subjectTokens() const noexcept;
  inline void setSubjectTokens( const QList<QByteArray>& tokens );

  /** @brief What kind of node this user's installation is -- see this class's own comment. */
  [[nodiscard]] inline NodeClass nodeClass() const noexcept;
  inline void setNodeClass( NodeClass node_class ) noexcept;

  /** @brief The LinkCapability bits this user announced, unknown ones included -- see this class's own comment. */
  [[nodiscard]] inline quint32 linkCapabilities() const noexcept;
  inline void setLinkCapabilities( quint32 bits ) noexcept;

  /** @brief Whether capability's bit is among linkCapabilities(). */
  [[nodiscard]] inline bool hasLinkCapability( LinkCapability capability ) const noexcept;

  /** @brief The picture types this user's installation reads, empty when unknown -- see this class's own comment. */
  [[nodiscard]] inline const QStringList& readableImageTypes() const noexcept;
  inline void setReadableImageTypes( const QStringList& mime_types );

  [[nodiscard]] inline bool operator==( const UserPreferences& other ) const noexcept;
  inline bool operator!=( const UserPreferences& other ) const noexcept;

private:
  bool m_participatesInDefaultChat = true;
  bool m_acceptsFileTransfers = true;
  bool m_acceptsVoiceMessages = true;
  RelayMode m_relayMode = RelayMode::Everyone;
  QList<PluginCapability> m_pluginCapabilities;
  CircleList m_circles;
  QList<QByteArray> m_subjectTokens;
  NodeClass m_nodeClass = NodeClass::Standard;
  quint32 m_linkCapabilities = 0;
  QStringList m_readableImageTypes;
};

// Inline Functions
inline bool UserPreferences::participatesInDefaultChat() const noexcept { return m_participatesInDefaultChat; }
inline void UserPreferences::setParticipatesInDefaultChat( bool value ) noexcept { m_participatesInDefaultChat = value; }
inline bool UserPreferences::acceptsFileTransfers() const noexcept { return m_acceptsFileTransfers; }
inline void UserPreferences::setAcceptsFileTransfers( bool value ) noexcept { m_acceptsFileTransfers = value; }
inline bool UserPreferences::acceptsVoiceMessages() const noexcept { return m_acceptsVoiceMessages; }
inline void UserPreferences::setAcceptsVoiceMessages( bool value ) noexcept { m_acceptsVoiceMessages = value; }
inline UserPreferences::RelayMode UserPreferences::relayMode() const noexcept { return m_relayMode; }
inline void UserPreferences::setRelayMode( RelayMode value ) noexcept { m_relayMode = value; }
inline const QList<PluginCapability>& UserPreferences::pluginCapabilities() const noexcept { return m_pluginCapabilities; }
inline void UserPreferences::setPluginCapabilities( const QList<PluginCapability>& capabilities ) { m_pluginCapabilities = capabilities; }
inline const CircleList& UserPreferences::circles() const noexcept { return m_circles; }
inline void UserPreferences::setCircles( const CircleList& circles ) { m_circles = circles; }
inline const QList<QByteArray>& UserPreferences::subjectTokens() const noexcept { return m_subjectTokens; }
inline void UserPreferences::setSubjectTokens( const QList<QByteArray>& tokens ) { m_subjectTokens = tokens; }
inline NodeClass UserPreferences::nodeClass() const noexcept { return m_nodeClass; }
inline void UserPreferences::setNodeClass( NodeClass node_class ) noexcept { m_nodeClass = node_class; }
inline quint32 UserPreferences::linkCapabilities() const noexcept { return m_linkCapabilities; }
inline void UserPreferences::setLinkCapabilities( quint32 bits ) noexcept { m_linkCapabilities = bits; }
inline bool UserPreferences::hasLinkCapability( LinkCapability capability ) const noexcept { return ( m_linkCapabilities & static_cast<quint32>( capability ) ) != 0; }
inline const QStringList& UserPreferences::readableImageTypes() const noexcept { return m_readableImageTypes; }
inline void UserPreferences::setReadableImageTypes( const QStringList& mime_types ) { m_readableImageTypes = mime_types; }
inline QString UserPreferences::relayModeToString( RelayMode mode )
{
  switch( mode )
  {
  case RelayMode::Off: return QStringLiteral( "Off" );
  case RelayMode::ContactsOnly: return QStringLiteral( "ContactsOnly" );
  case RelayMode::Everyone: return QStringLiteral( "Everyone" );
  case RelayMode::NumRelayModes: break;
  }
  return QString();
}
inline UserPreferences::RelayMode UserPreferences::relayModeFromString( const QString& text, bool* ok )
{
  for( quint8 raw = 0; raw < static_cast<quint8>( RelayMode::NumRelayModes ); ++raw )
  {
    if( text == relayModeToString( static_cast<RelayMode>( raw ) ) )
    {
      if( ok != nullptr )
        *ok = true;
      return static_cast<RelayMode>( raw );
    }
  }
  if( ok != nullptr )
    *ok = false;
  return RelayMode::Everyone;
}
inline bool UserPreferences::operator==( const UserPreferences& other ) const noexcept
{
  return m_participatesInDefaultChat == other.m_participatesInDefaultChat
      && m_acceptsFileTransfers == other.m_acceptsFileTransfers
      && m_acceptsVoiceMessages == other.m_acceptsVoiceMessages
      && m_relayMode == other.m_relayMode
      && m_pluginCapabilities == other.m_pluginCapabilities
      && m_circles == other.m_circles
      && m_subjectTokens == other.m_subjectTokens
      && m_nodeClass == other.m_nodeClass
      && m_linkCapabilities == other.m_linkCapabilities
      && m_readableImageTypes == other.m_readableImageTypes;
}
inline bool UserPreferences::operator!=( const UserPreferences& other ) const noexcept { return !( *this == other ); }

Q_DECLARE_METATYPE( UserPreferences )

#endif // MM_USERPREFERENCES_H
