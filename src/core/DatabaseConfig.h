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

#ifndef MM_DATABASECONFIG_H
#define MM_DATABASECONFIG_H

/**
 * @struct DatabaseConfig
 * @brief The tunable numbers of the message database: how long an undelivered copy waits, how its writes are committed.
 *
 * Read from `[Scaling]` by DatabaseConfigStore, like every other number of
 * the scaling code -- never a literal.
 */
struct DatabaseConfig
{
  /**
   * An own message's copy still undelivered (Pending or Sent) this many of
   * this installation's active days after it began waiting is given up:
   * Failed, out of the outbox. A Delivered copy stops being waited for
   * (its read). Counted in active days, never calendar days. 0: never.
   */
  int queuedCopyMaxActiveDays{ 30 };

  /**
   * The mark of a received message deleted here is forgotten this many of
   * this installation's active days later: until then a copy its sender
   * sends again is acknowledged and not shown. 0: never forgotten.
   */
  int deletedMessageMarkActiveDays{ 365 };

  /**
   * The messages one batch of a sweep by the rule "Auto-delete messages" judges
   * at most: each batch is a task of its own, so a page asked for or a
   * message received passes between two of them. 500 hold the thread
   * under 50 ms, 1000 up to 64 (100,000 messages, NVMe).
   */
  int keepMessagesBatchRows{ 500 };

  /**
   * How many ms a quit gives to deleting the messages kept until BeeBEEP
   * closes: the rest goes at the next start, before anything is shown.
   */
  int keepMessagesAtQuitMsecs{ 2000 };

  /**
   * 1: the writes queued for the database thread are committed together,
   * one transaction (one fsync) per drain of the queue, each outcome told
   * only after its commit. 0: one commit per write. Never fewer fsyncs
   * by a weaker `synchronous`: the same guarantee, paid once per drain.
   */
  int databaseBatchWrites{ 1 };

  /** The most writes one transaction of the drain holds; more wait for the next one, so a long queue never holds the thread in one commit. */
  int databaseBatchMaxWrites{ 500 };

  /**
   * 1: `PRAGMA synchronous=NORMAL` instead of what the database opened
   * with -- a measurement's switch only, refused by a Release build: a
   * power cut could then lose a message whose delivery was acknowledged.
   */
  int databaseSynchronousNormal{ 0 };
  /**
   * The database thread's work that reaches this many ms is logged
   * (DatabaseTaskRunner, at debug level): a task with its wait for the
   * writes before it and its own run, a batch of the write lane, a cache
   * task. 0: all of it -- the measurements' setting, which then read the
   * longest off the log.
   */
  int databaseSlowTaskLogMsecs{ 1000 };

  /**
   * A delete task (a conversation, a message, a 5.x archive, a voice
   * note, the start's vault sweep) that takes this many ms is written at
   * Info (DeleteTaskLog), with its rows, pages freed, the switch and the
   * WAL before, at its peak and after; one that frees 1,024 pages is
   * written whatever its time. 0: every delete -- a tester's setting.
   */
  int deleteLogMsecs{ 100 };

  /**
   * Under low disk, the user's own messages held in memory at most: they have no other copy and are never pushed out
   * by anyone else's; past this many their oldest goes, said in the log and on the low-disk banner.
   */
  int lowDiskHoldOwnMax{ 5000 };

  /**
   * ...and each sender's incoming messages held at most: past it that sender's oldest goes, never anyone else's. An
   * incoming message lost there comes back: its sender has no receipt for it and sends it again.
   */
  int lowDiskHoldPerSender{ 50 };
};

#endif // MM_DATABASECONFIG_H
