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

#ifndef MM_MINIAPPIMAGECONTROLLER_H
#define MM_MINIAPPIMAGECONTROLLER_H

#include <QHash>
#include <QImage>
#include <QObject>
#include <QString>
#include <QUuid>

class CoreClient;
class ScreenshotTaker;

/**
 * @class MiniAppImageController
 * @brief An image a mini-app's page shares, from its session to a chat's composer (context property `miniAppImages`).
 *
 * The session on Core's side holds the page's bytes and says so
 * (MiniAppSession::imageOffer()); this takes them, has them judged and
 * drawn anew off the interface's thread (SharedImage), and says
 * imageReady(). The Shell then finds the chat -- the one the Mini App was
 * opened from, or the one the person picks -- and its conversation takes
 * the picture (putInChat()): held in memory as a pasted one, waiting in the
 * strip for the person's Send. **Nothing here sends.**
 *
 * **The page hears one answer**: taken, once the picture is held for that
 * conversation; not taken, for the person's no (decline()) and for every
 * refusal that is not the page's own, with no reason; or its own mistake.
 *
 * **One at a time for each session, and never one whose page is gone**: the
 * session withdraws its offer, and imageWithdrawn() takes the question off
 * the screen. A picture already in a strip stays: it is the person's.
 */
class MiniAppImageController : public QObject
{
  Q_OBJECT
public:
  /**
   * @param client The interface's door to Core.
   * @param taker Holds a picture for a conversation's strip.
   * @param parent Optional QObject parent.
   */
  MiniAppImageController( CoreClient& client, ScreenshotTaker& taker, QObject* parent = nullptr );

  /** @brief True from imageReady() until putInChat(), decline() or imageWithdrawn(): session_id's image waits for a chat. */
  Q_INVOKABLE [[nodiscard]] bool isWaiting( const QString& session_id ) const;
  /** @brief Has session_id's image held for conversation, whose strip takes it as a pasted one (ScreenshotTaker::held()); nothing when none waits. */
  Q_INVOKABLE void putInChat( const QString& session_id, QObject* conversation );
  /** @brief The person's or the administrator's no to session_id's image: let go, the page told only that it was not taken. Nothing when none waits. */
  Q_INVOKABLE void decline( const QString& session_id );

signals:
  /** @brief session_id's page shared a picture: a chat is to be found for it. */
  void imageReady( const QString& session_id );
  /** @brief session_id's page is gone before a chat was found: nothing to ask any more. */
  void imageWithdrawn( const QString& session_id );

private:
  /** An image on its way, by session. */
  struct Offer
  {
    int number{ 0 };
    QImage picture;    ///< Null until judged, and again once held.
    QString heldToken; ///< Being held for a conversation.
    bool answered{ false };
  };

  /** @brief Reads every running session's offer as published: takes a new one, forgets one withdrawn. */
  void readOffers();
  void takeBytes( const QUuid& session_id, int number );
  void judge( const QUuid& session_id, int number, const QByteArray& bytes );
  /** @brief Tells the session's page, once. */
  void answer( const QUuid& session_id, bool taken, const QString& refusal = QString() );
  /** @brief The taker holds or let go a picture: whoever's being held is answered. */
  void readHeld();
  /** @brief The offer number of session_id while it is still the one waiting; null otherwise. */
  [[nodiscard]] Offer* findOffer( const QUuid& session_id, int number );

  CoreClient& m_client;
  ScreenshotTaker& m_taker;
  QHash<QUuid, Offer> m_offers;
};

#endif // MM_MINIAPPIMAGECONTROLLER_H
