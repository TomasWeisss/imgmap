# /// script
# requires-python = ">=3.10"
# dependencies = ["numpy"]
# ///
"""Convert the Python prototype's outputs (data.json + embeddings.npy) into the phase 0 binary formats.

Writes items.bin, embeddings.bin and layout.bin as described in docs/Formats.md. Temporary: from phase 7
the C++ indexer writes these files itself.

    uv run scripts/write_phase0.py --viewer D:/Data/ScreenshotArchive/_viewer --out data
"""
import argparse, json, os, struct, sys, uuid
from pathlib import Path

import numpy as np

VERSION = 1
HEADER = struct.Struct("<8sQQ16sQQQ")  # magic, version, header size, generation id, count, record size, strings size
assert HEADER.size == 64

ITEM = np.dtype([("path", "<u8"), ("mtime", "<i8"), ("size", "<u8"), ("width", "<u4"), ("height", "<u4")])
POS = np.dtype([("x", "<f8"), ("y", "<f8")])
assert ITEM.itemsize == 32 and POS.itemsize == 16


def write_file(path: Path, magic: bytes, gen_id: bytes, records: np.ndarray, strings: bytes = b""):
    """Header + records + strings, written to a temp file and renamed over the target."""
    record_size = records.itemsize if records.ndim == 1 else records[0].nbytes
    header = HEADER.pack(magic, VERSION, HEADER.size, gen_id, len(records), record_size, len(strings))
    tmp = path.with_suffix(path.suffix + ".tmp")
    with open(tmp, "wb") as f:
        f.write(header)
        f.write(np.ascontiguousarray(records).tobytes())
        f.write(strings)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)
    expected = HEADER.size + len(records) * record_size + len(strings)
    assert path.stat().st_size == expected, f"{path}: size mismatch"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--viewer", type=Path, default=Path("D:/Data/ScreenshotArchive/_viewer"),
                    help="prototype _viewer folder (contains data.json and embeddings.npy; media is in its parent)")
    ap.add_argument("--out", type=Path, default=Path(__file__).resolve().parent.parent / "data")
    ap.add_argument("--videos", action="store_true", help="also include the prototype's video entries")
    args = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")  # paths contain e.g. U+202F (macOS screenshot names)

    archive = args.viewer.resolve().parent
    items = json.loads((args.viewer / "data.json").read_text(encoding="utf-8"))["items"]
    emb = np.load(args.viewer / "embeddings.npy")
    assert emb.shape[0] == len(items), f"embeddings rows {emb.shape[0]} != items {len(items)}"
    assert emb.shape[1] == 768, f"expected 768-d embeddings, got {emb.shape[1]}"

    keep = [i for i, m in enumerate(items) if args.videos or m.get("kind") != "video"]
    n = len(keep)

    item_recs = np.zeros(n, ITEM)
    pos_recs = np.zeros(n, POS)
    emb_recs = emb[keep].astype("<f2")
    strings = bytearray(b"\0")  # offset 0 = empty string = tombstone
    tombstones = 0

    for row, src in enumerate(keep):
        m = items[src]
        path = os.path.abspath(archive / m["path"])  # absolute, native separators
        pos_recs[row] = (m["x"], m["y"])
        try:
            st = os.stat(path)
        except FileNotFoundError:
            tombstones += 1  # keep the row so indices stay aligned; record stays zeroed
            emb_recs[row] = 0
            pos_recs[row] = (0.0, 0.0)
            continue
        item_recs[row] = (len(strings), st.st_mtime_ns // 100, st.st_size, m["w"], m["h"])
        strings += path.encode("utf-8") + b"\0"

    args.out.mkdir(parents=True, exist_ok=True)
    gen_id = uuid.uuid4().bytes  # Items generation; the derived files store the same ID as their source
    write_file(args.out / "items.bin", b"IMGMAPIM", gen_id, item_recs, bytes(strings))
    write_file(args.out / "embeddings.bin", b"IMGMAPEM", gen_id, emb_recs)
    write_file(args.out / "layout.bin", b"IMGMAPML", gen_id, pos_recs)

    print(f"wrote {n} items ({tombstones} tombstones, {len(items) - n} videos skipped) to {args.out}")
    print(f"generation id {uuid.UUID(bytes=gen_id)}, strings {len(strings)} B")
    print("first 10 (compare with the C++ reader):")
    for row in range(min(10, n)):
        r, p = item_recs[row], pos_recs[row]
        off = int(r["path"])
        path = bytes(strings[off:strings.index(0, off)]).decode("utf-8") if off else "<tombstone>"
        print(f"  [{row}] {r['width']}x{r['height']} {r['size']} B mtime={r['mtime']} "
              f"pos=({p['x']:.4f}, {p['y']:.4f}) emb[0..3]={emb_recs[row][:3].astype(float).round(4).tolist()} {path}")


if __name__ == "__main__":
    main()
