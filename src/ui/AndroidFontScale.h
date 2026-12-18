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

#ifndef MM_ANDROIDFONTSCALE_H
#define MM_ANDROIDFONTSCALE_H

#include <functional>

/**
 * @brief Android's font scale, Settings > Display > Font size, as the system's text size ThemeController starts from.
 *
 * Qt for Android takes its default font from the Android style it extracts
 * once and keeps (cached by screen density and dark mode only): a pixel
 * size frozen at whatever font scale the extraction met, never followed
 * after, and with no point size, which every text size BeeBEEP derives is
 * counted in. Here the size is, in points, the size Android draws a
 * native app's body text at now, handed to ThemeController
 * (setSystemPointSizeSource()), the one writer of the application's font:
 * the theme's sizes, and the font, follow the scale with it.
 *
 * **Deliberately a fixed body size, not Qt's own**: Qt's is the frozen one
 * -- the same at every scale once extracted, or already scaled when the
 * first run met a large scale. Android's body text, 14 sp, is the size
 * Qt's style and Material's controls give at the normal scale.
 *
 * **Deliberately Android's own conversion, not size x fontScale**: since
 * Android 14 the scale is not linear above about 1.3 -- a large text grows
 * less than a small one -- and a native app gets that through
 * `TypedValue.applyDimension( COMPLEX_UNIT_SP, ... )`. The same call here
 * keeps BeeBEEP's text as large as the other apps' at every size, and is
 * the plain multiplication on the Android versions before it.
 *
 * **Deliberately read again when the application comes back to the
 * front**: the activity declares fontScale among the configuration changes
 * it handles itself, so a new size chosen in Android's settings restarts
 * nothing, and BeeBEEP is not on screen while it is chosen.
 *
 * Off Android the conversion is the identity and nothing calls update().
 */
class AndroidFontScale
{
public:
  /** The size a native app's text of @p dp density-independent pixels is drawn at now, in the same unit. */
  using ScaledSizeFunction = std::function<double( double dp )>;
  /** Android's body text, in sp: the size every scale is applied to. */
  static constexpr double c_bodySp = 14;

  /** @brief @p scaled_size replaces the system's conversion (tests). */
  explicit AndroidFontScale( ScaledSizeFunction scaled_size = {} );
  /** @brief Asks the system the size of its body text now; true when pointSize() changed. */
  bool update();
  [[nodiscard]] double scale() const noexcept { return m_scale; }
  /** @brief The size of Android's body text at the last update(), in points; 0 before the first. */
  [[nodiscard]] double pointSize() const noexcept { return m_pointSize; }

private:
  ScaledSizeFunction m_scaledSize;
  double m_scale{ 1 };
  double m_pointSize{ 0 };
};

#endif // MM_ANDROIDFONTSCALE_H
