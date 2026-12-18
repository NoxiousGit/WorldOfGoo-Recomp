"""Audit same-ISA image placement and the classic Mach-O pointer rebase stream."""
from dataclasses import dataclass
import struct


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sub(data, offset, count):
    require(0 <= offset <= len(data) and 0 <= count <= len(data) - offset, "truncated range")
    return data[offset:offset+count]


@dataclass(frozen=True)
class Segment:
    name: str
    va: int
    memory: int
    file: int
    size: int
    flags: int  # normalized to ELF PF_R/PF_W/PF_X


@dataclass(frozen=True)
class ImportSlot:
    offset: int
    library: str
    symbol: str
    addend: int = 0


def relocate_pointers(data, rebases, imports, resolution, tag_mask=0):
    """Return patched data after validation. Offsets are local to the buffer.

    rebases contains (offset, fully resolved pointer without tags). Import
    resolution is keyed by (library, symbol). The caller owns ABI adaptation,
    mapped-target checks, initialization order and pre-execution publication.
    """
    max_pointer = (1 << 64) - 1
    require(0 <= tag_mask <= max_pointer, "invalid tag mask")
    pending = {}

    def add(offset, value):
        require(offset % 8 == 0 and 0 <= offset <= len(data)-8, "unaligned or truncated slot")
        require(offset not in pending, "overlapping pointer writes")
        require(0 <= value <= max_pointer, "pointer overflow")
        pending[offset] = value

    for offset, address in rebases:
        require(0 <= address <= max_pointer and not address & tag_mask, "rebase overlaps reserved tag bits")
        if tag_mask:
            tags = int.from_bytes(sub(data, offset, 8), "little") & tag_mask
        else:
            tags = 0
        add(offset, address | tags)
    for entry in imports:
        key = entry.library, entry.symbol
        require(key in resolution and resolution[key] != 0, "unresolved import " + "/".join(key))
        add(entry.offset, resolution[key] + entry.addend)
    out = bytearray(data)
    for offset, address in pending.items():
        struct.pack_into("<Q", out, offset, address)
    return bytes(out)


def macho(data):
    header = struct.unpack("<8I", sub(data, 0, 32))
    magic, cpu, subtype, filetype, count, size, _, _ = header
    require(magic == 0xfeedfacf and cpu == 0x100000c and subtype & 0xffffff in (0, 1),
            "expected little-endian ARM64 with no arm64e subtype")
    require(filetype in (2, 6, 8), "expected linked Mach-O")
    commands = sub(data, 32, size)
    at = 0
    segments = []
    streams = None
    for _ in range(count):
        cmd, length = struct.unpack("<II", sub(commands, at, 8))
        require(length >= 8 and length % 8 == 0, "invalid load command length")
        b = sub(commands, at, length)
        at += length
        if cmd == 0x19:
            _, _, name, va, memory, file, size, _, prot, sections, _ = struct.unpack(
                "<II16s4Q4I", sub(b, 0, 72))
            require(length == 72 + sections * 80 and size <= memory and prot <= 7, "invalid segment")
            sub(data, file, size)
            flags = ((prot & 1) << 2) | (prot & 2) | ((prot & 4) >> 2)
            segments.append(Segment(name.rstrip(b"\0").decode("ascii"), va, memory, file, size, flags))
        elif cmd in (0x21, 0x2c):
            require(struct.unpack("<I", sub(b, 16, 4))[0] == 0, "encrypted Mach-O")
        elif cmd == 0x80000034:
            raise ValueError("chained fixups need a different decoder")
        elif cmd in (0x22, 0x80000022):
            require(streams is None, "duplicate dyld info")
            fields = struct.unpack("<12I", sub(b, 0, 48))[2:]
            streams = tuple(sub(data, off, length) for off, length in zip(fields[::2], fields[1::2]))
    require(at == len(commands) and segments, "invalid Mach-O command table")
    return segments, streams


def elf(data):
    e = struct.unpack("<16sHHIQQQIHHHHHH", sub(data, 0, 64))
    ident, kind, machine, version = e[:4]
    require(ident[:7] == b"\x7fELF\x02\x01\x01" and (kind, machine, version) == (3, 183, 1),
            "expected little-endian ARM64 ET_DYN")
    require(e[9] == 56 and e[10] != 0xffff, "unsupported program header table")
    table = sub(data, e[5], 56 * e[10])
    loads = []
    stack = False
    for kind, flags, off, va, _, size, memory, alignment in struct.iter_unpack("<II6Q", table):
        if kind == 1:
            require(size <= memory and alignment >= 4096 and alignment & (alignment-1) == 0
                    and (va-off) % alignment == 0, "invalid ELF LOAD range or alignment")
            sub(data, off, size)
            require(flags & 3 != 3, "writable executable ELF LOAD")
            loads.append(Segment("LOAD", va, memory, off, size, flags))
        if kind == 0x6474e551:
            require(not stack and flags & 1 == 0, "executable or duplicate stack")
            stack = True
    require(loads and stack, "missing ELF LOAD or stack descriptor")
    return loads


def audit_placement(source, target, source_segments, target_segments, selected, elf_base, page_size):
    require(page_size >= 4096 and page_size & (page_size-1) == 0, "invalid page size")
    source_by_name = {s.name: s for s in source_segments}
    require(len(source_by_name) == len(source_segments), "duplicate Mach-O segment names")
    require(selected and selected[0] in source_by_name, "missing base segment")
    source_base = source_by_name[selected[0]].va
    require((elf_base-source_base) % page_size == 0, "image slide is not page-aligned")
    for i, a in enumerate(target_segments):
        require((a.va-a.file) % page_size == 0, "ELF LOAD file/VA incongruent for page size")
        for b in target_segments[i+1:]:
            a_start = a.va // page_size
            a_end = (a.va + a.memory + page_size-1) // page_size
            b_start = b.va // page_size
            b_end = (b.va + b.memory + page_size-1) // page_size
            if max(a_start, b_start) < min(a_end, b_end):
                require((a.flags | b.flags) & 3 != 3, "W/X segments share a hardware page")
    result = []
    for name in selected:
        require(name in source_by_name, "unknown Mach-O segment")
        a = source_by_name[name]
        address = a.va-source_base+elf_base
        matching = [b for b in target_segments if b.va <= address < b.va+b.memory
                    and address+a.memory <= b.va+b.memory and b.flags == a.flags]
        require(len(matching) == 1, "wrong permissions or ELF placement for " + name)
        b = matching[0]
        offset = address-b.va+b.file
        require(offset+a.size <= b.file+b.size and sub(target, offset, a.size) == sub(source, a.file, a.size),
                "ELF payload differs for " + name)
        tail = min(a.memory-a.size, b.file+b.size-offset-a.size)
        require(not any(sub(target, offset+a.size, tail)), "nonzero memory tail for " + name)
        result.append(dict(segment=name, relative_va=a.va-source_base, elf_va=address,
                           elf_offset=offset, copied_bytes=a.size, zero_bytes=a.memory-a.size))
    return result


def rebases(stream, segments, max_slots=1_000_000):
    """Decode classic 64-bit pointer rebases. Returns (VA, file offset)."""
    if not stream:
        return []
    pos = 0
    index = -1
    offset = 0
    kind = 0
    slots = {}
    def uleb():
        nonlocal pos
        result = 0
        for shift in range(0, 70, 7):
            require(pos < len(stream), "truncated ULEB128")
            byte = stream[pos]
            pos += 1
            require(shift != 63 or byte <= 1, "ULEB128 overflow")
            result |= (byte & 127) << shift
            if byte < 128:
                return result
        raise ValueError("ULEB128 overflow")
    while pos < len(stream):
        cmd, arg = stream[pos] & 0xf0, stream[pos] & 15
        pos += 1
        times, skip = 0, 0
        if cmd == 0:
            require(not arg and not any(stream[pos:]), "unexpected bytes after rebase DONE")
            return sorted(slots.items())
        if cmd == 0x10:
            require(arg == 1, "only pointer rebase is supported")
            kind = arg
        elif cmd == 0x20:
            require(arg < len(segments), "invalid rebase segment")
            index, offset = arg, uleb()
            require(offset <= segments[index].size, "rebase offset outside file")
        elif cmd in (0x30, 0x40):
            require(index >= 0, "missing rebase segment")
            offset += uleb() if cmd == 0x30 else arg * 8
        elif cmd == 0x50:
            times = arg
        elif cmd == 0x60:
            times = uleb()
        elif cmd == 0x70:
            times, skip = 1, uleb()
        elif cmd == 0x80:
            times, skip = uleb(), uleb()
        else:
            raise ValueError("unknown dyld rebase opcode")
        if times:
            require(index >= 0 and kind == 1, "missing type or rebase segment")
            segment = segments[index]
            require(segment.flags & 2 and not segment.flags & 1, "rebase outside writable non-executable segment")
            require(times <= max_slots-len(slots), "too many rebase slots")
            require(offset + (times-1)*(8+skip)+8 <= segment.size, "rebase slot outside file")
            for _ in range(times):
                va = segment.va + offset
                require(va % 8 == 0 and va not in slots, "duplicate or unaligned rebase slot")
                slots[va] = segment.file + offset
                offset += 8 + skip
    raise ValueError("missing rebase DONE")
