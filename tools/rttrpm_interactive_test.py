#!/usr/bin/env python3
"""
RTTrPM Interactive Diagnostic - tests one packet format at a time.

IMPORTANT: Stop hack-trax COMPLETELY before running this script!
If hack-trax is sending packets at 100Hz, its errors will drown out
these test packets and every phase will appear to fail.

Usage:
    python rttrpm_interactive_test.py --ip 238.210.10.1 --port 24002
    python rttrpm_interactive_test.py --ip 127.0.0.1 --port 24002
"""

import socket
import struct
import time
import argparse
import sys


def hex_dump(data):
    lines = []
    for i in range(0, len(data), 16):
        chunk = data[i:i+16]
        hex_part = " ".join(f"{b:02X}" for b in chunk)
        ascii_part = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        lines.append(f"  {i:04X}  {hex_part:<48s}  {ascii_part}")
    return "\n".join(lines)


def make_header(pkt_size, context=1, pkt_id=0, num_mods=0):
    """Build an 18-byte RTTrP header."""
    hdr = struct.pack("!HH", 0x4154, 0x4334)      # IntSig + FltSig
    hdr += struct.pack("!H", 0x0002)                # Version
    hdr += struct.pack("!I", pkt_id)                 # PacketID
    hdr += struct.pack("!B", 0x00)                   # Format = Raw
    hdr += struct.pack("!H", pkt_size)               # Packet size
    hdr += struct.pack("!I", context)                # Context
    hdr += struct.pack("!B", num_mods)               # NumMods
    return hdr


def make_centroid_submod(x=1.0, y=0.1, z=0.5, latency=0, size_value=None):
    """Build a Centroid Position sub-module (type 0x02).
    Content = latency(2) + xyz(24) = 26 bytes.
    """
    content = struct.pack("!H", latency)
    content += struct.pack("!ddd", x, y, z)
    if size_value is None:
        size_value = 2 + len(content)  # 28 = size(2) + content(26) = "after-type"
    mod = struct.pack("!B", 0x02)           # Type
    mod += struct.pack("!H", size_value)    # Size
    mod += content
    return mod


def make_trackable_0x51(name, centroid, timestamp=1, trk_size_value=None):
    """Build a Trackable with Timestamp (0x51) module wrapping sub-modules."""
    name_bytes = name.encode("ascii")
    body = struct.pack("!B", len(name_bytes))   # NameLen
    body += name_bytes                            # Name
    body += struct.pack("!I", timestamp)          # Timestamp
    body += struct.pack("!B", 1)                  # NumSubMods = 1
    body += centroid                               # Sub-module

    total = 1 + 2 + len(body)  # type + size + body
    if trk_size_value is None:
        trk_size_value = total - 1  # "after-type" = size(2) + body

    mod = struct.pack("!B", 0x51)             # Type
    mod += struct.pack("!H", trk_size_value)  # Size
    mod += body
    return mod


def send_phase(sock, dest, name, packet_fn, duration=5.0, rate=100.0):
    """Send packets for duration seconds at given rate."""
    pkt = packet_fn(0)
    print(f"\n{'='*64}")
    print(f"  PHASE: {name}")
    print(f"  Packet: {len(pkt)} bytes, sending at {rate} Hz for {duration}s")
    print(f"{'='*64}")
    print(hex_dump(pkt))
    print()

    count = int(duration * rate)
    interval = 1.0 / rate
    for i in range(count):
        sock.sendto(packet_fn(i), dest)
        time.sleep(interval)

    print(f"  Sent {count} packets.")


def main():
    parser = argparse.ArgumentParser(
        description="RTTrPM Interactive Diagnostic",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="IMPORTANT: Stop hack-trax before running this!")
    parser.add_argument("--ip", default="238.210.10.1",
                        help="Destination IP (default: 238.210.10.1)")
    parser.add_argument("--port", type=int, default=24002,
                        help="Destination port (default: 24002)")
    parser.add_argument("--duration", type=float, default=5.0,
                        help="Seconds per phase (default: 5)")
    parser.add_argument("--rate", type=float, default=100.0,
                        help="Packets per second (default: 100)")
    parser.add_argument("--phase", type=int, default=0,
                        help="Skip to a specific phase number (0 = start from beginning)")
    args = parser.parse_args()

    print(f"""
{'#'*64}
#  RTTrPM INTERACTIVE DIAGNOSTIC
#  Target: {args.ip}:{args.port}
#  Rate: {args.rate} Hz, Duration: {args.duration}s per phase
{'#'*64}

  *** MAKE SURE hack-trax IS COMPLETELY STOPPED! ***
  If hack-trax is running, ALL phases will show errors
  because hack-trax floods d3 at 100Hz.

  Watch d3's log/console during each phase.
  After each phase, report whether d3 showed format errors.
""")

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    # Enable multicast if destination is multicast range
    ip_parts = args.ip.split(".")
    first_octet = int(ip_parts[0])
    if 224 <= first_octet <= 239:
        sock.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 32)
        print(f"  [Multicast mode: TTL=32]")
    else:
        print(f"  [Unicast mode]")

    dest = (args.ip, args.port)

    # Define all phases
    phases = []

    # --- HEARTBEAT PHASES (just header, 0 modules) ---

    # Phase 1: Heartbeat, pktSize = total (18)
    def hb_total(pid):
        return make_header(pkt_size=18, context=1, pkt_id=pid, num_mods=0)
    phases.append(("Heartbeat: pktSize=18 (total packet size)", hb_total))

    # Phase 2: Heartbeat, pktSize = 0 (payload only)
    def hb_payload(pid):
        return make_header(pkt_size=0, context=1, pkt_id=pid, num_mods=0)
    phases.append(("Heartbeat: pktSize=0 (payload only)", hb_payload))

    # --- MINIMAL TRACKABLE PHASES ---
    # 1 Trackable (0x51) + 1 Centroid (0x02)
    # We test 9 combinations of header pktSize x module size interpretation

    pkt_size_modes = {
        "total":   lambda total: total,
        "payload": lambda total: total - 18,
    }

    # For sub-module size:
    # Centroid content = latency(2) + xyz(24) = 26 bytes
    # "after_type" = size(2) + content(26) = 28
    # "content_only" = content(26) = 26
    # "inclusive" = type(1) + size(2) + content(26) = 29
    cent_size_modes = {
        "after_type":   28,
        "content_only": 26,
        "inclusive":     29,
    }

    for pkt_name, pkt_fn in pkt_size_modes.items():
        for cent_name, cent_sz in cent_size_modes.items():
            def make_pkt(pid, _pkt_fn=pkt_fn, _cent_sz=cent_sz):
                centroid = make_centroid_submod(size_value=_cent_sz)
                # Trackable size: after_type (matching centroid's mode conceptually)
                trackable = make_trackable_0x51("Sim_1", centroid)
                total = 18 + len(trackable)
                hdr = make_header(pkt_size=_pkt_fn(total), context=1,
                                  pkt_id=pid, num_mods=1)
                return hdr + trackable

            desc = f"Trackable 0x51 + Centroid: pktSize={pkt_name}, centroidSize={cent_name}({cent_sz})"
            phases.append((desc, make_pkt))

    # --- TRACKABLE SIZE VARIATIONS ---
    # Keep centroid at after_type=28, vary trackable module's own size field

    def make_trk_inclusive(pid):
        centroid = make_centroid_submod(size_value=28)
        trackable = make_trackable_0x51("Sim_1", centroid)
        # Override trackable size to be inclusive (total module bytes)
        total_trk = len(trackable)
        # Re-build with inclusive size
        centroid = make_centroid_submod(size_value=28)
        trackable = make_trackable_0x51("Sim_1", centroid, trk_size_value=total_trk)
        total = 18 + len(trackable)
        hdr = make_header(pkt_size=total, context=1, pkt_id=pid, num_mods=1)
        return hdr + trackable
    phases.append(("Trackable size=INCLUSIVE, centroid size=after_type(28), pktSize=total",
                    make_trk_inclusive))

    def make_trk_content_only(pid):
        centroid = make_centroid_submod(size_value=28)
        trackable = make_trackable_0x51("Sim_1", centroid)
        content_size = len(trackable) - 3  # minus type(1) + size(2)
        centroid = make_centroid_submod(size_value=28)
        trackable = make_trackable_0x51("Sim_1", centroid, trk_size_value=content_size)
        total = 18 + len(trackable)
        hdr = make_header(pkt_size=total, context=1, pkt_id=pid, num_mods=1)
        return hdr + trackable
    phases.append(("Trackable size=CONTENT_ONLY, centroid size=after_type(28), pktSize=total",
                    make_trk_content_only))

    # --- LITTLE-ENDIAN VARIANT ---
    # Some implementations send LE. IntSig bytes become [0x54, 0x41]
    def make_le_heartbeat(pid):
        hdr = struct.pack("<HH", 0x4154, 0x4334)     # LE IntSig + FltSig
        hdr += struct.pack("<H", 0x0002)               # LE Version
        hdr += struct.pack("<I", pid)                   # LE PacketID
        hdr += struct.pack("<B", 0x00)                  # Format
        hdr += struct.pack("<H", 18)                    # LE pktSize = total
        hdr += struct.pack("<I", 1)                     # LE Context
        hdr += struct.pack("<B", 0)                     # NumMods = 0
        return hdr
    phases.append(("LITTLE-ENDIAN Heartbeat: pktSize=18", make_le_heartbeat))

    def make_le_trackable(pid):
        # All little-endian
        # Centroid sub-module
        cent = struct.pack("<B", 0x02)                  # Type
        cent += struct.pack("<H", 28)                   # Size (after-type)
        cent += struct.pack("<H", 0)                    # Latency
        cent += struct.pack("<ddd", 1.0, 0.1, 0.5)     # XYZ (LE doubles)
        # Trackable 0x51
        name = b"Sim_1"
        body = struct.pack("<B", len(name)) + name
        body += struct.pack("<I", 1)                    # Timestamp
        body += struct.pack("<B", 1)                    # NumSubMods
        body += cent
        trk = struct.pack("<B", 0x51)
        trk += struct.pack("<H", len(body) + 2)        # after-type size
        trk += body
        # Header
        total = 18 + len(trk)
        hdr = struct.pack("<HH", 0x4154, 0x4334)
        hdr += struct.pack("<H", 0x0002)
        hdr += struct.pack("<I", pid)
        hdr += struct.pack("<B", 0x00)
        hdr += struct.pack("<H", total)
        hdr += struct.pack("<I", 1)
        hdr += struct.pack("<B", 1)
        return hdr + trk
    phases.append(("LITTLE-ENDIAN Trackable 0x51 + Centroid", make_le_trackable))

    # --- TRACKABLE WITHOUT TIMESTAMP (0x01) ---
    def make_trk_0x01(pid):
        centroid = make_centroid_submod(size_value=28)
        name = b"Sim_1"
        body = struct.pack("!B", len(name)) + name
        # NO timestamp for 0x01
        body += struct.pack("!B", 1)       # NumSubMods
        body += centroid
        trk = struct.pack("!B", 0x01)      # Type = Trackable (no TS)
        trk += struct.pack("!H", len(body) + 2)  # after-type size
        trk += body
        total = 18 + len(trk)
        hdr = make_header(pkt_size=total, context=1, pkt_id=pid, num_mods=1)
        return hdr + trk
    phases.append(("Trackable 0x01 (NO timestamp) + Centroid, pktSize=total", make_trk_0x01))

    # --- Run phases ---
    start_phase = args.phase
    for i, (name, fn) in enumerate(phases):
        phase_num = i + 1
        if phase_num < start_phase:
            continue

        input(f"\n  Press ENTER to start Phase {phase_num}/{len(phases)} (or Ctrl+C to quit)...")
        send_phase(sock, dest, f"[{phase_num}/{len(phases)}] {name}",
                   fn, args.duration, args.rate)
        print(f"\n  Phase {phase_num} complete. Check d3 for errors.")

    sock.close()
    print(f"\n{'='*64}")
    print("  ALL PHASES COMPLETE")
    print("  Which phase numbers did NOT produce errors in d3?")
    print(f"{'='*64}")


if __name__ == "__main__":
    main()
