"""Convert photos to the Segnafoto .sf6 format (480x720, Spectra 6 palette, 4 bpp).

Usage examples:
    python tools/converti_foto.py foto.jpg
    python tools/converti_foto.py cartella/ -o uscita/ --anteprima
    python tools/converti_foto.py cartella/ --usb E: --album vacanze

The dithering must stay identical to web/dither.js (see tools/README.md).
"""

from __future__ import annotations

import argparse
import re
import shutil
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

sys.path.insert(0, str(Path(__file__).resolve().parent))
import palette as P  # noqa: E402

IMAGE_EXT = {".jpg", ".jpeg", ".png", ".bmp", ".gif", ".tif", ".tiff", ".webp"}


# ---------- image preparation ----------

def load_image(path: Path) -> Image.Image:
    img = Image.open(path)
    img = ImageOps.exif_transpose(img)
    if img.mode in ("RGBA", "LA", "P"):
        img = img.convert("RGBA")
        bg = Image.new("RGBA", img.size, (255, 255, 255, 255))
        img = Image.alpha_composite(bg, img)
    return img.convert("RGB")


def fit_image(img: Image.Image, fit_inside: bool = False,
              centering: tuple[float, float] = (0.5, 0.5)) -> Image.Image:
    """'Fill' crop to 480x720 (centering as in ImageOps.fit), or 'fit' with white bands when fit_inside is True."""
    size = (P.WIDTH, P.HEIGHT)
    if not fit_inside:
        return ImageOps.fit(img, size, Image.LANCZOS, centering=centering)
    inner = ImageOps.contain(img, size, Image.LANCZOS)
    canvas = Image.new("RGB", size, (255, 255, 255))
    canvas.paste(inner, ((size[0] - inner.width) // 2, (size[1] - inner.height) // 2))
    return canvas


def adjust(rgb: np.ndarray, saturation: float = 1.0, contrast: float = 1.0) -> np.ndarray:
    """Contrast then saturation on 8-bit sRGB. Same float64 operations as web/dither.js adjust()."""
    if saturation == 1.0 and contrast == 1.0:
        return rgb
    v = rgb.astype(np.float64)
    if contrast != 1.0:
        v = (v - 128.0) * contrast + 128.0
    if saturation != 1.0:
        y = v[..., 0] * 0.299 + v[..., 1] * 0.587 + v[..., 2] * 0.114
        y = y[..., None]
        v = y + (v - y) * saturation
    v = np.floor(np.clip(v, 0.0, 255.0) + 0.5)
    return v.astype(np.uint8)


def tone(rgb: np.ndarray, lut=None) -> np.ndarray:
    """Tone curve as a 256-entry table (default P.TONE_LUT). Same as web/dither.js tone()."""
    lut = P.TONE_LUT if lut is None else lut
    if all(v == i for i, v in enumerate(lut)):
        return rgb
    return np.array(lut, dtype=np.uint8)[rgb]


# ---------- dithering ----------

def panel_luts(palette=P.PALETTE) -> list[list[int]]:
    """Per channel: sRGB 8 bit -> linear light squeezed between the panel's black and white.

    Pure white (255) lands exactly on the panel white and pure black on the panel black, so the
    error diffusion only spends ink on what the panel can actually show. Identity with an ideal palette.
    """
    rgb = {i: c for _, i, c in palette}
    black, white = rgb[P.BLACK_INDEX], rgb[P.WHITE_INDEX]
    luts = []
    for c in range(3):
        lo = P.SRGB_TO_LIN[black[c]]
        span = P.SRGB_TO_LIN[white[c]] - lo
        luts.append([lo + (v * span + P.LIN_MAX // 2) // P.LIN_MAX for v in P.SRGB_TO_LIN])
    return luts



def dither(rgb: np.ndarray, serpentine: bool = True, palette=P.PALETTE) -> np.ndarray:
    """Integer Floyd-Steinberg in linear RGB against the inks as seen on the panel.

    rgb: HxWx3 uint8 -> HxW palette indices (uint8).
    """
    h, w, _ = rgb.shape
    luts = [np.array(t, dtype=np.int64) for t in panel_luts(palette)]
    lin = np.stack([luts[c][rgb[..., c]] for c in range(3)], axis=-1).reshape(-1).tolist()
    pal = [(P.SRGB_TO_LIN[r], P.SRGB_TO_LIN[g], P.SRGB_TO_LIN[b]) for _, _, (r, g, b) in palette]
    idx = [i for _, i, _ in palette]
    top = P.LIN_MAX
    out = bytearray(w * h)
    stride = (w + 2) * 3
    cur = [0] * stride
    nxt = [0] * stride
    for y in range(h):
        rev = serpentine and (y & 1)
        d = -1 if rev else 1
        xs = range(w - 1, -1, -1) if rev else range(w)
        row = y * w
        for x in xs:
            p = (row + x) * 3
            e = (x + 1) * 3
            r = lin[p] + cur[e]
            g = lin[p + 1] + cur[e + 1]
            b = lin[p + 2] + cur[e + 2]
            r = 0 if r < 0 else (top if r > top else r)
            g = 0 if g < 0 else (top if g > top else g)
            b = 0 if b < 0 else (top if b > top else b)
            best = 0
            bd = -1
            for k, (pr, pg, pb) in enumerate(pal):
                dr = r - pr
                dg = g - pg
                db = b - pb
                dist = dr * dr + dg * dg + db * db
                if bd < 0 or dist < bd:
                    bd = dist
                    best = k
            out[row + x] = idx[best]
            pr, pg, pb = pal[best]
            for c, err in ((0, r - pr), (1, g - pg), (2, b - pb)):
                cur[e + d * 3 + c] += (err * 7) >> 4
                nxt[e - d * 3 + c] += (err * 3) >> 4
                nxt[e + c] += (err * 5) >> 4
                nxt[e + d * 3 + c] += err >> 4
        cur, nxt = nxt, [0] * stride
    return np.frombuffer(bytes(out), dtype=np.uint8).reshape(h, w)


# ---------- .sf6 encode / decode ----------

def header(flags: int = 0) -> bytes:
    return struct.pack("<4sBBHHB5x", P.MAGIC, P.VERSION, P.BPP, P.WIDTH, P.HEIGHT, flags)


def pack(indices: np.ndarray, flags: int = 0) -> bytes:
    """Two pixels per byte, high nibble = left pixel."""
    flat = indices.astype(np.uint8).reshape(-1)
    data = (flat[0::2] << 4) | flat[1::2]
    return header(flags) + data.tobytes()


def decode(sf6: bytes) -> tuple[np.ndarray, int]:
    if len(sf6) != P.FILE_SIZE:
        raise ValueError(f"lunghezza {len(sf6)} != {P.FILE_SIZE}")
    magic, ver, bpp, w, h, flags = struct.unpack_from("<4sBBHHB", sf6)
    if magic != P.MAGIC or ver != P.VERSION or bpp != P.BPP or (w, h) != (P.WIDTH, P.HEIGHT):
        raise ValueError("header .sf6 non valido")
    data = np.frombuffer(sf6, dtype=np.uint8, offset=P.HEADER_SIZE)
    idx = np.empty(data.size * 2, dtype=np.uint8)
    idx[0::2] = data >> 4
    idx[1::2] = data & 0x0F
    return idx.reshape(P.HEIGHT, P.WIDTH), flags


def preview(sf6: bytes) -> Image.Image:
    """PNG-ready image with the palette colours."""
    idx, _ = decode(sf6)
    lut = np.zeros((16, 3), dtype=np.uint8)
    for _, i, rgb in P.PALETTE:
        lut[i] = rgb
    return Image.fromarray(lut[idx], "RGB")


def convert_image(img: Image.Image, *, fit_inside: bool = False,
                  saturation: float = P.SATURAZIONE_PREDEFINITA,
                  contrast: float = P.CONTRASTO_PREDEFINITO, s_curve: float = P.CURVA_S_PREDEFINITA,
                  midtone_gamma: float = P.GAMMA_MEZZITONI_PREDEFINITO,
                  serpentine: bool = True, locked: bool = False) -> bytes:
    sized = fit_image(img, fit_inside)
    rgb = adjust(np.asarray(sized, dtype=np.uint8), saturation, contrast)
    rgb = tone(rgb, P.tone_lut(s_curve, midtone_gamma))
    return pack(dither(rgb, serpentine), P.FLAG_LOCKED if locked else 0)


# ---------- CLI ----------

def safe_name(stem: str) -> str:
    """ASCII-only file name for FAT and the firmware."""
    s = re.sub(r"[^A-Za-z0-9_-]+", "_", stem).strip("_")
    return s or "foto"


def collect_inputs(paths: list[str]) -> list[Path]:
    files: list[Path] = []
    for p in map(Path, paths):
        if p.is_dir():
            files += sorted(f for f in p.iterdir() if f.suffix.lower() in IMAGE_EXT)
        elif p.is_file():
            files.append(p)
        else:
            raise SystemExit(f"non trovato: {p}")
    if not files:
        raise SystemExit("nessuna immagine da convertire")
    return files


def usb_folder(drive: str, album: str) -> Path:
    root = Path(drive if not re.fullmatch(r"[A-Za-z]:", drive) else drive + "/")
    if not root.exists():
        raise SystemExit(f"unità non trovata: {drive}")
    folder = root / "FOTO"
    if album:
        folder /= safe_name(album)
    folder.mkdir(parents=True, exist_ok=True)
    return folder


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Converte foto nel formato .sf6 del Segnafoto (480x720, 6 colori).")
    ap.add_argument("ingresso", nargs="+", help="file immagine o cartelle")
    ap.add_argument("-o", "--uscita", default="sf6", help="cartella di uscita (default: ./sf6)")
    ap.add_argument("--adatta", action="store_true", help="foto intera con bande bianche invece del ritaglio")
    ap.add_argument("--saturazione", type=float, default=P.SATURAZIONE_PREDEFINITA,
                    help=f"1.0 = invariata (default {P.SATURAZIONE_PREDEFINITA}, in palette.py)")
    ap.add_argument("--contrasto", type=float, default=P.CONTRASTO_PREDEFINITO,
                    help=f"1.0 = invariato (default {P.CONTRASTO_PREDEFINITO}, in palette.py)")
    ap.add_argument("--curva-s", type=float, default=P.CURVA_S_PREDEFINITA,
                    help=f"curva a S 0..1, 0 = nessuna (default {P.CURVA_S_PREDEFINITA}, in palette.py)")
    ap.add_argument("--gamma-mezzitoni", type=float, default=P.GAMMA_MEZZITONI_PREDEFINITO,
                    help=f"<1 schiarisce i mezzitoni (default {P.GAMMA_MEZZITONI_PREDEFINITO}, in palette.py)")
    ap.add_argument("--no-serpentina", action="store_true", help="Floyd-Steinberg classico, righe tutte da sinistra")
    ap.add_argument("--bloccata", action="store_true", help="imposta il flag 'foto bloccata'")
    ap.add_argument("--anteprima", action="store_true", help="salva anche <nome>_anteprima.png")
    ap.add_argument("--usb", metavar="UNITA", help="copia in <UNITA>/FOTO/<album>/ (es. E:)")
    ap.add_argument("--album", default="", help="sottocartella di FOTO/ (default: FOTO/ stessa)")
    a = ap.parse_args(argv)

    files = collect_inputs(a.ingresso)
    out_dir = Path(a.uscita)
    out_dir.mkdir(parents=True, exist_ok=True)
    dest = usb_folder(a.usb, a.album) if a.usb else None

    for f in files:
        sf6 = convert_image(load_image(f), fit_inside=a.adatta, saturation=a.saturazione,
                            contrast=a.contrasto, s_curve=a.curva_s, midtone_gamma=a.gamma_mezzitoni,
                            serpentine=not a.no_serpentina, locked=a.bloccata)
        name = safe_name(f.stem)
        target = out_dir / f"{name}.sf6"
        target.write_bytes(sf6)
        msg = f"{f.name} -> {target}"
        if a.anteprima:
            preview(sf6).save(out_dir / f"{name}_anteprima.png")
        if dest:
            shutil.copyfile(target, dest / target.name)
            msg += f" -> {dest / target.name}"
        print(msg)
    return 0


if __name__ == "__main__":
    sys.exit(main())
