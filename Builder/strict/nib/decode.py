"""Read the pinned build's NIBArchive roots and UIKit connection tables.

No class loading, rendering or callbacks. IDs are local to a single archive.
Only the fields and scalar layouts present in the four supplied NIBs are supported.
"""
import hashlib
import json
import math
from pathlib import Path
import plistlib
import struct
import zipfile


ROOT = Path(__file__).resolve().parents[2]
IPA = ROOT / "World_of_Goo_1.6_ios_8.0.ipa"
SHA256 = "0e6bd92cef73e5ff98b6ac765df7fcef4e69ccf241423612f7921c390617d835"
APP = "Payload/wog.app/"
EVIDENCE = ROOT / "evidence/strict/nib"
EMPTY = "UINibEncoderEmptyKey"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


class Reader:
    def __init__(self, data, start, end):
        require(0 <= start < end <= len(data), "invalid table bounds")
        self.data, self.pos, self.end = data, start, end

    def take(self, n):
        start = self.pos
        require(0 <= n <= self.end - start, f"short field at {start:#x}")
        self.pos += n
        return self.data[start:self.pos]

    def scalar(self, fmt):
        return struct.unpack("<" + fmt, self.take(struct.calcsize("<" + fmt)))[0]

    def index(self):
        # This format uses bit 7 to mark the final byte of an index.
        n = 0
        for shift in range(0, 35, 7):
            part = self.scalar("B")
            n |= (part & 127) << shift
            if part & 128:
                require(n <= 0xffffffff and (shift == 0 or part != 128), "invalid compact index")
                return n
        raise ValueError("unterminated compact index")

    def done(self):
        require(self.pos == self.end, f"unconsumed data at {self.pos:#x}")


def read_value(r, tag, key, count):
    if tag in (0, 1):
        return r.scalar("B" if tag == 0 else "H")
    if tag in (4, 5):
        return tag == 5
    if tag == 6:
        value = r.scalar("f")
        require(math.isfinite(value), "nonfinite scalar")
        return value
    if tag == 8:
        data = r.take(r.index())
        if key in ("NS.bytes", "NSRGB"):
            return data.decode("utf8")
        arity = {"UIBounds": 4, "UICenter": 2}.get(key)
        require(arity and len(data) == 1 + 8 * arity and data[0] == 7, "unknown NIB data field")
        values = list(struct.unpack_from(f"<{arity}d", data, 1))
        require(all(map(math.isfinite, values)), "nonfinite geometry")
        return values
    if tag == 10:
        target = r.scalar("I")
        require(target < count, "bad object reference")
        return {"ref": target}
    raise ValueError(f"unsupported tag {tag} at {r.pos-1:#x}")


def decode_nib(data):
    require(len(data) >= 50 and data[:10] == b"NIBArchive", "not a NIBArchive")
    version, coder, no, po, nk, pk, nv, pv, nc, pc = struct.unpack_from("<10I", data, 10)
    require((version, coder) == (1, 9), "unsupported NIBArchive version")
    require(50 == po < pk < pv < pc < len(data), "invalid table order")
    require(0 < no <= (pk-po)//3 and 0 < nk <= (pv-pk)//2 and
            0 < nv <= (pc-pv)//2 and 0 < nc <= (len(data)-pc)//3, "invalid table counts")
    r = Reader(data, pc, len(data))
    classes = []
    for _ in range(nc):
        size, extra_count = r.index(), r.index()
        extra = [r.scalar("I") for _ in range(extra_count)]
        name = r.take(size)
        require(size >= 2 and name[-1] == 0 and 0 not in name[:-1], "malformed class")
        classes.append({"name": name[:-1].decode("utf8"), "extraWords": extra})
    r.done()
    r = Reader(data, pk, pv)
    keys = [r.take(r.index()).decode("utf8") for _ in range(nk)]
    r.done()
    require(len(set(keys)) == nk and all(keys), "malformed key table")
    r = Reader(data, pv, pc)
    values = []
    for _ in range(nv):
        offset = r.pos
        k, tag = r.index(), r.scalar("B")
        require(k < nk, "bad key index")
        values.append(dict(offset=offset, key=keys[k], tag=tag, value=read_value(r, tag, keys[k], no)))
    r.done()
    r = Reader(data, po, pk)
    objects, next_index = [], 0
    for i in range(no):
        offset = r.pos
        klass, start, length = r.index(), r.index(), r.index()
        require(klass < nc and start == next_index and length <= nv-start, "invalid object span")
        next_index += length
        name = classes[klass]["name"]
        fields = {}
        obj = {"id": i, "class": name, "archiveClass": name, "offset": offset,
               "firstValue": start, "valueCount": length, "fields": fields}
        if name in ("NSArray", "NSMutableArray"):
            obj["items"] = []
        for field in values[start:next_index]:
            key, value = field["key"], field["value"]
            if key == EMPTY:
                require("items" in obj and isinstance(value, dict), "unsupported collection")
                obj["items"].append(value["ref"])
            else:
                require(key not in fields, "duplicate named field")
                fields[key] = value
        objects.append(obj)
    r.done()
    require(next_index == nv and objects[0]["class"] == "NSObject", "invalid NIB root")

    def ref(obj, key):
        v = obj["fields"].get(key)
        require(isinstance(v, dict), f"missing reference {key} on {obj['id']}")
        return v["ref"]

    def string(obj, key):
        item = objects[ref(obj, key)]
        require(item["archiveClass"] == "NSString" and "NS.bytes" in item["fields"], "expected string")
        return item["fields"]["NS.bytes"]

    for obj in objects:
        if obj["class"] == "UIClassSwapper":
            obj["class"] = string(obj, "UIClassName")
            obj["originalClass"] = string(obj, "UIOriginalClassName")
        elif obj["class"] == "UIProxyObject":
            obj["proxy"] = string(obj, "UIProxiedObjectIdentifier")
        elif obj["class"] == "NSString":
            obj["text"] = obj["fields"]["NS.bytes"]
        if "UINibName" in obj["fields"]:
            obj["nibName"] = string(obj, "UINibName")
    arrays = {}
    for key in objects[0]["fields"]:
        array = objects[ref(objects[0], key)]
        require("items" in array, "expected array in NIB root")
        arrays[key] = array["items"]
    outlets = []
    for i in arrays["UINibConnectionsKey"]:
        obj = objects[i]
        require(obj["class"] == "UIRuntimeOutletConnection", "unsupported connection")
        source, dest = ref(obj, "UISource"), ref(obj, "UIDestination")
        require(source in arrays["UINibObjectsKey"] and dest in arrays["UINibObjectsKey"],
                "outlet endpoint outside object graph")
        outlets.append(dict(id=i, source=source, destination=dest, label=string(obj, "UILabel")))
    edges = []
    for obj in objects:
        start = obj["firstValue"]
        for field in values[start:start + obj["valueCount"]]:
            if field["tag"] == 10:
                edges.append(dict(source=obj["id"], destination=field["value"]["ref"],
                                  key=field["key"], offset=field["offset"]))
    reachable = {0}
    while True:
        expanded = reachable | {edge["destination"] for edge in edges if edge["source"] in reachable}
        if expanded == reachable:
            break
        reachable = expanded
    require(len(reachable) == no, "unreachable object in supplied NIB")
    return dict(sha256=digest(data), archiveVersion=version, coderVersion=coder, byteCount=len(data),
                classes=classes, keys=keys, values=values, objects=objects, edges=edges,
                roots=arrays, outlets=outlets, topLevel=arrays["UINibTopLevelObjectsKey"],
                visibleWindows=arrays["UINibVisibleWindowsKey"])


def decode_ipa(path=IPA):
    """Return the selected main graph and a separate full evidence record."""
    with Path(path).open("rb") as stream:
        require(hashlib.file_digest(stream, "sha256").hexdigest() == SHA256, "unexpected IPA")
        with zipfile.ZipFile(stream) as z:
            names = [n[len(APP):] for n in z.namelist() if n.startswith(APP)]
            require(len(set(names)) == len(names), "duplicate application entry")
            info_data = z.read(APP + "Info.plist")
            info = plistlib.loads(info_data)
            require(info["CFBundleVersion"] == "105" and info["CFBundleShortVersionString"] == "1.6",
                    "wrong build")
            nibs = {n: decode_nib(z.read(APP + n)) for n in sorted(names) if n.endswith(".nib")}
            board = info["UILaunchStoryboardName"] + ".storyboardc/"
            board_data = z.read(APP + board + "Info.plist")
    main = info["NSMainNibFile"] + ".nib"
    require(main == info["NSMainNibFile~ipad"] + ".nib", "main NIB differs between devices")
    selected = nibs[main]
    relevant = {k: v for k, v in info.items() if k.startswith(("NSMainNibFile", "UIInterfaceOrientation",
                "UISupportedInterfaceOrientations", "UIRequired", "UIRequires")) or k in (
                "CFBundleIdentifier", "CFBundleExecutable", "CFBundleVersion", "CFBundleShortVersionString",
                "UIDeviceFamily", "UIStatusBarHidden", "UILaunchStoryboardName", "MinimumOSVersion")}
    launch = dict(ipaSha256=SHA256, mainNib=main, mainNibSha256=selected["sha256"],
                  info=relevant, infoSha256=digest(info_data))
    for key in ("objects", "outlets", "topLevel", "visibleWindows"):
        launch[key] = selected[key]
    startup = plistlib.loads(board_data)
    entry = startup["UIStoryboardDesignatedEntryPointIdentifier"]
    controller = board + startup["UIViewControllerIdentifiersToNibNames"][entry] + ".nib"
    views = [board + obj["nibName"] + ".nib" for obj in nibs[controller]["objects"] if "nibName" in obj]
    require(views and all(n in nibs and n != main for n in views), "missing storyboard view")
    storyboard = dict(info=startup, infoSha256=digest(board_data), controller=controller, views=views)
    report = dict(ipaSha256=SHA256, mainNib=main, storyboard=storyboard, archives=nibs,
                  scope="Serialized UIKit object graph only. No Objective-C execution or callback ordering inferred.")
    return launch, report


def main():
    launch, report = decode_ipa()
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    for name, obj in (("launch", launch), ("archives", report)):
        (EVIDENCE / (name + ".json")).write_text(
            json.dumps(obj, indent=2, ensure_ascii=False, allow_nan=False) + "\n", encoding="utf8", newline="\n")
    for name, graph in report["archives"].items():
        print(name, len(graph["objects"]), "objects,", len(graph["outlets"]), "outlets")
    print(launch["mainNib"], launch["outlets"])


if __name__ == "__main__":
    main()
