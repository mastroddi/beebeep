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


#ifndef MM_PLUGINHOSTINTERFACE_H
#define MM_PLUGINHOSTINTERFACE_H

#include "DeliveryClass.h"
#include "PluginParticipant.h"
#include "PluginParticipantPath.h"
#include "PluginSessionControlPayload.h"
#include "SendPriority.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUuid>
#include <QVariant>

class LiveChannel;
class QLoggingCategory;

/**
 * @class PluginHostInterface
 * @brief What BeeBEEP offers one running session: send to the participants, know how they are reached, notify, end.
 *
 * One instance per session, handed to PluginInterface::createSession()
 * and valid until PluginSessionInterface::onEnded() returns. Qt Core
 * types only. **A session can name only its own participants**: a user
 * outside it does not exist as far as this interface is concerned.
 */
class PluginHostInterface
{
public:
  virtual ~PluginHostInterface() = default;

  /** @brief The session this endpoint serves. */
  [[nodiscard]] virtual QUuid sessionId() const = 0;

  /** @brief The local user's own uuid, so the plugin knows which participant it is. */
  [[nodiscard]] virtual QUuid localUserId() const = 0;

  /** @brief The session's participants, the local user included. */
  [[nodiscard]] virtual QList<PluginParticipant> participants() const = 0;

  /**
   * @brief Sends bytes to every other participant.
   * @param bytes The plugin's own bytes.
   * @param delivery_class How hard to deliver them.
   * @param deadline_msecs For DeliveryClass::Bounded: how long from now the bytes are still worth delivering; ignored otherwise.
   * @param priority For the link's send scheduler: Media and Bulk wait behind chat, Bulk behind Media too (SendPriority).
   * @return The sequence number the bytes carry (from 1, per session): what onDeliveryFailed() names.
   */
  virtual quint32 send( const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs = 0, SendPriority priority = SendPriority::Chat ) = 0;

  /**
   * @brief Sends bytes to one participant only -- a dealt hand, a private answer.
   * @return The sequence number, or 0 for a participant outside the session.
   */
  virtual quint32 sendTo( const QUuid& participant, const QByteArray& bytes, DeliveryClass delivery_class, quint32 deadline_msecs = 0, SendPriority priority = SendPriority::Chat ) = 0;

  /** @brief How participant is reached right now; Kind::None for one outside the session. */
  [[nodiscard]] virtual PluginParticipantPath pathTo( const QUuid& participant ) const = 0;

  /** @brief The session's sealed UDP channel, when its mode asked for one and it is open; nullptr otherwise. */
  [[nodiscard]] virtual LiveChannel* liveChannel() const = 0;

  /** @brief Asks BeeBEEP to notify the user -- a toast, a ring -- through its own notification path, never a window of the plugin's popping up unasked. */
  virtual void notify( const QString& title, const QString& text ) = 0;

  /** @brief Ends the session for everybody, with a reason; onEnded() follows on every side. */
  virtual void end( PluginSessionControlPayload::Reason reason ) = 0;

  /** @brief The settings group this plugin may write under ("Plugins/<id>"): its namespace, nobody else's. */
  [[nodiscard]] virtual QString settingsGroup() const = 0;

  /** @brief The plugin's own logging category ("beebeep.plugins.<id>"), for qCDebug() and friends. */
  [[nodiscard]] virtual const QLoggingCategory& logCategory() const = 0;

  /**
   * @brief Puts a persistent session aside on this side: onSuspended() follows, the user resumes it later.
   *
   * Refused (nothing happens) for a live mode, which cannot be suspended -- a plugin that must stop one calls end(). Asked by
   * an external app's endpoint when its app goes, and by a plugin whose window was closed.
   */
  virtual void suspend() = 0;

  /**
   * @brief While held, incoming data is kept by the host in memory, **unacked**, instead of being handed to onDataReceived().
   *
   * Released, it is handed over in arrival order and acked as usual. For a session that cannot take data yet -- the bridge's
   * endpoint until its app connected: nothing is acked before the app has it, so each delivery class keeps its own truth (a
   * Durable comes again from its sender, a Bounded fails there at its deadline). Bounded by [Plugins] bridgeBacklogMax per
   * session, the oldest dropped; a repeat of a held sequence is kept once.
   */
  virtual void setDataHeld( bool held ) = 0;

  /**
   * @brief One of the plugin's own settings, by key inside settingsGroup(): the administrator's rc file first, then the user's settings, else default_value.
   *
   * The administrator's `[Plugins/<id>]` section of `beebeep.rc` wins, as every rc number does; then the user's own file,
   * in the same group. A plugin has no way to reach either file by itself (BeeBEEP's settings are not the process's
   * default QSettings), so this is its one read; setSetting() is its one write.
   */
  [[nodiscard]] virtual QVariant setting( const QString& key, const QVariant& default_value ) const = 0;

  /** @brief The session's mute changed by the plugin's own doing (its screen, a device): BeeBEEP reads PluginSessionInterface::isMuted() again and its bar follows. */
  virtual void notifyMutedChanged() = 0;

  /**
   * @brief Remembers one of the plugin's own settings, by key inside settingsGroup(), in the user's settings file.
   *
   * **Only the user's file, only the plugin's group**: an administrator's `[Plugins/<id>]` value for the same key still wins
   * at the next setting(), and nothing outside the group can be reached. For what a plugin learns by itself and must not
   * learn again at every session -- the call's buffer that worked for one audio device -- never for a choice the user did
   * not make: that one the plugin asks for on its own screen first.
   */
  virtual void setSetting( const QString& key, const QVariant& value ) = 0;
  /**
   * @brief Who opened the session -- the participant whose invitation the others accepted (a participant; the local user when it was this side).
   *
   * For a mode that is not the same on both sides: the screen share's inviter is the one who shares, the others watch;
   * a game may give the inviter the first move. Fixed for the session's whole life.
   */
  [[nodiscard]] virtual QUuid inviterId() const = 0;
  /**
   * @brief Hands value to the session's GUI part (PluginInterface::createGuiPart()), queued to the GUI thread, in the order sent.
   *
   * Opaque to BeeBEEP and not published: the path for bulk data (a frame) that must not wait for the state's
   * publication. Dropped when the session has no GUI part. **A value crosses threads**: only what is safe to copy
   * between them (an implicitly shared Qt value; a pointer the plugin guards itself).
   */
  virtual void sendToGuiPart( const QVariant& value ) = 0;
  /**
   * @brief Whether an interface beside Core makes GUI parts (PluginInterface::createGuiPart()) for the sessions that start here.
   *
   * False in a headless instance (`--no-gui`) and in the relay: a session that needs its GUI part (a capture on the
   * GUI thread) knows at once that none will come, instead of waiting for it.
   */
  [[nodiscard]] virtual bool makesGuiParts() const = 0;
  /**
   * @brief The person's chosen microphone (input) or speaker, as its QAudioDevice::id(); empty for the system's default.
   *
   * BeeBEEP's own choice, one for every sound it makes (Settings >
   * Preferences > Calls and voice messages; the voice notes and the ring
   * follow it too), read now -- a plugin asks again when its screen says the
   * choice changed. An id may name a device that is not connected: the
   * plugin opens the system's default meanwhile. Empty in the relay and on
   * a phone, where the system routes the voice.
   *
   * **Appended last, the IID unchanged**: only BeeBEEP implements this
   * interface, so a plugin built against the header before it never calls
   * this slot and opens the system's default, as it always did.
   */
  [[nodiscard]] virtual QByteArray chosenAudioDeviceId( bool input ) const = 0;

  /**
   * @brief The plugin gave up waiting for one of its threads and left it running (a device that never answered).
   *
   * BeeBEEP counts it for the whole process: a process with such a thread ends without destroying its statics, which
   * could crash under a thread still inside a device. Call it once per thread left; any thread.
   *
   * **Appended last, the IID unchanged**: only BeeBEEP implements this interface, so a plugin built against the header
   * before it never calls this slot.
   */
  virtual void noteThreadLeftRunning() = 0;

  // **New calls go here, at the end**: the host implements this class and the plugin calls it, so a plugin built
  // against an older header uses only the slots it knew.
};

#endif // MM_PLUGINHOSTINTERFACE_H
