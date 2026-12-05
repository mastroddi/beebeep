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

#ifndef MM_WINDOWSTOASTNOTIFIER_H
#define MM_WINDOWSTOASTNOTIFIER_H

#include "DesktopNotifier.h"

#include <QElapsedTimer>
#include <QStringList>

#include <memory>

class ToastActivator;

/**
 * @class WindowsToastNotifier
 * @brief Windows only: notifications as Windows' own toasts, silent, so the sound is BeeBEEP's beep.
 *
 * Each show() is a toast (WindowsToastXml) asking for no sound, shown
 * under BeeBEEP's AppUserModelID; it carries its own chat and message
 * (ToastLaunchArgument), so **a click reaches the toast's own chat** even
 * after newer ones were shown -- the "last shown wins" limit of
 * QSystemTrayIcon::messageClicked() is gone. Windows reports the click on
 * a thread of its own: it is queued to this object's thread, read as
 * untrusted text there, and emitted as clicked(). That event comes only
 * while the banner is up; **a click in the notification center, or after
 * BeeBEEP quit, comes through the ToastActivator** (setActivator()).
 *
 * **The tray stays the fallback**, chosen before showing: a toast without
 * a Start-menu shortcut carrying our id fails silently, so the
 * installer's shortcut is read at construction and again at a show()
 * once the last reading is older than c_shortcutRecheckMsecs; without it
 * (a portable copy) -- or when Windows refuses the toast -- the
 * notification goes to the fallback DesktopNotifier
 * (SystemTrayController), whose clicked() is relayed as this one's.
 * playsItsOwnSound() answers for the last notification: false for a
 * toast, the fallback's own answer for the balloon.
 *
 * Each toast is kept until Windows reports it clicked, dismissed or
 * failed (its click is reported only while it is kept), at most
 * c_maximumKeptToasts of them; the destructor withdraws their handlers.
 *
 * **A toast is named by its message** (toastTag(), in the group
 * c_toastGroup): withdraw() takes it back from the screen and from the
 * notification center through Windows' history, whether it is still kept
 * or long gone into the center; a toast for the same message shown again
 * replaces the earlier one there.
 */
class WindowsToastNotifier : public DesktopNotifier
{
  Q_OBJECT

public:
  /** @brief How long one reading of the shortcut answers: a shortcut deleted meanwhile costs at most this much of silent toasts. */
  static constexpr qint64 c_shortcutRecheckMsecs = 60000;

  /** @brief The toasts kept for their click at most; older ones are forgotten (a click on one then opens nothing). */
  static constexpr int c_maximumKeptToasts = 100;

  /** @brief How close the same click may come twice and count once: a banner's click comes from the toast and from the activator. */
  static constexpr qint64 c_duplicateClickMsecs = 2000;

  /** @brief The group every toast of a message is shown in: a tag is unique within its group. */
  static constexpr const wchar_t* c_toastGroup = L"messages";

  /** @brief A message's toast tag: its uuid without braces (36 characters, within Windows' 64); empty for none. */
  [[nodiscard]] static QString toastTag( const QUuid& message_uuid );

  /**
   * @param app_user_model_id The id the toasts are shown under; a shortcut must carry it.
   * @param shortcut_paths The shortcuts read for that id (ToastShortcut::installerShortcutPaths(); a test hands its own).
   * @param p_fallback Shows what a toast cannot, e.g. SystemTrayController; may be null (then nothing). Must outlive this object.
   * @param parent Optional QObject parent.
   */
  WindowsToastNotifier( const QString& app_user_model_id, const QStringList& shortcut_paths, DesktopNotifier* p_fallback, QObject* parent = nullptr );
  ~WindowsToastNotifier() override;

  /** @brief A silent toast when our shortcut is there, else the fallback. */
  void show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid ) override;

  /** @brief False after a toast; the fallback's answer after a notification it showed. */
  [[nodiscard]] bool playsItsOwnSound() const noexcept override;

  /** @brief True unless the last notification went to the fallback: a toast plays its default sound when asked. */
  [[nodiscard]] bool canPlaySystemSound() const noexcept override;

  /**
   * @brief True only when our shortcut is there and Windows' own setting for our id lets its toasts through.
   *
   * **Never the fallback's balloon**: Windows files a tray balloon under an
   * id of its own making (`NotifyIconGeneratedAumid_...`), whose switch in
   * Settings is not ours to read -- turned off there, the balloon goes
   * nowhere and nobody can tell. Read at each call: the person may turn
   * the switch at any time. An id Windows has no switch for yet (before
   * its first toast) counts as let through.
   */
  [[nodiscard]] bool reachesThePerson() override;

  /** @brief Takes back the toast of message_uuid -- on the screen or in the notification center -- and tells the fallback. */
  void withdraw( const QUuid& message_uuid ) override;

  /**
   * @brief Takes the toast activator's clicks too: the notification center's, and the one that started BeeBEEP.
   *
   * A click on a banner is reported twice, by the toast and by the
   * activator: the second, the same argument within c_duplicateClickMsecs,
   * is dropped. The clicks it delivered before this call are taken at once.
   * @param p_activator Not owned, must outlive this object; null for none.
   */
  void setActivator( ToastActivator* p_activator );

  /** @brief Whether a shortcut carrying our id was there at the last reading. */
  [[nodiscard]] bool isShortcutFound() const noexcept;

  /** @brief How many toasts are kept for their click -- for the tests. */
  [[nodiscard]] int keptCount() const noexcept;

private:
  /** @brief Rereads the shortcut when the last reading is older than c_shortcutRecheckMsecs. */
  void refreshShortcut();

  /** @brief Hands the notification to the fallback. */
  void showOnFallback( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid );

  /** @brief A kept toast was clicked: forgotten, and its argument handled. On this object's thread. */
  void onToastActivated( quint64 toast_key, const QString& argument );

  /** @brief A click's argument, read as untrusted text, becomes clicked() -- once, however many reported it. */
  void handleClick( const QString& argument );

  /** @brief A kept toast was dismissed or failed: forgotten. On this object's thread. */
  void onToastGone( quint64 toast_key );

  struct Private; // the Windows Runtime objects, kept out of this header
  std::unique_ptr<Private> mp_private;
  DesktopNotifier* mp_fallback;
  bool m_lastWentToFallback{ false };
  QString m_lastClickArgument;
  QElapsedTimer m_sinceLastClick;
};

#endif // MM_WINDOWSTOASTNOTIFIER_H
