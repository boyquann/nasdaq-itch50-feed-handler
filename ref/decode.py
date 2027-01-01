#!/usr/bin/env python3

""" Reproduces itch_stats's stdout report so the two can be compared with diff """
import sys
import os
import struct
import mmap
import signal

# Length of each message type 
ITCH_MSG_LEN = {
        ord("S") : 12, # System Event
        ord("R") : 39, # Stock Directory
        ord("H") : 25, # Stock Trading Action
        ord("Y") : 20, # Reg SHO Restriction
        ord("L") : 26, # Market Participant Position
        ord("V") : 35, # MWCB Decline Level
        ord("W") : 12, # MWCB Status
        ord("K") : 28, # IPO Quoting Period Update
        ord("J") : 35, # LULD Auction Collar
        ord("h") : 21, # Operational Halt
        ord("A") : 36, # Add Order
        ord("F") : 40, # Add Order with MPID
        ord("E") : 31, # Order Executed
        ord("C") : 36, # Order Executed with Price
        ord("X") : 23, # Order Cancel
        ord("D") : 19, # Order Delete
        ord("U") : 35, # Order Replace
        ord("P") : 44, # Trade (non-cross)
        ord("Q") : 40, # Cross Trade
        ord("B") : 19, # Broken Trade
        ord("I") : 50, # NOII
        ord("N") : 20, # RPII
        ord("O") : 48, # DLCR Price Discovery
}

NS_PER_SECOND = 1_000_000_000
SECONDS_PER_DAY = 86_400
SYSTEM_SPEC = "OSQMEC" # System Event codes in day order
ITCH_LOCATES = 65536

# Common header fields: (name, offset, length(bytes))
HEADER = [
    ("locate", 1, 2),
    ("track", 3, 2),
    ("ts", 5, 6),
]

# Fields dumped per type, in the "dump-contract" format order: (name, offset, length, kind).
# Filled in every offset and length from the Nasdaq's Spec.
# kind: "int"   = big-endian unsigned integer
#       "alpha" = space-padded ASCII, printed in quotes or one character Alpha
DUMP_FIELDS = {
    "S": [("event", 11, 1, "alpha")],
    "R": [("stock", 11, 8, "alpha")],
    "A": [("ref", 11, 8, "int"), ("side", 19, 1, "alpha"), ("shares", 20, 4, "int"), ("stock", 24, 8, "alpha"), ("price", 32, 4, "int")],
    "F": [("ref", 11, 8, "int"), ("side", 19, 1, "alpha"), ("shares", 20, 4, "int"), ("stock", 24, 8, "alpha"), ("price", 32, 4, "int"), ("mpid", 36, 4, "alpha")],
    "E": [("ref", 11, 8, "int"), ("shares", 19, 4, "int"), ("match", 23, 8, "int")],
    "C": [("ref", 11, 8, "int"), ("shares", 19, 4, "int"), ("match", 23, 8, "int"), ("printable", 31, 1, "alpha"), ("price", 32, 4, "int")],
    "X": [("ref", 11, 8, "int"), ("shares", 19, 4, "int")],
    "D": [("ref", 11, 8, "int")],
    "U": [("old_ref", 11, 8, "int"), ("new_ref", 19, 8, "int"), ("shares", 27, 4, "int"), ("price", 31, 4, "int")],
}

class Stats:
    def __init__(self):
        self.by_type = [0] * 256
        self.unknown = 0
        self.bad_len = 0
        self.by_locate = [0] * ITCH_LOCATES
        self.name = {} # { Locate Number : Ticker Bytes from R }
        self.by_second = [0] * SECONDS_PER_DAY
        self.ts_out_of_range = 0
        self.first_ts = None
        self.last_ts = None
        self.ts_backwards = 0
        self.stage_ts = {} # { event code : first timestamp }
        self.stage_count = {} # { event code : number of messages with event code }

def check_tables():
    """Every dumped field must end inside its message, otherwise exit 2 """
    for t, fields in DUMP_FIELDS.items():
        size = ITCH_MSG_LEN[ord(t)]
        for name, offset, length, kind in fields:
            if (offset + length) > size:
                print(f"table error: {t}.{name} ends at {offset + length}, message is {size}", file=sys.stderr)
                sys.exit(2)

def note(st, buf, m, mtype):
    """Record one well-formed message that starts at offset m of buf"""
    (locate, ) = struct.unpack_from(">H", buf, m + 1) 
    ts = int.from_bytes(buf[m + 5 : m + 11], 'big')

    st.by_locate[locate] += 1
    sec = ts // NS_PER_SECOND

    if sec < SECONDS_PER_DAY:
        st.by_second[sec] += 1
    else:
        st.ts_out_of_range += 1
    
    if st.first_ts is None:
        st.first_ts = ts
    elif ts < st.last_ts:
        st.ts_backwards += 1
    st.last_ts = ts

    if mtype == ord("S"):
        code = buf[m + 11]
        if code not in st.stage_count:
            st.stage_ts[code] = ts
            st.stage_count[code] = 0 # initialise
        st.stage_count[code] += 1
    elif mtype == ord("R"):
        st.name[locate] = buf[m + 11 : m + 19]

def decode(buf, st, on_msg):
    """Frame every message in buf and count it. Returns 0, or 1 on a fatal error"""
    pos = 0
    end = len(buf)

    while pos < end:
        prefix = pos # where this message's length prefix starts
        if ((end - pos) < 2):
            print(f"error: truncated message at offset {pos}", file=sys.stderr)
            return 1

        (length,) = struct.unpack_from(">H", buf, pos)

        if (length == 0):
            print(f"error: zero-length message at offset {pos}", file=sys.stderr)
            return 1
        
        if ((end - pos - 2) < length):
            print(f"error: truncated message at offset {pos}", file=sys.stderr)
            return 1
        
        start = pos + 2
        mtype = buf[start]
        pos = start + length

        expected = ITCH_MSG_LEN.get(mtype)
        if expected is None:
            st.unknown += 1
        elif expected != length:
            st.bad_len += 1
        else:
            on_msg(st, buf, prefix, start, mtype)

    return 0

def count_msg(st, buf, prefix, m, mtype):
    st.by_type[mtype] += 1
    note(st, buf, m, mtype)

def dump_msg(st, buf, prefix, m, mtype):
    t = chr(mtype)
    parts = [str(prefix), t]

    for name, offset, length in HEADER:
        parts.append(f"{name}={int.from_bytes(buf[m + offset : m + offset + length], 'big')}")
    
    for name, offset, length, kind in DUMP_FIELDS.get(t, ()):
        raw = buf[m + offset : m + offset + length]

        if kind == "int":
            parts.append(f"{name}={int.from_bytes(buf[m + offset : m + offset + length], 'big')}")
        elif length == 1:  # one-character Alpha: Side, Event Code, Printable
            parts.append(f"{name}={raw.decode('ascii')}")
        else:
            parts.append(f'{name}="{raw.decode("ascii")}"')
    sys.stdout.write(" ".join(parts) + "\n")

def fmt_time(ns):
    sec = ns // NS_PER_SECOND
    return f"{sec // 3600:02d}:{sec // 60 % 60:02d}:{sec % 60:02d}.{ns % NS_PER_SECOND:09d}"

def report(st):
    lines = ["# messages by type"]
    
    for t in range(256):
        if st.by_type[t] != 0:
            lines.append(f"type {chr(t)} {st.by_type[t]}")

    lines.append(f"total {sum(st.by_type)}")
    lines.append(f"unknown {st.unknown}")
    lines.append(f"bad_len {st.bad_len}")
    lines.append(f"ts_out_of_range {st.ts_out_of_range}")
    
    if st.first_ts is None:
        lines += ["first_ts none", "last_ts none"]
    else:
        lines.append(f"first_ts {fmt_time(st.first_ts)}")
        lines.append(f"last_ts {fmt_time(st.last_ts)}")
    lines.append(f"ts_backwards {st.ts_backwards}")

    lines += ["", "# system events"]

    for c in SYSTEM_SPEC:
        code = ord(c)
        count = st.stage_count.get(code, 0)

        if count == 0:
            lines.append(f"stage {c} missing")
        else:
            extra = "" if count == 1 else " (expected 1)"
            lines.append(f"stage {c} {fmt_time(st.stage_ts[code])} count {count}{extra}")
    
    for code in sorted(st.stage_count):
        if chr(code) not in SYSTEM_SPEC:
            lines.append(f"stage unexpected 0x{code:02x} count {st.stage_count[code]}")
    lines += ["", "# top 20 stocks by messages", f"system_wide {st.by_locate[0]}"]
    ranked = sorted(((count, loc) for loc, count in enumerate(st.by_locate) if loc != 0 and count != 0), key=lambda r: (-r[0], r[1]))

    for rank, (count, loc) in enumerate(ranked[:20], start=1):
        raw = st.name.get(loc)
        ticker = "-" if raw is None else raw.rstrip(b" ").decode('ascii')
        lines.append(f"{rank:2d} {ticker:<8} {count} locate {loc}")

    sys.stdout.write("\n".join(lines) + "\n")

def run(path, st, on_msg):
    """Map the file and decode it. Returns 0, or 1 if the file can't be opened."""
    try:
        f = open(path, "rb")
    except OSError as e:
        print(f"{path}: {e.strerror}", file=sys.stderr)
        return 1
    with f:
        if os.fstat(f.fileno()).st_size == 0:
            return decode(b"", st, on_msg)
        with mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as buf:
            return decode(buf, st, on_msg)

def write_csv(path, st):
    try:
        with open(path, "w", newline="") as f:
            f.write("second,time,messages\n")
            for sec, count in enumerate(st.by_second):
                if count:
                    f.write(f"{sec},{sec // 3600:02d}:{sec // 60 % 60:02d}:{sec % 60:02d},{count}\n")
    except OSError as e:
        print(f"{path}: {e.strerror}", file=sys.stderr)
        return 1
    return 0

def main(argv):
    signal.signal(signal.SIGPIPE, signal.SIG_DFL) # die quietly on a closed pipe
    if len(argv) == 3 and argv[1] == "--dump":
        check_tables()
        return run(argv[2], Stats(), dump_msg)

    if len(argv) not in (2, 3):
        print(f"usage: {argv[0]} <file> [csv_out]  |  {argv[0]} --dump <file>", file=sys.stderr)
        return 1

    st = Stats()
    rec_code = run(argv[1], st, count_msg)
    if rec_code != 0:
        return rec_code
    report(st)
    if len(argv) == 3:
        return write_csv(argv[2], st)
    return 0

if __name__ == "__main__":
    sys.exit(main(sys.argv))

