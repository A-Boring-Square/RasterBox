#!/usr/bin/env python3
# Copyright (c) 2026 A-Boring-Square
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

import argparse
import math
import os
import struct
from dataclasses import dataclass
from typing import List

META_MAGIC = 0x4D474252 # "RBGM"
CART_MAGIC = 0x54524352 # "RCRT"
VERSION = 1
MAX_GAMES = 64
SECTOR_SIZE = 512

@dataclass
class Cartridge:
    title: str
    author: str
    code_raw: bytes
    asset_raw: bytes
    save_raw: bytes

def pad_sector(data: bytes) -> bytes:
    rem = len(data) % SECTOR_SIZE
    return data if rem == 0 else data + b"\x00" * (SECTOR_SIZE - rem)

def parse_cartridge_spec(spec: str) -> Cartridge:
    """
    format: game.bin[:Title[:Author[:assets.bin[:save_kb]]]]
    """
    parts = spec.split(":")
    bin_path = parts[0]

    if not os.path.isfile(bin_path):
        raise FileNotFoundError(f"Game binary not found: {bin_path}")

    default_title = os.path.splitext(os.path.basename(bin_path))[0].upper()
    title = (parts[1] if len(parts) > 1 and parts[1] else default_title)[:31]
    author = (parts[2] if len(parts) > 2 and parts[2] else "UNKNOWN")[:27]
    asset_path = parts[3] if len(parts) > 3 and parts[3] else ""
    save_kb = int(parts[4]) if len(parts) > 4 and parts[4] else 4

    with open(bin_path, "rb") as f:
        code_raw = f.read()

    if asset_path:
        if not os.path.isfile(asset_path):
            raise FileNotFoundError(f"Asset blob not found: {asset_path}")
        
        with open(asset_path, "rb") as f:
            asset_raw = f.read()
    
    else:
        asset_raw = b""

    save_sectors = max(1, math.ceil((save_kb * 1024) / SECTOR_SIZE))
    save_raw = b"\x00" * (save_sectors * SECTOR_SIZE)

    return Cartridge(
        title=title,
        author=author,
        code_raw=code_raw,
        asset_raw=asset_raw,
        save_raw=save_raw,
    )

def find_metadata_offset(data: bytes) -> int:
    """
    finds the byte offset of the RasterMetadataHeader ("RBGM")
    works on both standalone fs.img (offset 0) and full disk images (after OS).
    """
    total_sectors = len(data) // SECTOR_SIZE

    for lba in range(total_sectors):
        off = lba * SECTOR_SIZE
        magic, version = struct.unpack_from("<II", data, off)

        if magic == META_MAGIC and version == VERSION:
            return off
    
    raise ValueError("Could not locate valid RasterBoxFS METADATA header in file.")

def read_cartridges(data: bytes) -> tuple[bytes, List[Cartridge], int]:
    """
    returns (prefix_before_fs, cartridges, original_file_size).
    """
    meta_off = find_metadata_offset(data)
    prefix = data[:meta_off]

    magic, version, game_count, metadata_sectors = struct.unpack_from("<IIII", data, meta_off)

    if magic != META_MAGIC or version != VERSION:
        raise ValueError("Invalid RasterFS metadata header.")

    games_base_off = meta_off + (metadata_sectors * SECTOR_SIZE)
    cartridges: List[Cartridge] = []

    for i in range(game_count):
        entry_off = meta_off + SECTOR_SIZE + (i * 64)
        title_b, author_b, start_lba = struct.unpack_from("<32s28sI", data, entry_off)
        title = title_b.split(b"\x00", 1)[0].decode("ascii", errors="replace")
        author = author_b.split(b"\x00", 1)[0].decode("ascii", errors="replace")

        blk_off = games_base_off + (start_lba * SECTOR_SIZE)
        c_magic, code_bytes, code_sectors, asset_bytes, asset_sectors, save_sectors = struct.unpack_from(
            "<IIIIII", data, blk_off
        )

        if c_magic != CART_MAGIC:
            raise ValueError(f"Corrupt cartridge header for '{title}'")

        code_start = blk_off + SECTOR_SIZE
        code_raw = data[code_start : code_start + code_bytes]

        asset_start = code_start + (code_sectors * SECTOR_SIZE)
        asset_raw = data[asset_start : asset_start + asset_bytes]

        save_start = asset_start + (asset_sectors * SECTOR_SIZE)
        save_raw = data[save_start : save_start + (save_sectors * SECTOR_SIZE)]

        cartridges.append(
            Cartridge(
                title=title,
                author=author,
                code_raw=code_raw,
                asset_raw=asset_raw,
                save_raw=save_raw,
            )
        )

    return prefix, cartridges, len(data)

def serialize_fs(cartridges: List[Cartridge]) -> bytes:
    if len(cartridges) > MAX_GAMES:
        raise ValueError(f"Too many games ({len(cartridges)} > {MAX_GAMES})")

    meta_entries = bytearray()
    games_blob = bytearray()
    current_lba_offset = 0

    for cart in cartridges:
        code_padded = pad_sector(cart.code_raw)
        code_sectors = len(code_padded) // SECTOR_SIZE

        asset_padded = pad_sector(cart.asset_raw)
        asset_sectors = len(asset_padded) // SECTOR_SIZE

        save_padded = pad_sector(cart.save_raw)
        save_sectors = len(save_padded) // SECTOR_SIZE

        meta_entries.extend(
            struct.pack(
                "<32s28sI",
                cart.title[:31].encode("ascii", errors="replace"),
                cart.author[:27].encode("ascii", errors="replace"),
                current_lba_offset,
            )
        )

        cart_header = struct.pack(
            "<IIIIII488s",
            CART_MAGIC,
            len(cart.code_raw),
            code_sectors,
            len(cart.asset_raw),
            asset_sectors,
            save_sectors,
            b"\x00" * 488,
        )

        games_blob.extend(cart_header)
        games_blob.extend(code_padded)
        games_blob.extend(asset_padded)
        games_blob.extend(save_padded)

        current_lba_offset += 1 + code_sectors + asset_sectors + save_sectors

    meta_entries.extend(b"\x00" * ((MAX_GAMES * 64) - len(meta_entries)))
    metadata_sectors = 1 + (len(meta_entries) // SECTOR_SIZE)

    meta_header = struct.pack(
        "<IIII496s",
        META_MAGIC,
        VERSION,
        len(cartridges),
        metadata_sectors,
        b"\x00" * 496,
    )

    return bytes(meta_header + meta_entries + games_blob)

def write_output(path: str, prefix: bytes, fs_blob: bytes, min_total_size: int = 0) -> None:
    combined = prefix + fs_blob

    if min_total_size > len(combined):
        combined += b"\x00" * (min_total_size - len(combined))

    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)

    with open(path, "wb") as f:
        f.write(combined)

def cmd_make_disk(args: argparse.Namespace) -> None:
    if not os.path.isfile(args.os_bin):
        raise FileNotFoundError(f"Pre-built OS binary not found: {args.os_bin}")

    with open(args.os_bin, "rb") as f:
        os_data = pad_sector(f.read())

    cartridges = [parse_cartridge_spec(spec) for spec in args.games]
    fs_blob = serialize_fs(cartridges)
    target_size = args.size_mb * 1024 * 1024

    write_output(args.output, os_data, fs_blob, target_size)
    print(f"[RasterFS] Built disk image {args.output} ({args.size_mb} MB) with {len(cartridges)} game(s)")

def cmd_create(args: argparse.Namespace) -> None:
    cartridges = [parse_cartridge_spec(spec) for spec in args.games]
    fs_blob = serialize_fs(cartridges)
    write_output(args.output, b"", fs_blob)
    print(f"[RasterFS] Created {args.output} ({len(cartridges)} game(s), {len(fs_blob) // SECTOR_SIZE} sectors)")

def cmd_add(args: argparse.Namespace) -> None:
    with open(args.target, "rb") as f:
        data = f.read()

    prefix, cartridges, orig_size = read_cartridges(data)

    for spec in args.games:
        new_cart = parse_cartridge_spec(spec)
        replaced = False

        for idx, existing in enumerate(cartridges):
            if existing.title.lower() == new_cart.title.lower():
                if args.preserve_saves and len(existing.save_raw) == len(new_cart.save_raw):
                    new_cart.save_raw = existing.save_raw
                
                cartridges[idx] = new_cart
                replaced = True
                print(f"[RasterBoxFS] Updated '{new_cart.title}'")
                break
        
        if not replaced:
            cartridges.append(new_cart)
            print(f"[RasterBoxFS] Added '{new_cart.title}'")

    fs_blob = serialize_fs(cartridges)
    min_size = orig_size if len(prefix) > 0 else 0
    write_output(args.target, prefix, fs_blob, min_size)

def cmd_remove(args: argparse.Namespace) -> None:
    with open(args.target, "rb") as f:
        data = f.read()

    prefix, cartridges, orig_size = read_cartridges(data)
    before = len(cartridges)

    targets = set(args.games)
    kept: List[Cartridge] = []

    for idx, cart in enumerate(cartridges):
        if str(idx) in targets or cart.title in targets:
            print(f"[RasterBoxFS] Removed [{idx}] '{cart.title}'")
        
        else:
            kept.append(cart)

    if len(kept) == before:
        print("[RasterBoxFS] Warning: No matching games found.")
        return

    fs_blob = serialize_fs(kept)
    min_size = orig_size if len(prefix) > 0 else 0
    write_output(args.target, prefix, fs_blob, min_size)

def cmd_list(args: argparse.Namespace) -> None:
    with open(args.target, "rb") as f:
        data = f.read()

    _, cartridges, _ = read_cartridges(data)
    print(f"Cartridges in {args.target} ({len(cartridges)}/{MAX_GAMES}):")

    if not cartridges:
        print("  (none)")
    
    for idx, c in enumerate(cartridges):
        print(
            f"  [{idx}] {c.title:<24} by {c.author:<16} | "
            f"Code: {len(c.code_raw):>6} B | Assets: {len(c.asset_raw):>6} B | Save: {len(c.save_raw) // 1024} KB"
        )

def main() -> None:
    parser = argparse.ArgumentParser(description="RasterBox Disk & Cartridge Tool")
    sub = parser.add_subparsers(dest="command", required=True)

    # make-disk (from pre built rasterbox.img)
    p_disk = sub.add_parser("make-disk", help="Create a bootable disk image from a pre built os.bin and games")
    p_disk.add_argument("os_bin", help="Pre built OS binary (stage1 + stage2 + kernel)")
    p_disk.add_argument("output", help="Output bootable disk image path (e.g., rasterbox.img)")
    p_disk.add_argument("--size-mb", type=int, default=64, help="Total disk image size in MB (default: 64)")
    p_disk.add_argument("games", nargs="*", help="Cartridge specs: game.bin[:Title[:Author[:assets.bin[:save_kb]]]]")
    p_disk.set_defaults(func=cmd_make_disk)

    # create (standalone fs.img for Makefile)
    p_create = sub.add_parser("create", help="Create a standalone METADATA | GAMES filesystem image")
    p_create.add_argument("output", help="Output path (e.g., build/fs.img)")
    p_create.add_argument("games", nargs="*", help="Cartridge specs: game.bin[:Title[:Author[:assets.bin[:save_kb]]]]")
    p_create.set_defaults(func=cmd_create)

    # add
    p_add = sub.add_parser("add", help="Add or update games in an existing fs.img or disk image")
    p_add.add_argument("target", help="Target fs.img or rasterbox.img")
    p_add.add_argument("--preserve-saves", action="store_true", help="Keep existing save data when updating a game")
    p_add.add_argument("games", nargs="+", help="Cartridge specs: game.bin[:Title[:Author[:assets.bin[:save_kb]]]]")
    p_add.set_defaults(func=cmd_add)

    # remove
    p_rm = sub.add_parser("remove", help="Remove games by title or index from fs.img or disk image")
    p_rm.add_argument("target", help="Target fs.img or rasterbox.img")
    p_rm.add_argument("games", nargs="+", help="Game titles or numeric indices to remove")
    p_rm.set_defaults(func=cmd_remove)

    # list
    p_ls = sub.add_parser("list", help="List games stored in fs.img or disk image")
    p_ls.add_argument("target", help="Target fs.img or rasterbox.img")
    p_ls.set_defaults(func=cmd_list)

    args = parser.parse_args()
    args.func(args)

if __name__ == "__main__":
    main()