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

#ifndef MM_WHEELSCROLLER_H
#define MM_WHEELSCROLLER_H

#include <QObject>
#include <QPointer>

class QQuickFlickable;
class QWheelEvent;

/**
 * @class WheelScroller
 * @brief Makes a mouse wheel scroll as far when turned fast as when turned slowly, in every list and page.
 *
 * Qt Quick moves a Flickable (a ListView, a GridView and a ScrollView's
 * content are ones) by so many pixels for each notch, in 300 ms, starting
 * from where the content is at that moment: a notch that comes before the
 * previous one has ended throws away what was left of it, so ten quick
 * notches went a quarter of the way of ten slow ones. A list with rows of
 * different height lost a part even when turned slowly: Qt ends a wheel's
 * movement as soon as the estimated height of the content changes.
 *
 * Here the place the wheel is taking the content to is kept, each notch is
 * added to it, and the movement restarts toward the new place. The distance
 * of one notch, its 300 ms and its easing are Qt's own, the system's lines
 * per notch included; the place never goes past the content's ends and is
 * brought back inside when the ends move. Anything else that moves the
 * content -- a drag, the scroll bar, the keyboard, a jump to a row -- ends
 * the movement as it ends Qt's, and the next notch starts from there.
 *
 * **The one place** for every scroller: an application event filter, not a
 * handler in each list, which every new list, popup and plugin would have
 * to remember. It acts where Qt would: on the Flickable the window has
 * chosen for the event, so a WheelHandler above it, a modal layer and
 * nested lists keep their say.
 * **Deliberately the Flickable's own movement**, on its own timeline, and
 * not an animation of contentY: each write of contentY ends the movement,
 * and the screens read moving and movementEnded to load older messages, to
 * follow the newest and to mark what was read.
 * **Deliberately left to Qt**: a touchpad's pixel deltas, the horizontal
 * wheel, a wheel at the end of a resting list (it goes to the list around
 * it), a list that snaps to its rows.
 * For computers: a phone has no wheel, and its lists stay Qt's alone.
 */
class WheelScroller : public QObject
{
  Q_OBJECT

public:
  /** @brief A filter to install on the application with QCoreApplication::installEventFilter(). */
  explicit WheelScroller( QObject* parent = nullptr );

protected:
  bool eventFilter( QObject* watched, QEvent* event ) override;

private:
  /** @brief One event of the wheel over flickable; false leaves it to Qt. */
  [[nodiscard]] bool scroll( QQuickFlickable& flickable, const QWheelEvent& event );
  /** @brief Keeps flickable as the one the wheel is moving, until its movement ends. */
  void follow( QQuickFlickable& flickable );
  void release();
  /** @brief Sets the target to asked, or to the content's end if asked is past it; true when the target has changed. */
  bool aimAt( qreal asked );
  /**
   * @brief The content has grown or shrunk while it moves.
   *
   * The target comes back inside the ends, or goes on toward what the wheel
   * asked for: a list only estimates where its end is while the last rows
   * are not laid out, and stopped at the estimate a conversation came to
   * rest a few pixels above its newest message.
   */
  void onEndsMoved();
  /**
   * @brief The flickable is at rest: at the target, or stopped on its way there.
   *
   * A list from the bottom to the top writes its contentY whenever it is
   * moved or resized, to keep its lower edge still, and that ends the
   * movement: in a conversation, whose "Mark all as read" bar appears at the
   * first notch, every notch turned before the bar was laid out was lost.
   * Stopped so, the movement goes on from onGeometryChanged(), which comes in
   * the same call; stopped by anything else, it is over.
   */
  void onMovementEnded();
  void onGeometryChanged();
  /** @brief Starts, or starts again, the flickable's movement toward the target. */
  void moveToTarget();

private:
  QPointer<QQuickFlickable> mp_flickable; ///< The one being moved by the wheel; null when none is.
  qreal m_target = 0.0;                   ///< The contentY the wheel is taking it to.
  qreal m_beyond = 0.0;                   ///< How much further than the content's end it was asked to go, for when the end moves.
  qreal m_place = 0.0;                    ///< The target in whole pixels: where the movement under way ends.
  qreal m_height = 0.0;                   ///< The flickable's height when last looked at.
  qreal m_lowerEdge = 0.0;                ///< The content at the view's lower edge when the movement was interrupted.
  bool m_isInterrupted = false;           ///< Stopped before its place, until the next event says whether by a change of geometry.
};

#endif // MM_WHEELSCROLLER_H
