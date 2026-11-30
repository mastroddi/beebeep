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

#ifndef MM_PLATFORMQUICKSTYLE_H
#define MM_PLATFORMQUICKSTYLE_H

#include <QString>

#include <optional>

/**
 * @brief The Qt Quick Controls style BeeBEEP runs on this platform.
 *
 * Material on Android, iOS on iOS, FluentWinUI3 on Windows, Fusion
 * everywhere else, macOS included.
 *
 * **Deliberately one place for the application and its tests**: the ui test
 * runner applies the same style, so the controls it checks are the ones that
 * ship -- left to itself, Qt would pick another default (`Windows` on
 * Windows).
 */
[[nodiscard]] QString platformQuickStyleName();

/**
 * @brief The style applyPlatformQuickStyle() sets: platformQuickStyleName(), or none when `QT_QUICK_CONTROLS_STYLE` names one.
 *
 * **Deliberately the environment first**: `QT_QUICK_CONTROLS_STYLE`, set and
 * not blank, leaves the choice to Qt, which reads it -- to try another style,
 * or compare one with the platform's, without a rebuild. Without it (as for
 * every person using BeeBEEP) the platform's style is set, as always; the
 * ui test runner follows the same rule, so its suites can run under the
 * style being tried.
 */
[[nodiscard]] std::optional<QString> quickStyleToApply();

/**
 * @brief Sets quickStyleToApply() as the process's Quick Controls style, if any, and logs which style runs and why.
 *
 * Call it once, after the application object exists (Qt reads a `-style`
 * argument and the environment then) and before the first QML engine loads
 * a control: the style is fixed for the life of the process, never
 * swappable at runtime.
 */
void applyPlatformQuickStyle();

#endif // MM_PLATFORMQUICKSTYLE_H
