#!/usr/bin/env python3
"""
RTTrPM Diagnostic Listener
Listens for RTTrPM UDP packets and displays detailed hex dumps and parsed fields.
Based on the CAST RTTrP reference implementation.

Usage:
    python rttrpm_listener.py [--port 24002] [--ip 0.0.0.0]
"""

import socket
import struct
import sys
import argparse
import time

# ─── Colour helpers (Windows terminal) ─────────────────────────────────────────
RED    = "\033[91m"
GREEN  = "\033[92m"
YELLOW = "\033[93m"
CYAN   = "\033[96m"
RESET  = "\033[0m"
BOLD   = "\033[1m"
DIM    = "\033[2m"

def hex_dump(data, offset=0, width=16):
    """Pretty hex dump with ASCII sidebar."""
    lines = []
    for i in range(0, len(data), width):
        chunk = data[i:i+width]
        hex_part = " ".join(f"{b:02X}" for b in chunk)
        ascii_part = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        lines.append(f"  {DIM}{offset+i:04X}{RESET}  {hex_part:<{width*3}}  {DIM}|{ascii_part}|{RESET}")
    return "\n".join(lines)

def field(name, value, extra=""):
    """Format a parsed field line."""
    ex = f"  {DIM}({extra}){RESET}" if extra else ""
    return f"    {name:<24} : {value}{ex}"

# ─── RTTrP Header Parser ───────────────────────────────────────────────────────
def parse_header(data):
    """Parse the 18-byte RTTrP header. Returns dict or None on error."""
    if len(data) < 18:
        print(f"{RED}ERROR: Packet too short ({len(data)} bytes, need >= 18){RESET}")
        return None

    # First 6 bytes are ALWAYS big-endian
    int_sig, flt_sig, version = struct.unpack("!HHH", data[0:6])

    # Determine endianness for remaining fields
    if int_sig == 0x4154:
        endian = "!"  # big-endian
        endian_name = "Big-Endian"
    elif int_sig == 0x5441:
        endian = "<"  # little-endian
        endian_name = "Little-Endian"
    else:
        print(f"{RED}ERROR: Unknown integer signature 0x{int_sig:04X} "
              f"(expected 0x4154 BE or 0x5441 LE){RESET}")
        return None

    pkt_id, pkt_format = struct.unpack(f"{endian}IB", data[6:11])
    pkt_size = struct.unpack(f"{endian}H", data[11:13])[0]
    context, num_mods = struct.unpack(f"{endian}IB", data[13:18])

    # Determine packet type from float signature
    if flt_sig in (0x4334, 0x3443):
        pkt_type = "RTTrPM (Motion)"
    elif flt_sig in (0x4434, 0x3444):
        pkt_type = "RTTrPL (Lighting)"
    else:
        pkt_type = f"Unknown (0x{flt_sig:04X})"

    hdr = {
        "int_sig": int_sig,
        "flt_sig": flt_sig,
        "version": version,
        "pkt_id": pkt_id,
        "pkt_format": pkt_format,
        "pkt_size": pkt_size,
        "context": context,
        "num_mods": num_mods,
        "endian": endian,
        "endian_name": endian_name,
        "pkt_type": pkt_type,
    }
    return hdr

def print_header(hdr, total_len):
    """Print parsed header with validation."""
    print(f"\n{BOLD}{CYAN}═══ RTTrP Header (18 bytes) ═══{RESET}")
    print(field("Integer Signature", f"0x{hdr['int_sig']:04X}", hdr['endian_name']))
    print(field("Float Signature", f"0x{hdr['flt_sig']:04X}", hdr['pkt_type']))
    print(field("Version", hdr['version']))
    print(field("Packet ID", hdr['pkt_id']))
    print(field("Packet Format", f"0x{hdr['pkt_format']:02X}", "Raw" if hdr['pkt_format'] == 0 else "???"))
    print(field("Packet Size (field)", hdr['pkt_size']))
    print(field("Context", f"0x{hdr['context']:08X}"))
    print(field("Number of Modules", hdr['num_mods']))

    # Size analysis
    print(f"\n  {YELLOW}Size Analysis:{RESET}")
    print(f"    Actual UDP payload       : {total_len} bytes")
    print(f"    Header Size field        : {hdr['pkt_size']}")
    print(f"    Total - 18 (payload)     : {total_len - 18}")
    if hdr['pkt_size'] == total_len:
        print(f"    {GREEN}Size == total packet (header included){RESET}")
    elif hdr['pkt_size'] == total_len - 18:
        print(f"    {GREEN}Size == payload only (header excluded){RESET}")
    else:
        print(f"    {RED}Size MISMATCH: doesn't match total ({total_len}) or payload ({total_len-18}){RESET}")

# ─── Sub-module Parsers ────────────────────────────────────────────────────────
def parse_centroid(data, endian, flt_endian, offset):
    """Parse Centroid Position sub-module (type 0x02). Returns (dict, bytes_consumed)."""
    if len(data) < 29:
        return None, 0
    # type byte already consumed; data starts after type
    size, latency = struct.unpack(f"{endian}HH", data[1:5])
    x, y, z = struct.unpack(f"{flt_endian}ddd", data[5:29])
    consumed = 29

    print(f"\n  {CYAN}── Centroid Position (0x02) @ offset {offset} ──{RESET}")
    print(field("  Size field", size, f"actual={consumed}, content-only={consumed-3}"))
    if size == consumed:
        print(f"      {GREEN}^ matches total (type+size included){RESET}")
    elif size == consumed - 3:
        print(f"      {GREEN}^ matches content-only (type+size excluded){RESET}")
    else:
        print(f"      {RED}^ UNEXPECTED size value{RESET}")
    print(field("  Latency (ms)", latency))
    print(field("  X", f"{x:.6f}"))
    print(field("  Y", f"{y:.6f}"))
    print(field("  Z", f"{z:.6f}"))
    return {"type": 0x02, "size": size, "latency": latency, "x": x, "y": y, "z": z}, consumed

def parse_quaternion(data, endian, flt_endian, offset):
    """Parse Quaternion Orientation sub-module (type 0x03). Returns (dict, bytes_consumed)."""
    if len(data) < 37:
        return None, 0
    size, latency = struct.unpack(f"{endian}HH", data[1:5])
    qx, qy, qz, qw = struct.unpack(f"{flt_endian}dddd", data[5:37])
    consumed = 37

    print(f"\n  {CYAN}── Quaternion Orientation (0x03) @ offset {offset} ──{RESET}")
    print(field("  Size field", size, f"actual={consumed}, content-only={consumed-3}"))
    if size == consumed:
        print(f"      {GREEN}^ matches total (type+size included){RESET}")
    elif size == consumed - 3:
        print(f"      {GREEN}^ matches content-only (type+size excluded){RESET}")
    else:
        print(f"      {RED}^ UNEXPECTED size value{RESET}")
    print(field("  Latency (ms)", latency))
    print(field("  Qx", f"{qx:.6f}"))
    print(field("  Qy", f"{qy:.6f}"))
    print(field("  Qz", f"{qz:.6f}"))
    print(field("  Qw", f"{qw:.6f}"))
    return {"type": 0x03, "size": size, "qx": qx, "qy": qy, "qz": qz, "qw": qw}, consumed

def parse_euler(data, endian, flt_endian, offset):
    """Parse Euler Orientation sub-module (type 0x04). Returns (dict, bytes_consumed)."""
    if len(data) < 31:
        return None, 0
    size, latency, order = struct.unpack(f"{endian}HHH", data[1:7])
    r1, r2, r3 = struct.unpack(f"{flt_endian}ddd", data[7:31])
    consumed = 31

    print(f"\n  {CYAN}── Euler Orientation (0x04) @ offset {offset} ──{RESET}")
    print(field("  Size field", size, f"actual={consumed}, content-only={consumed-3}"))
    print(field("  Latency (ms)", latency))
    print(field("  Order", order))
    print(field("  R1", f"{r1:.6f} ({r1*57.2957795:.2f} deg)"))
    print(field("  R2", f"{r2:.6f} ({r2*57.2957795:.2f} deg)"))
    print(field("  R3", f"{r3:.6f} ({r3*57.2957795:.2f} deg)"))
    return {"type": 0x04, "size": size}, consumed

def parse_tracked_point(data, endian, flt_endian, offset):
    """Parse Tracked Point Position sub-module (type 0x06). Returns (dict, bytes_consumed)."""
    if len(data) < 30:
        return None, 0
    size, latency = struct.unpack(f"{endian}HH", data[1:5])
    x, y, z = struct.unpack(f"{flt_endian}ddd", data[5:29])
    index = data[29]
    consumed = 30

    print(f"\n  {CYAN}── Tracked Point (0x06) @ offset {offset} ──{RESET}")
    print(field("  Size field", size, f"actual={consumed}, content-only={consumed-3}"))
    if size == consumed:
        print(f"      {GREEN}^ matches total (type+size included){RESET}")
    elif size == consumed - 3:
        print(f"      {GREEN}^ matches content-only (type+size excluded){RESET}")
    else:
        print(f"      {RED}^ UNEXPECTED size value{RESET}")
    print(field("  Latency (ms)", latency))
    print(field("  X", f"{x:.6f}"))
    print(field("  Y", f"{y:.6f}"))
    print(field("  Z", f"{z:.6f}"))
    print(field("  Index", index))
    return {"type": 0x06, "size": size, "index": index}, consumed

def parse_centroid_av(data, endian, flt_endian, offset):
    """Parse Centroid Accel/Velocity sub-module (type 0x20). Returns (dict, bytes_consumed)."""
    if len(data) < 51:
        return None, 0
    size = struct.unpack(f"{endian}H", data[1:3])[0]
    x, y, z = struct.unpack(f"{flt_endian}ddd", data[3:27])
    ax, ay, az = struct.unpack(f"{flt_endian}fff", data[27:39])
    vx, vy, vz = struct.unpack(f"{flt_endian}fff", data[39:51])
    consumed = 51

    print(f"\n  {CYAN}── Centroid Accel/Velocity (0x20) @ offset {offset} ──{RESET}")
    print(field("  Size field", size, f"actual={consumed}, content-only={consumed-3}"))
    if size == consumed:
        print(f"      {GREEN}^ matches total (type+size included){RESET}")
    elif size == consumed - 3:
        print(f"      {GREEN}^ matches content-only (type+size excluded){RESET}")
    else:
        print(f"      {RED}^ UNEXPECTED size value{RESET}")
    print(field("  Pos", f"({x:.4f}, {y:.4f}, {z:.4f})"))
    print(field("  Accel", f"({ax:.4f}, {ay:.4f}, {az:.4f})"))
    print(field("  Vel", f"({vx:.4f}, {vy:.4f}, {vz:.4f})"))
    return {"type": 0x20, "size": size}, consumed

def parse_tracked_pt_av(data, endian, flt_endian, offset):
    """Parse Tracked Point Accel/Velocity sub-module (type 0x21). Returns (dict, bytes_consumed)."""
    if len(data) < 52:
        return None, 0
    size = struct.unpack(f"{endian}H", data[1:3])[0]
    x, y, z = struct.unpack(f"{flt_endian}ddd", data[3:27])
    ax, ay, az = struct.unpack(f"{flt_endian}fff", data[27:39])
    vx, vy, vz = struct.unpack(f"{flt_endian}fff", data[39:51])
    index = data[51]
    consumed = 52

    print(f"\n  {CYAN}── Tracked Point Accel/Velocity (0x21) @ offset {offset} ──{RESET}")
    print(field("  Size field", size, f"actual={consumed}, content-only={consumed-3}"))
    print(field("  Pos", f"({x:.4f}, {y:.4f}, {z:.4f})"))
    print(field("  Accel", f"({ax:.4f}, {ay:.4f}, {az:.4f})"))
    print(field("  Vel", f"({vx:.4f}, {vy:.4f}, {vz:.4f})"))
    print(field("  Index", index))
    return {"type": 0x21, "size": size}, consumed

# ─── Trackable Module Parser ───────────────────────────────────────────────────
SUB_PARSERS = {
    0x02: ("Centroid Position",       parse_centroid),
    0x03: ("Quaternion Orientation",   parse_quaternion),
    0x04: ("Euler Orientation",        parse_euler),
    0x06: ("Tracked Point Position",   parse_tracked_point),
    0x20: ("Centroid Accel/Velocity",  parse_centroid_av),
    0x21: ("Tracked Pt Accel/Velocity", parse_tracked_pt_av),
}

def parse_trackable(data, endian, flt_endian, abs_offset):
    """Parse a Trackable module (type 0x01 or 0x51). Returns bytes consumed."""
    if len(data) < 4:
        print(f"{RED}  ERROR: Not enough data for Trackable module{RESET}")
        return 0

    pk_type = data[0]
    size = struct.unpack(f"{endian}H", data[1:3])[0]
    name_len = data[3]

    if len(data) < 4 + name_len + 1:
        print(f"{RED}  ERROR: Not enough data for Trackable name{RESET}")
        return 0

    name = data[4:4+name_len].decode("utf-8", errors="replace")

    has_timestamp = (pk_type == 0x51)
    if has_timestamp:
        if len(data) < 4 + name_len + 5:
            print(f"{RED}  ERROR: Not enough data for Trackable timestamp{RESET}")
            return 0
        timestamp = struct.unpack(f"{endian}I", data[4+name_len:8+name_len])[0]
        num_sub = data[8+name_len]
        header_consumed = 9 + name_len
    else:
        timestamp = None
        num_sub = data[4+name_len]
        header_consumed = 5 + name_len

    type_str = "Trackable+TS (0x51)" if has_timestamp else "Trackable (0x01)"
    print(f"\n{BOLD}{GREEN}═══ {type_str}: \"{name}\" @ offset {abs_offset} ═══{RESET}")
    print(field("Type", f"0x{pk_type:02X}"))
    print(field("Size field", size))
    print(field("Name Length", name_len))
    print(field("Name", f'"{name}"'))
    if has_timestamp:
        print(field("Timestamp", timestamp))
    print(field("Sub-modules", num_sub))

    # Parse sub-modules
    pos = header_consumed
    for i in range(num_sub):
        if pos >= len(data):
            print(f"{RED}  ERROR: Ran out of data at sub-module {i}/{num_sub}{RESET}")
            break

        sub_type = data[pos]
        sub_abs_offset = abs_offset + pos

        if sub_type in SUB_PARSERS:
            name_str, parser = SUB_PARSERS[sub_type]
            result, consumed = parser(data[pos:], endian, flt_endian, sub_abs_offset)
            if consumed == 0:
                print(f"{RED}  ERROR: Failed to parse {name_str} at offset {sub_abs_offset}{RESET}")
                break
            pos += consumed
        else:
            print(f"{RED}  ERROR: Unknown sub-module type 0x{sub_type:02X} at offset {sub_abs_offset}{RESET}")
            break

    total_consumed = pos

    # Size analysis for trackable
    print(f"\n  {YELLOW}Trackable Size Analysis:{RESET}")
    print(f"    Size field value         : {size}")
    print(f"    Total bytes consumed     : {total_consumed}")
    print(f"    Content (excl type+size) : {total_consumed - 3}")
    if size == total_consumed:
        print(f"    {GREEN}Size == total (type+size included){RESET}")
    elif size == total_consumed - 3:
        print(f"    {GREEN}Size == content-only (type+size excluded){RESET}")
    else:
        print(f"    {RED}Size MISMATCH: field={size}, total={total_consumed}, content={total_consumed-3}{RESET}")

    return total_consumed

# ─── Main ───────────────────────────────────────────────────────────────────────
def process_packet(data, pkt_num):
    """Process a single RTTrPM UDP packet."""
    total_len = len(data)
    print(f"\n{'='*70}")
    print(f"{BOLD}Packet #{pkt_num}  |  {total_len} bytes  |  {time.strftime('%H:%M:%S')}{RESET}")
    print(f"{'='*70}")

    # Raw hex dump (first 128 bytes max for readability)
    show_len = min(total_len, 128)
    print(f"\n{DIM}Raw hex ({show_len}/{total_len} bytes):{RESET}")
    print(hex_dump(data[:show_len]))
    if total_len > show_len:
        print(f"  {DIM}... ({total_len - show_len} more bytes){RESET}")

    # Parse header
    hdr = parse_header(data)
    if hdr is None:
        return
    print_header(hdr, total_len)

    endian = hdr["endian"]
    # Float endian from float signature
    if hdr["flt_sig"] == 0x4334:
        flt_endian = "!"
    elif hdr["flt_sig"] == 0x3443:
        flt_endian = "<"
    else:
        flt_endian = endian  # fallback

    # Parse modules
    payload = data[18:]
    pos = 0
    for i in range(hdr["num_mods"]):
        if pos >= len(payload):
            print(f"\n{RED}ERROR: Ran out of payload at module {i}/{hdr['num_mods']} "
                  f"(payload offset {pos}, payload length {len(payload)}){RESET}")
            break

        mod_type = payload[pos]
        abs_offset = 18 + pos

        if mod_type in (0x01, 0x51):
            consumed = parse_trackable(payload[pos:], endian, flt_endian, abs_offset)
            if consumed == 0:
                print(f"{RED}ERROR: Failed to parse Trackable at offset {abs_offset}{RESET}")
                break
            pos += consumed
        else:
            print(f"\n{RED}ERROR: Expected Trackable (0x01/0x51) but got 0x{mod_type:02X} "
                  f"at offset {abs_offset}{RESET}")
            print(f"  Remaining bytes: {hex_dump(payload[pos:pos+32], abs_offset)}")
            break

    # Final summary
    payload_consumed = pos
    print(f"\n{YELLOW}─── Packet Summary ───{RESET}")
    print(f"  Total packet size          : {total_len}")
    print(f"  Header                     : 18 bytes")
    print(f"  Payload consumed           : {payload_consumed} bytes")
    print(f"  Payload remaining          : {len(payload) - payload_consumed} bytes")
    if len(payload) - payload_consumed > 0:
        print(f"  {RED}WARNING: {len(payload) - payload_consumed} unconsumed bytes!{RESET}")


def main():
    parser = argparse.ArgumentParser(description="RTTrPM Diagnostic Listener")
    parser.add_argument("--ip", default="0.0.0.0", help="IP address to listen on (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=24003, help="UDP port to listen on (default: 24003, use a different port than d3)")
    parser.add_argument("--count", type=int, default=0, help="Number of packets to capture (0=infinite)")
    args = parser.parse_args()

    print(f"{BOLD}RTTrPM Diagnostic Listener{RESET}")
    print(f"Listening on {args.ip}:{args.port}")
    print(f"Press Ctrl+C to stop\n")

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind((args.ip, args.port))

    pkt_num = 0
    try:
        while True:
            data, addr = sock.recvfrom(65535)
            pkt_num += 1
            print(f"\n{DIM}From {addr[0]}:{addr[1]}{RESET}", end="")
            process_packet(data, pkt_num)

            if args.count > 0 and pkt_num >= args.count:
                print(f"\n{GREEN}Captured {pkt_num} packets, stopping.{RESET}")
                break
    except KeyboardInterrupt:
        print(f"\n\n{GREEN}Stopped after {pkt_num} packets.{RESET}")
    finally:
        sock.close()


if __name__ == "__main__":
    main()
