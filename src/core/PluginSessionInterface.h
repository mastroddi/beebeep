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


#ifndef MM_PLUGINSESSIONINTERFACE_H
#define MM_PLUGINSESSIONINTERFACE_H

#include "PluginParticipant.h"
#include "PluginParticipantPath.h"
#include "PluginSessionControlPayload.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QUuid>
#include <QVariant>

/**
 * @class PluginSessionInterface
 * @brief One running session, as the host talks to it: the calls a plugin implements.
 *
 * Created by PluginInterface::createSession(), **owned by the host from
 * then on**, which deletes it after onEnded(). Every call arrives on
 * the host's thread (Core's); a plugin that needs another thread
 * crosses it itself. Qt Core types only, so that a headless node and
 * the tests compile it without QtGui.
 *
 * **What a session is never told**: who declined its invite, any
 * address, any other chat. What it is told about the participants who
 * agreed is exactly PluginParticipant.
 */
class PluginSessionInterface
{
public:
  virtual ~PluginSessionInterface() = default;

  /**
   * @brief Everybody agreed and the session runs: the participants, the local user included.
   *
   * Called again on a resumed persistent session, with the same session and the same participants.
   */
  virtual void onStarted( const QList<PluginParticipant>& participants ) = 0;

  /**
   * @brief Bytes from one participant, in the order they arrived from it.
   *
   * @param from The sender.
   * @param sequence The sender's own sequence number in this session (from 1): a hole between two calls is the only gap signal there is -- no reordering buffer, the plugin's protocol repairs itself.
   * @param bytes The sender's bytes, opaque to BeeBEEP.
   */
  virtual void onDataReceived( const QUuid& from, quint32 sequence, const QByteArray& bytes ) = 0;

  /** @brief A participant came online or went away, as BeeBEEP sees it (User::status()). */
  virtual void onParticipantPresenceChanged( const QUuid& participant, bool online ) = 0;

  /** @brief How a participant is reached changed (direct, relay, Bluetooth, none) -- also right after onStarted() for everybody. */
  virtual void onParticipantPathChanged( const QUuid& participant, const PluginParticipantPath& path ) = 0;

  /** @brief A DeliveryClass::Bounded send (by the sequence send() returned) could not be delivered before its deadline. */
  virtual void onDeliveryFailed( quint32 sequence ) = 0;

  /** @brief PluginHostInterface::liveChannel() is open and sealed. */
  virtual void onLiveChannelReady() = 0;

  /** @brief The live channel is gone; liveChannel() returns nullptr from now on. */
  virtual void onLiveChannelClosed() = 0;

  /**
   * @brief A frame on the live channel, opened and fresh, by UDP or by the TCP fallback alike.
   *
   * @param from The participant who sent it.
   * @param stream_id The plugin's stream (0-254).
   * @param sequence The sender's sequence on that stream: a jump is a loss, a lower one a frame out of order -- delivered as it comes, no reordering buffer.
   * @param timestamp_msecs The sender's monotonic media clock modulo 2^32: only differences between frames of one sender mean something.
   * @param bytes The frame's payload.
   *
   * **Deliberately not pure**: a session of a mode without the channel never hears one.
   */
  virtual void onLiveFrameReceived( const QUuid& from, quint8 stream_id, quint32 sequence, quint32 timestamp_msecs, const QByteArray& bytes )
  {
    Q_UNUSED( from ) Q_UNUSED( stream_id ) Q_UNUSED( sequence ) Q_UNUSED( timestamp_msecs ) Q_UNUSED( bytes )
  }

  /**
   * @brief A persistent session is put aside on this side: the plugin is not running with it any more, its record stays.
   *
   * The game is the plugin's own to have saved already, move by move; nothing is called after this on this object -- the host deletes it, and resume() creates a new one for the same session, onStarted() again.
   */
  virtual void onSuspended() = 0;

  /** @brief The session is over -- ended by a participant, expired, failed. Nothing is called after this; the host deletes the session. */
  virtual void onEnded( PluginSessionControlPayload::Reason reason ) = 0;

  /**
   * @brief The session's state, as its screen reads it: a QObject of the plugin's, its Q_PROPERTYs the state and its Q_INVOKABLEs what a screen may ask.
   *
   * Lives on Core's thread with the session and never leaves it: the host mirrors its readable properties (each NOTIFY
   * read at the turn's end) into the published session, the screen binds to that mirror as `session`, and
   * `session.invoke( name, args )` calls one of the class's own Q_INVOKABLEs here. A `QObject*` property is not
   * mirrored, nor what `Q_CLASSINFO( "BeeBEEP-NotMirrored", "name ..." )` lists (what moves too often, the console's
   * alone); the console reads the object itself. Owned by the session (typically the session object itself), valid
   * until onEnded()/onSuspended(). nullptr for a session with no screen. **Deliberately not pure**: a headless
   * plugin (the bridge, a test fake) has nothing to show.
   */
  [[nodiscard]] virtual QObject* stateObject() { return nullptr; }
  /**
   * @brief A value from the session's GUI part (PluginGuiLink::sendToSession()), in the order it was sent.
   *
   * **Deliberately not pure**: only a plugin with a GUI part hears one.
   */
  virtual void onGuiPartMessage( const QVariant& value ) { Q_UNUSED( value ) }

  // Mute: the bar BeeBEEP shows on top of every screen while a session of a mode that rings runs offers Mute
  // through these three, and only when canMute() says so. BeeBEEP owns no audio: what muting means is the
  // plugin's. A change made from the plugin's own screen is told back with PluginHostInterface::notifyMutedChanged().
  // **Deliberately not pure**: a session with nothing to mute (a game, the bridge's endpoint) leaves them.

  /** @brief True when this session has something the user may mute (a microphone); the bar shows no Mute otherwise. */
  [[nodiscard]] virtual bool canMute() const { return false; }

  /** @brief Whether it is muted now, as the bar shows it; read again at each notifyMutedChanged(). */
  [[nodiscard]] virtual bool isMuted() const { return false; }

  /** @brief The user muted or unmuted from BeeBEEP's bar; the session need not call notifyMutedChanged() for a change it was asked. */
  virtual void setMuted( bool muted ) { Q_UNUSED( muted ) }

  // Options: the switches a mode declares (PluginMode::sessionOptions) and BeeBEEP's bar shows while the session
  // runs. BeeBEEP never knows what one does: it reads the state here and passes a press on. Every option is off
  // when a session starts. **Deliberately not pure**: most modes declare none.
  /** @brief Whether option_id, one of the mode's PluginMode::sessionOptions, is on in this session now. */
  [[nodiscard]] virtual bool isSessionOptionOn( const QString& option_id ) const
  {
    Q_UNUSED( option_id )
    return false;
  }
  /** @brief The user turned option_id on or off from BeeBEEP's bar (or the console); only an id the mode declares arrives. */
  virtual void setSessionOption( const QString& option_id, bool on ) { Q_UNUSED( option_id ) Q_UNUSED( on ) }

  // **Not the host interface's rule**: this class is implemented by the plugin and called by the host, so a call
  // appended here is read past the end of an older plugin's vtable -- appending keeps nothing safe. Before 6.0.0 it
  // changes freely (every plugin is built in this tree); after, a new session-side call is a separate optional
  // interface the host finds by a cast, never one more slot here.
};

#endif // MM_PLUGINSESSIONINTERFACE_H
