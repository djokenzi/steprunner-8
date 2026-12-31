#!/usr/bin/env python3
"""gen_clip_code.py <MPC 3.10.1.12 program> > src/mpc_clip_code.inc: the instructions mpc_clip.h compares before it calls anything. Calls (bl) keep
only their opcode. File offset = address in the program's code segment."""
import struct, sys
d = open(sys.argv[1], "rb").read()
F = [("SLOT7", 0x1025ef0, 0x1025fdc, "MpcClipLanes: the clip at (column, row)"), ("SLOT11", 0x102bf90, 0x102c134, "MpcClipLanes: create a clip with a length"),
     ("LISTOF", 0x29313ac, 0x2931588, "the event list of a clip"), ("ADD", 0x1ac766c, 0x1ac7800, "add an event, as an undoable command"),
     ("MODIFY", 0x1ac7a64, 0x1ac7db4, "remove and add events, as one undoable command"),
     ("SLOT12", 0x102bc34, 0x102bd6c, "MpcClipLanes: delete a clip"), ("SLOT16", 0x1026f8c, 0x1027128, "MpcClipLanes: launch a clip (a task for the audio thread)"),
     ("TASK", 0x102655c, 0x10265a8, "that task"), ("LAUNCH", 0x200c0cc, 0x200c150, "Sequencer: mark a clip and start playing if stopped"), ("MARK", 0x1fdb520, 0x1fdb70c, "the clip scheduler: mark a clip as the next one of its track")]
print("// made by tools/gen_clip_code.py from MPC 3.10.1.12 (32-bit)")
for n, a, b, t in F:
    w = struct.unpack("<%dI" % ((b - a) // 4), d[a:b]); w = [x & 0xff000000 if x >> 24 & 15 == 11 else x for x in w]
    print("static const uint32_t %s[%d] = {   // 0x%x: %s\n%s};" % (n, len(w), a, t, "".join("    " + ", ".join("0x%08x" % x for x in w[i:i + 12]) + ",\n" for i in range(0, len(w), 12))))
