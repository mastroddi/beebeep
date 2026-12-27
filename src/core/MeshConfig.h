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


#ifndef MM_MESHCONFIG_H
#define MM_MESHCONFIG_H

#include <QMetaType>

/**
 * @struct MeshConfig
 * @brief The tunable numbers of the compact codec's links: the reassembler, Bluetooth one hop and the Bluetooth mesh.
 *
 * The same four paths as the other parameter families: MeshConfigStore
 * names them, the `[Scaling]` section, `--param=<name>=<value>` and the
 * console's `set_parameter` set them, and `network_stats` reports them.
 * Core holds them; each class reads its own at the next packet, the next
 * rotation or the next link.
 *
 * **Deliberately bare camelCase fields named as the parameters**: a plain
 * data holder with no invariant of its own, whose three prefixes say which
 * part each number belongs to.
 */
struct MeshConfig
{
  // The codec's reassembler (CompactReassembler), on every narrow link
  int compactReassemblyMsecs{ 600000 };  /**< A fragmented message's pieces wait this long from the first one; a resent message completes from whatever arrived meanwhile. */
  int compactReassemblyGroups{ 32 };     /**< Fragmented messages waiting at once, the oldest dropped first: a hostile sender holds no more than this. */

  // Bluetooth one hop
  int bluetoothBeaconRotateSecs{ 900 };  /**< The beacon id on the air and the presence that binds it are renewed this often. */
  int bluetoothMetRotateSecs{ 20 };      /**< ...and once this long after a meeting over Bluetooth with somebody who may recognise this device and has no slot yet: whoever else is met meanwhile shares that rotation. Under bluetoothIdleLinkSecs, so the slot is there when their link falls silent. */
  int bluetoothNearbyLeaseSecs{ 30 };    /**< A contact heard one hop away (an advertisement, a presence read) stays near this long after it was last heard. */
  int bluetoothScanOnMsecs{ 5000 };      /**< With links up and no recent traffic the scan runs this long... */
  int bluetoothScanOffMsecs{ 10000 };    /**< ...then rests this long; 0 scans without rest. */
  int bluetoothScanBusyLinks{ 2 };       /**< With this many links or fewer the scan runs without rest. */
  int bluetoothScanTrafficSecs{ 10 };    /**< ...and so it does for this long after the last traffic. */
  int bluetoothScanPowerSavePercent{ 33 }; /**< Saving power, the scan keeps this share of the time it would have. */
  int bluetoothMaxLinks{ 6 };            /**< GATT links at once, mesh and Message together. */
  int bluetoothMeshLinks{ 4 };           /**< ...of which links with no Message connection, kept for the mesh alone, dialed or accepted: the rest is left for reads and contacts. */
  int bluetoothRssiGateDbm{ -90 };       /**< A device heard weaker than this is not dialed. */
  int bluetoothReadIntervalMsecs{ 500 }; /**< At most one dial to read a presence this often... */
  int bluetoothReadTimeoutMsecs{ 8000 }; /**< ...each given up after this long; so are a contact's dial and a start on a kept link nobody answers. */
  int bluetoothRidesSharedLinks{ 1 };   /**< 1: where the platform ends an LE connection once this side's last GATT client on it closes (Android), a central link this side no longer needs rides the same device's link that carries something instead of closing; 0: it closes, as before -- to measure the difference, or to turn it off where a platform misbehaves. */
  int bluetoothReadVerdictHoldMsecs{ 1000 }; /**< A read's link, recognised as a contact's outside a search, is held this long for Core's dial (IK on that link, no second connect); none comes, it closes. Short: on the other side it is an accepted link, which holds that side's own dials. 0 closes it at the verdict. */
  int bluetoothSearchReadMsecs{ 2000 }; /**< A search reads the presence of a device with no beacon id on the link it dialed, before any handshake, and waits this long for the answer; none comes, it meets the device as a stranger on that link. Short: a search lasts half a minute, and the read of a link that works is a fraction of a second. */
  int bluetoothReadQueue{ 100 };         /**< Devices waiting for that dial, the weakest dropped first. */
  int bluetoothBeaconMapEntries{ 1000 }; /**< Beacon ids remembered (contacts' and strangers'), the least recently heard dropped first. */
  int bluetoothIdleLinkSecs{ 60 };       /**< A Message link opened for traffic closes after this silence. */
  int bluetoothAcceptedMeshLinkSecs{ 900 }; /**< A link this side accepted and keeps for the mesh alone closes after this long, and the device advertises again: a neighbour dialing for the mesh drops its own link at each rotation anyway. **The real bound**: a device that connects and only listens can no longer hold the one peripheral link. */
  int bluetoothAcceptedMeshIdleSecs{ 180 };  /**< ...and sooner when no frame the router takes as new comes on it this long: three of an honest neighbour's own presence floods (meshPresenceSecs), so a quiet one is never closed. */
  int bluetoothWriteWithResponse{ 0 };   /**< 0: without response, every write handed to the stack at once, in order (nothing confirms it; a loss on an encrypted link is caught by the receiver, which closes it); 1: with response, one write at a time, each confirmed. The same BluetoothGattWriteQueue either way. **Deliberately 0**: measured on a voice note, without response carried about 85 KB/s and with response about 6 KB/s, both whole. */
  int bluetoothWriteTimeoutMsecs{ 3500 }; /**< A central's write neither confirmed nor refused this long is taken as lost (BluetoothGattWriteQueue): just over Qt's own 3 s on Android, after which it says nothing. */
  int bluetoothNotifyBurst{ 12 };        /**< Where the platform drops notifications that come too fast (Android, which took 27): how many this peripheral may send at once after a rest... */
  int bluetoothNotifyPerSecond{ 45 };    /**< ...and how many a second from then on (BluetoothNotifyPacer), about half of what the radio carried there; 0: all at once, as before -- to measure the difference. */
  int bluetoothAdapterPollMsecs{ 3000 }; /**< While the adapter is off, or the search reports a problem, its state is read again this often (BluetoothAdapterWatch). */
  int bluetoothAdapterAbsentPollSecs{ 60 }; /**< On a machine with no Bluetooth adapter, whether one has appeared is asked this often (BluetoothAdapterWatch). */
  int bluetoothStalledFrameSecs{ 10 };  /**< On an encrypted Bluetooth link, a frame begun that gets no byte this long closes the connection (BluetoothConnectionSocketConfig::stalledFrameMsecs); 0 never. Below the 21 s pong timeout, which ends a silent link anyway. */
  int bluetoothScanSilenceSecs{ 60 };   /**< A scan listening this long, its windows added up, without hearing any device is taken as dead and started again (SmartBluetoothScanWatchdog); 0 never. */
  int lanFromBluetoothRetrySecs{ 600 }; /**< A LAN endpoint a Bluetooth peer sent, dialed in vain, is not dialed again for this long (SmartLanFromBluetooth). */
  int bluetoothPhotoLongestSide{ 1080 }; /**< A photo sent over Bluetooth is reduced to this longest side (SmartAttachmentQuality)... */
  int bluetoothPhotoSmallestSide{ 800 }; /**< ...down to this one only when not even the lowest quality fits at that side... */
  int bluetoothPhotoTargetBytes{ 150000 }; /**< ...to fit in this many bytes, about 30 s on the air. */
  int voiceNoteBluetoothBitrateBps{ 16000 }; /**< A voice note to a recipient reached over Bluetooth only is recorded at this rate at most (SmartVoiceNoteRate). */

  // The Bluetooth mesh (CompactMeshRouter, CompactOutbox)
  int meshHopLimit{ 7 };                 /**< Relays left written on a text or an ack (the hop byte counts relays after the sender's own radio: 0 reaches its neighbours only); a frame claiming more is read as this. */
  int meshPresenceHopLimit{ 3 };         /**< Relays left written on a presence: flooded by everybody every minute, it goes less far. */
  int meshPublicBeepHopLimit{ 3 };       /**< Relays a person's public beep gets after its sender's radio, written and relayed (a frame claiming more is read as this): the square is local. At most meshHopLimit. */
  int meshSosHopLimit{ 7 };              /**< Relays a call for help (PublicUrgent) gets after its sender's radio: help goes far. At most meshHopLimit. */
  int meshPublicHopLimit{ 1 };           /**< Relays a venue's announcement gets after the venue's radio, and any public content this build does not know: its neighbours hear it, theirs get one relay -- the people walking past. At most meshHopLimit. */
  int publicFreshnessSecs{ 900 };        /**< A public packet older than this by its signed sent time is dropped at every hop, while this node's clock is trusted: a recorded "help!" played again an hour later dies at the first honest relay. **The square's one time**: its store keeps a BEEP exactly this long, so nothing kept is pushed only to be dropped as stale. Equal to the key's rotation by choice, its own number all the same: a shorter rotation must not shorten the history unknowingly. */
  int publicNotifyMaxAgeSecs{ 60 };      /**< A public BEEP older than this by its signed sent time raises no notification and no sound, only the unread count: the square's history is read, never announced. Without a trusted clock its age is unknown and it is taken as live. */
  int publicFutureSlackSecs{ 120 };      /**< ...and one ahead of this node's clock by more than this. */
  int publicAnnouncementBurst{ 2 };      /**< A venue's announcements heard at once, by the key that signs them, at every relay and receiver... */
  int publicAnnouncementRefillSecs{ 300 }; /**< ...and one more every this long: past it, dropped whole. */
  int publicAnnouncementSenders{ 256 };  /**< Venues whose buckets are kept at once: past it the least recently heard is forgotten (and starts full if heard again). */
  int meshPublicLinkSharePercent{ 25 };  /**< Of one link's relay share (meshPendingLinkRelays), what its public packets may hold: under load the square thins and a private text still gets through. */
  int meshSeenEntries{ 1000 };           /**< The deduplication set: this many packets... */
  int meshSeenSecs{ 300 };               /**< ...each kept this long, the oldest dropped first. */
  int meshRelayJitterMinMsecs{ 10 };     /**< A relay leaves after a random delay from this... */
  int meshRelayJitterMaxMsecs{ 220 };    /**< ...to this, both included. */
  int meshEphemeralJitterMaxMsecs{ 40 }; /**< An ephemeral or urgent packet's relay leaves between meshRelayJitterMinMsecs and this: soon, yet never every neighbour at once. */
  int meshStoreBytes{ 11648 };           /**< Sealed packets and pieces a relay keeps for links that come later, their frames' bytes in all: 64 of the 182 this build writes; 0 keeps none. **Deliberately bytes, not packets**: a relay carries frames up to 508 bytes, and a count would let a later build's large ones push 2.8 times the air at every link that comes up. */
  int meshStoreSecs{ 1800 };             /**< ...each kept this long. */
  int meshStoreLinkPercent{ 50 };        /**< ...and one link's packets (this node's own count as one link) hold at most this share of those bytes, never less than the one being stored: past it, that link's oldest goes. */
  int meshPublicStoreBytes{ 12168 };     /**< The square's store, apart from the Sealed one: public BEEPs a relay keeps, each for publicFreshnessSecs, to serve a neighbour that asks (its link's LinkSquareHave). 24 BEEPs of 507 bytes, about 37 of the usual 325: a quarter of an hour of a lively room. Shared per link by meshStoreLinkPercent; 0 keeps none. */
  int meshPublicPushPercent{ 25 };       /**< What the square's history served past the Sealed push's unused budget may take of meshLinkBytesPerSec, one frame at a time: 91 B/s at the defaults, under the receiver's refill beside a lively square's 205. */
  int meshSquareHistoryBeeps{ 10 };     /**< The earlier BEEPs of the square one person takes and hands on over Bluetooth, the same number both ways: at most this many served to this node within publicFreshnessSecs over every link (past it a served frame is refused before the bucket), and at most this many newest it lacks served in answer to a neighbour's Have. 0: no Have written and none answered. The person's `[Privacy] EarlierBeepsOverBluetooth` (None, 5, 10, 20); set here, the administrator locks it. */
  int meshLinkBytesBurst{ 17472 };       /**< The bytes one mesh link may bring at once before its rate holds it (CompactMeshRouter's per-link bucket, the first thing a frame meets): 96 of the 182-byte frames this build writes, a store push of 64 and a presence round. Past it a frame is dropped whole -- not delivered, not remembered, not relayed. **Deliberately bytes, not frames**: a public packet is written whole up to 508, about three of today's frames on the air. */
  int meshLinkSealedReservePercent{ 10 }; /**< Of meshLinkBytesBurst, what a link's bucket keeps from Public packets: one is refused while taking it would leave less, so a sender flooding the square on its own link cannot spend the bytes a Sealed text it relays needs. Sealed and every other kind spend the whole bucket. */
  int meshLinkHistoryFloorPercent{ 50 }; /**< ...and what it keeps from a served history frame, never under the reserve: the band between is live Public's alone, so the history a newcomer is served cannot cost a live BEEP over the link's rate. */
  int meshLinkBytesPerSec{ 364 };        /**< ...refilled at this many bytes a second: two 182-byte frames, about the whole mesh's flood rate crossing one link, and under the 2.3 fresh keys a second the long seen memory takes, so two hostile links cannot empty it faster than time. */
  int meshPendingLinkRelays{ 16 };       /**< Relays waiting at once for packets from one link, each counted in 182-byte frames (a 508-byte one is three): past it, a packet from that link is delivered, not relayed. */
  int meshUrgentLinkRelays{ 4 };         /**< ...of which this many urgent ones go first; one link's further urgent packets wait in line with the others. */
  int meshPresenceSecs{ 60 };            /**< This node's presence is flooded again this often, and at each rotation. */
  int meshPresenceValiditySecs{ 180 };   /**< The validity this node's presence carries: a missed re-flood does not drop a contact. */
  int meshPresenceValidityMaxSecs{ 3600 }; /**< A contact's presence is believed at most this long, whatever validity it carries: our bound, never the sender's. **Deliberately apart from meshPresenceValiditySecs**: a later build that floods less often writes a longer validity, and a phone bounding it by its own 180 s would see that contact blink. */
  int meshAckDelayMsecs{ 2000 };         /**< Acks to one contact wait this long to leave in one packet... */
  int meshAckMaxIds{ 32 };               /**< ...and this many ids leave at once, in one ack: at most CompactAckQueue::c_maxIdsPerAck, one packet on every link. */
  int meshOutboxSecs{ 86400 };           /**< A message waits for its ack this long from when it was queued... */
  int meshOutboxAttempts{ 8 };           /**< ...and is sent at most this many times. */
  int meshBeepBurst{ 3 };                /**< Beeps flooded over the mesh at once (SmartMeshBeep)... */
  int meshBeepRefillSecs{ 20 };          /**< ...and one more every this long. */
};

Q_DECLARE_METATYPE( MeshConfig )

#endif // MM_MESHCONFIG_H
