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

#ifndef MM_PLUGININVOKERESULT_H
#define MM_PLUGININVOKERESULT_H

#include <QMetaType>
#include <QString>
#include <QVariant>

/**
 * @struct PluginInvokeResult
 * @brief What PluginHost::invokeSessionMethod() did: the method's return value, or why nothing was called.
 *
 * A refusal (ok false) means the method was never called: no such
 * invokable on the session's state object, the wrong number of
 * arguments, an argument that does not convert, or no session running.
 */
struct PluginInvokeResult
{
  bool ok{ false };
  QVariant value;  /**< The method's return value; invalid for a void method or a refusal. */
  QString refusal; /**< Why nothing was called, in English for the log and the console; empty when ok. */
};

Q_DECLARE_METATYPE( PluginInvokeResult )

#endif // MM_PLUGININVOKERESULT_H
