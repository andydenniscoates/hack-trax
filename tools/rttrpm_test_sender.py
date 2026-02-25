#!/usr/bin/env python3
"""
RTTrPM Diagnostic Sender - systematically tests different packet formats with d3.

Sends a sequence of test phases. Watch d3 during each phase to see which one
stops producing the format error.

Usage:
    python rttrpm_test_sender.py --ip 238.210.10.1 --port 24002
"""

import socket
import struct
import time
import argparse


def build_heartbeat(pkt_size_value, context=1, pkt_id=0):
    """Phase 1: Heartbeat - just the 18-byte RTTrP header, 0 modules."""
    header = struct.pack("!H", 0x4154)          # IntSig (BE)
    header += struct.pack("!H", 0x4334)         # FltSig (RTTrPM)
    header += struct.pack("!H", 0x0002)         # Version 2
    header += struct.pack("!I", pkt_id)         # PacketID
    header += struct.pack("!B", 0x00)           # Format = Raw
    header += struct.pack("!H", pkt_size_value) # Packet size
    header += struct.pack("!I", context)        # Context
    header += struct.pack("!B", 0)              # NumMods = 0
    return header


def build_minimal_trackable(pkt_size_mode, mod_size_mode, context=1, pkt_id=0):
    """Phases 2+: 1 Trackable (0x51) with 1 Centroid.

    pkt_size_mode: 'total', 'payload', 'after_sig'
    mod_size_mode: 'inclusive', 'after_type', 'content_only'
    """
    # --- Centroid sub-module ---
    centroid_content = struct.pack("!H", 0)     # Latency
    centroid_content += struct.pack("!d", 1.0)  # X
    centroid_content += struct.pack("!d", 0.1)  # Y
    centroid_content += struct.pack("!d", 0.5)  # Z
    # content = latency(2) + xyz(24) = 26 bytes

    if mod_size_mode == 'inclusive':
        cent_size = 1 + 2 + len(centroid_content)   # 29 (type+size+content)
    elif mod_size_mode == 'after_type':
        cent_size = 2 + len(centroid_content)        # 28 (size+content)
    elif mod_size_mode == 'content_only':
        cent_size = len(centroid_content)             # 26 (content only)

    centroid = struct.pack("!B", 0x02)          # Type
    centroid += struct.pack("!H", cent_size)    # Size
    centroid += centroid_content

    # --- Trackable module (0x51 with timestamp) ---
    name = b"Sim_1"
    trackable_header = struct.pack("!B", len(name))  # NameLen
    trackable_header += name                          # Name
    trackable_header += struct.pack("!I", 1)         # Timestamp = 1
    trackable_header += struct.pack("!B", 1)         # NumMods = 1

    trackable_body = trackable_header + centroid

    # type(1) + size(2) + trackable_body
    total_trackable = 1 + 2 + len(trackable_body)

    if mod_size_mode == 'inclusive':
        trk_size = total_trackable                    # everything
    elif mod_size_mode == 'after_type':
        trk_size = total_trackable - 1                # after type byte
    elif mod_size_mode == 'content_only':
        trk_size = total_trackable - 3                # after type+size

    trackable = struct.pack("!B", 0x51)         # Type
    trackable += struct.pack("!H", trk_size)    # Size
    trackable += trackable_body

    # --- RTTrP Header ---
    total_packet = 18 + len(trackable)

    if pkt_size_mode == 'total':
        pkt_sz = total_packet
    elif pkt_size_mode == 'payload':
        pkt_sz = total_packet - 18
    elif pkt_size_mode == 'after_sig':
        pkt_sz = total_packet - 4

    header = struct.pack("!H", 0x4154)
    header += struct.pack("!H", 0x4334)
    header += struct.pack("!H", 0x0002)
    header += struct.pack("!I", pkt_id)
    header += struct.pack("!B", 0x00)
    header += struct.pack("!H", pkt_sz)
    header += struct.pack("!I", context)
    header += struct.pack("!B", 1)              # 1 trackable

    return header + trackable


def hex_dump(data, max_bytes=64):
    lines = []
    for i in range(0, min(len(data), max_bytes), 16):
        chunk = data[i:i+16]
        hex_part = " ".join(f"{b:02X}" for b in chunk)
        lines.append(f"  {i:04X}  {hex_part}")
    return "\n".join(lines)


def send_phase(sock, dest, phase_name, build_fn, count=30, rate=10.0):
    """Send packets for a phase and wait for user observation."""
    pkt = build_fn(pkt_id=0)
    print(f"\n{'='*60}")
    print(f"PHASE: {phase_name}")
    print(f"  Packet size: {len(pkt)} bytes")
    print(f"  Sending {count} packets at {rate} Hz ({count/rate:.1f}s)")
    print(f"{'='*60}")
    print(hex_dump(pkt))

    interval = 1.0 / rate
    for i in range(count):
        pkt = build_fn(pkt_id=i)
        sock.sendto(pkt, dest)
        time.sleep(interval)

    print(f"  -> Done. Watch d3 for errors during this phase.")
    time.sleep(1)


def main():
    parser = argparse.ArgumentParser(description="RTTrPM Diagnostic Sender")
    parser.add_argument("--ip", default="238.210.10.1")
    parser.add_argument("--port", type=int, default=24002)
    parser.add_argument("--count", type=int, default=30, help="Packets per phase")
    parser.add_argument("--rate", type=float, default=10.0)
    args = parser.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    # Set multicast TTL
    sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 32)
    dest = (args.ip, args.port)

    print(f"RTTrPM Diagnostic Sender -> {args.ip}:{args.port}")
    print(f"Watch d3 during each phase. Note which phases produce errors.\n")

    # Phase 1: Heartbeat with pktSize = 18 (total)
    send_phase(sock, dest, "Heartbeat pktSize=18 (total)",
               lambda pkt_id: build_heartbeat(18, context=1, pkt_id=pkt_id),
               args.count, args.rate)

    # Phase 2: Heartbeat with pktSize = 0 (payload only)
    send_phase(sock, dest, "Heartbeat pktSize=0 (payload only)",
               lambda pkt_id: build_heartbeat(0, context=1, pkt_id=pkt_id),
               args.count, args.rate)

    # Phase 3: Heartbeat with pktSize = 14 (after signatures)
    send_phase(sock, dest, "Heartbeat pktSize=14 (after 4-byte sigs)",
               lambda pkt_id: build_heartbeat(14, context=1, pkt_id=pkt_id),
               args.count, args.rate)

    # Phase 4-6: Minimal trackable with pktSize=total, different mod sizes
    for mod_mode in ['inclusive', 'after_type', 'content_only']:
        send_phase(sock, dest,
                   f"Trackable: pktSize=total, modSize={mod_mode}",
                   lambda pkt_id, m=mod_mode: build_minimal_trackable(
                       'total', m, context=1, pkt_id=pkt_id),
                   args.count, args.rate)

    # Phase 7-9: Minimal trackable with pktSize=payload, different mod sizes
    for mod_mode in ['inclusive', 'after_type', 'content_only']:
        send_phase(sock, dest,
                   f"Trackable: pktSize=payload, modSize={mod_mode}",
                   lambda pkt_id, m=mod_mode: build_minimal_trackable(
                       'payload', m, context=1, pkt_id=pkt_id),
                   args.count, args.rate)

    # Phase 10-12: pktSize=after_sig with different mod sizes
    for mod_mode in ['inclusive', 'after_type', 'content_only']:
        send_phase(sock, dest,
                   f"Trackable: pktSize=after_sig, modSize={mod_mode}",
                   lambda pkt_id, m=mod_mode: build_minimal_trackable(
                       'after_sig', m, context=1, pkt_id=pkt_id),
                   args.count, args.rate)

    sock.close()
    print(f"\n{'='*60}")
    print("ALL PHASES COMPLETE")
    print("Which phases did NOT produce errors in d3?")
    print(f"{'='*60}")


if __name__ == "__main__":
    main()
