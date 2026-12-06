"""Prepare a whole folder of photos for the Segnafoto USB drive.

Every photo gets its own automatic framing, contrast, saturation and sharpening, then the same
dithering and .sf6 writer as converti_foto.py. Output: a ready FOTO/ folder, a contact sheet
(provino.html) and album.csv. See tools/README.md, section "Preparare un album".

    python tools/prepara_album.py foto_vacanze/ -o pronto/
    python tools/prepara_album.py foto_vacanze/ --capacita xiao --usb E:
"""

from __future__ import annotations

import argparse
import csv
import hashlib
import html
import math
import os
import random
import shutil
import sys
import time
import unicodedata
from concurrent.futures import ProcessPoolExecutor, as_completed
from dataclasses import dataclass, field
from datetime import datetime
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageOps

sys.path.insert(0, str(Path(__file__).resolve().parent))
import converti_foto as cf  # noqa: E402
import palette as P  # noqa: E402

try:  # optional: iPhone HEIC photos
    import pillow_heif
    pillow_heif.register_heif_opener()
    HEIF = True
except ImportError:
    HEIF = False

try:  # optional: face detection for the crop (OpenCV 4.x: the Haar cascades left the base package in 5.x)
    import cv2
    if not hasattr(cv2, "CascadeClassifier"):
        cv2 = None
except ImportError:
    cv2 = None

HEIC_EXT = {".heic", ".heif"}
INPUT_EXT = cf.IMAGE_EXT | HEIC_EXT
NAME_MAX = 40  # characters of the original name kept after the number

# ---------- capacity of the drive ----------
# ⚠ TBD - Luca: cluster size and space taken by FAT, root directory and STATS.CSV on the volume formatted by
# the firmware are not measured; read them in Windows (Proprietà dell'unità) after the first format, P-01.
CLUSTER = 4096
RESERVED = 64 * 1024
CAPACITY_MB = {"xiao": 2, "pcb": 32}
FILE_ON_DISK = math.ceil(P.FILE_SIZE / CLUSTER) * CLUSTER  # 176 128 bytes


@dataclass
class Capacity:
    name: str
    total: int       # bytes of the volume (or free bytes of a mounted drive)
    reserved: int    # bytes not available to photos

    def max_photos(self, n_dirs: int) -> int:
        free = self.total - self.reserved - (n_dirs + 1) * CLUSTER  # FOTO/ plus one cluster per album
        return max(0, free // FILE_ON_DISK)


def parse_capacity(text: str) -> Capacity:
    key = text.strip().lower()
    if key in CAPACITY_MB:
        return Capacity(key, CAPACITY_MB[key] * 1024 * 1024, RESERVED)
    try:
        mb = float(key.removesuffix("mb"))
    except ValueError:
        raise SystemExit(f"--capacita: atteso xiao, pcb o un numero di MB, non '{text}'")
    return Capacity(f"{mb:g} MB", int(mb * 1024 * 1024), RESERVED)


# ---------- framing ----------

@dataclass
class Framing:
    mode: str                                # 'riempi' or 'adatta'
    centering: tuple[float, float] = (0.5, 0.5)
    kept: float = 1.0                        # share of the "interest" inside the crop
    faces: list = field(default_factory=list)
    reason: str = ""
    crop: tuple[float, float, float, float] | None = None   # crop box in original pixels


_CASCADE = None


def detect_faces(img: Image.Image) -> list[tuple[float, float, float, float]]:
    """Frontal faces (x, y, w, h) in original pixels; [] without OpenCV."""
    global _CASCADE
    if cv2 is None:
        return []
    if _CASCADE is None:
        _CASCADE = cv2.CascadeClassifier(cv2.data.haarcascades + "haarcascade_frontalface_default.xml")
    s = min(1.0, 800 / max(img.size))
    small = img.resize((max(1, round(img.width * s)), max(1, round(img.height * s))), Image.BOX)
    gray = np.asarray(small.convert("L"))
    side = max(24, min(gray.shape) // 20)
    found = _CASCADE.detectMultiScale(gray, scaleFactor=1.1, minNeighbors=6, minSize=(side, side))
    return [tuple(float(v) / s for v in f) for f in found]


def _box_blur(a: np.ndarray, r: int) -> np.ndarray:
    """Mean over a (2r+1)^2 window, edges clamped. Separable, via cumulative sums."""
    for axis in (0, 1):
        pad = [(0, 0), (0, 0)]
        pad[axis] = (r + 1, r)
        c = np.cumsum(np.pad(a, pad, mode="edge"), axis=axis)
        a = (np.take(c, range(2 * r + 1, c.shape[axis]), axis=axis)
             - np.take(c, range(0, c.shape[axis] - 2 * r - 1), axis=axis)) / (2 * r + 1)
    return a


def saliency_map(img: Image.Image, side: int = 160) -> np.ndarray:
    """Cheap 'interest' map: local detail (gradients) plus colour rarity, blurred. Small, float."""
    s = side / max(img.size)
    small = img.resize((max(8, round(img.width * s)), max(8, round(img.height * s))), Image.BOX)
    a = np.asarray(small, dtype=np.float64) / 255.0
    y = a @ np.array([0.299, 0.587, 0.114])
    grad = np.zeros_like(y)
    grad[:, 1:] += np.abs(np.diff(y, axis=1))
    grad[1:, :] += np.abs(np.diff(y, axis=0))
    rarity = np.sqrt(((a - a.reshape(-1, 3).mean(axis=0)) ** 2).sum(axis=-1))
    sal = sum(m / m.mean() for m in (grad, rarity) if m.mean() > 1e-9)
    if np.isscalar(sal):
        return np.zeros_like(y)
    return _box_blur(sal, max(1, round(0.03 * max(y.shape))))


def frame(img: Image.Image, opts: dict, faces: list | None = None) -> Framing:
    """Choose 'riempi' with an offset that keeps faces / interest, or 'adatta' when the subject is too wide."""
    W, H = img.size
    target = P.WIDTH / P.HEIGHT
    forced = opts["inquadratura"]
    if forced == "adatta":
        return Framing("adatta", reason="forzata", crop=(0, 0, W, H))
    if abs((W / H) / target - 1) <= P.AUTO_TOLLERANZA_FORMATO:
        return Framing("riempi", reason="formato già 2:3", crop=(0, 0, W, H))
    horizontal = W / H > target
    extent = W if horizontal else H
    win = H * target if horizontal else W / target
    slack = extent - win

    def fill(start: float, kept: float, reason: str, found=()) -> Framing:
        start = min(max(start, 0.0), slack)
        c = start / slack if slack > 0 else 0.5
        centering = (c, 0.5) if horizontal else (0.5, c)
        crop = (start, 0, start + win, H) if horizontal else (0, start, W, start + win)
        return Framing("riempi", centering, kept, list(found), reason, crop)

    if faces is None:
        try:
            faces = detect_faces(img) if opts["volti"] else []
        except Exception:  # a broken OpenCV install must not lose the photo: fall back to saliency
            faces = []
    if faces:
        m = P.AUTO_MARGINE_VOLTI
        lo = min((x - m * w) if horizontal else (y - m * h) for x, y, w, h in faces)
        hi = max((x + w + m * w) if horizontal else (y + h + m * h) for x, y, w, h in faces)
        span = hi - lo
        if span <= win:
            # horizontal crop: faces centred; vertical crop: faces in the upper part, a bit of headroom
            start = (lo + hi) / 2 - win / 2 if horizontal else lo - 0.3 * (win - span)
            return fill(start, 1.0, f"volti ({len(faces)})", faces)
        if forced != "riempi" and win / span < opts["soglia_adatta"]:
            return Framing("adatta", kept=win / span, faces=list(faces),
                           reason=f"volti ({len(faces)}) più larghi del ritaglio", crop=(0, 0, W, H))
        return fill((lo + hi) / 2 - win / 2, win / span, f"volti ({len(faces)}) più larghi, centrati", faces)

    sal = saliency_map(img)
    prof = sal.sum(axis=0 if horizontal else 1)
    n = prof.size
    scale = n / extent
    k = min(n, max(1, round(win * scale)))
    pos = np.arange(n - k + 1)
    total = prof.sum()
    if total <= 1e-9:
        kept, best = win / extent, (n - k) / 2
    else:
        d = np.linspace(-1.0, 1.0, n)
        cs = np.concatenate(([0.0], np.cumsum(prof * (1.0 - P.AUTO_PESO_CENTRO * d * d))))
        sums = cs[k:] - cs[:-k]
        # best window; exact ties go to the one nearest the centre
        best = int(pos[np.lexsort((np.abs(pos - (n - k) / 2), -sums))[0]])
        csr = np.concatenate(([0.0], np.cumsum(prof)))
        kept = float((csr[best + k] - csr[best]) / total)
    if kept < opts["soglia_adatta"] and forced != "riempi":
        return Framing("adatta", kept=kept, reason=f"il ritaglio terrebbe il {kept:.0%} dell'interesse",
                       crop=(0, 0, W, H))
    return fill(best / scale, kept, "salienza")


# ---------- tone ----------

def auto_saturation(mean_sat: float, lo: float, hi: float) -> float:
    """Dull photos get hi, already saturated ones lo, linear in between."""
    a, b = P.AUTO_SAT_MEDIA_BASSA, P.AUTO_SAT_MEDIA_ALTA
    t = min(max((mean_sat - a) / (b - a), 0.0), 1.0)
    return round(hi + (lo - hi) * t, 3)


def mean_saturation(rgb: np.ndarray) -> float:
    v = rgb.astype(np.float64)
    mx, mn = v.max(axis=-1), v.min(axis=-1)
    s = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1.0), 0.0)
    return float(s.mean())


def stretch_lut(rgb: np.ndarray, p_lo: float, p_hi: float, max_gain: float) -> tuple[np.ndarray | None, tuple]:
    """Linear levels on luminance percentiles, gain capped at max_gain. None when it would do nothing."""
    y = rgb.astype(np.float64) @ np.array([0.299, 0.587, 0.114])
    lo, hi = (float(v) for v in np.percentile(y, [p_lo, p_hi]))
    gain = min(255.0 / max(hi - lo, 1.0), max_gain)
    if gain <= 1.0 + 1e-6:
        return None, (round(lo), round(hi), 1.0)
    mid = (lo + hi) / 2
    lut = np.floor(np.clip(127.5 + (np.arange(256) - mid) * gain, 0, 255) + 0.5).astype(np.uint8)
    return lut, (round(lo), round(hi), round(gain, 3))


def content_box(img: Image.Image, fr: Framing) -> tuple[int, int, int, int]:
    """Where the photo sits in the 480x720 image (all of it for 'riempi'); same layout as cf.fit_image."""
    if fr.mode == "riempi":
        return 0, 0, P.WIDTH, P.HEIGHT
    iw, ih = ImageOps.contain(img, (P.WIDTH, P.HEIGHT), Image.LANCZOS).size
    x0, y0 = (P.WIDTH - iw) // 2, (P.HEIGHT - ih) // 2
    return x0, y0, x0 + iw, y0 + ih


def auto_convert(img: Image.Image, opts: dict, faces: list | None = None) -> tuple[bytes, dict, Framing]:
    """Framing, stretch, saturation, tone curve, unsharp mask, then cf.dither and cf.pack."""
    fr = frame(img, opts, faces)
    sized = np.array(cf.fit_image(img, fr.mode == "adatta", fr.centering), dtype=np.uint8)
    x0, y0, x1, y1 = content_box(img, fr)
    c = sized[y0:y1, x0:x1]

    mean_sat = mean_saturation(c)
    median_y = float(np.median(c.astype(np.float64) @ np.array([0.299, 0.587, 0.114])))
    night = median_y < opts["soglia_notte"]
    lut, levels = stretch_lut(c, opts["perc_basso"], opts["perc_alto"], 1.0 if night else opts["stiramento_max"])
    if lut is not None:
        c = lut[c]
    sat = opts["saturazione"] if opts["saturazione"] is not None else \
        auto_saturation(mean_sat, opts["sat_min"], opts["sat_max"])
    c = cf.adjust(c, sat, opts["contrasto"])
    c = cf.tone(c, P.tone_lut(opts["curva_s"], opts["gamma_mezzitoni"]))
    if opts["nitidezza"] > 0:
        c = np.asarray(Image.fromarray(c).filter(ImageFilter.UnsharpMask(
            opts["nitidezza_raggio"], int(opts["nitidezza"]), opts["nitidezza_soglia"])))
    sized[y0:y1, x0:x1] = c

    sf6 = cf.pack(cf.dither(sized, opts["serpentina"]))
    params = {
        "inquadratura": fr.mode, "motivo": fr.reason, "interesse": round(fr.kept, 3),
        "volti": len(fr.faces), "livelli": f"{levels[0]}-{levels[1]} x{levels[2]}" + (" (notturna)" if night else ""),
        "sat_media": round(mean_sat, 3), "saturazione": sat, "nitidezza": opts["nitidezza"],
    }
    return sf6, params, fr


# ---------- worker ----------

def preview_png(sf6: bytes) -> Image.Image:
    """6-colour preview as a palette PNG (much smaller than RGB for dithered images)."""
    idx, _ = cf.decode(sf6)
    pal = [0] * 48
    for _, i, rgb in P.PALETTE:
        pal[i * 3:i * 3 + 3] = rgb
    im = Image.fromarray(idx, "P")
    im.putpalette(pal)
    return im


def original_thumb(img: Image.Image, fr: Framing, side: int = 480) -> Image.Image:
    s = min(1.0, side / max(img.size))
    th = img.resize((max(1, round(img.width * s)), max(1, round(img.height * s))), Image.LANCZOS)
    d = ImageDraw.Draw(th)
    for x, y, w, h in fr.faces:
        d.rectangle([x * s, y * s, (x + w) * s, (y + h) * s], outline=(0, 200, 255), width=2)
    if fr.mode == "riempi" and fr.crop:
        x0, y0, x1, y1 = (v * s for v in fr.crop)
        d.rectangle([x0, y0, x1 - 1, y1 - 1], outline=(255, 210, 0), width=3)
    return th


def process(job: dict) -> dict:
    """One photo, in a worker process: writes the .sf6 and the two contact-sheet images."""
    t = time.perf_counter()
    try:
        img = cf.load_image(Path(job["src"]))
        sf6, params, fr = auto_convert(img, job["opts"])
        Path(job["sf6"]).write_bytes(sf6)
        preview_png(sf6).save(job["prev"], optimize=True)
        original_thumb(img, fr).save(job["orig"], quality=85)
        params["esito"] = "ok"
    except Exception as e:  # one bad photo must not stop the album
        params = {"esito": "errore", "motivo": f"{type(e).__name__}: {e}"}
    params["secondi"] = round(time.perf_counter() - t, 2)
    return params


# ---------- scan, order, capacity ----------

@dataclass
class Item:
    src: Path
    rel: str
    album: str
    date: datetime | None = None
    date_src: str = ""
    status: str = ""          # '' = to process, else saltata / duplicato / errore / esclusa
    note: str = ""
    name: str = ""            # output .sf6 name
    params: dict = field(default_factory=dict)


def photo_date(path: Path) -> tuple[datetime, str]:
    """EXIF DateTimeOriginal, else EXIF DateTime, else the file modification time."""
    with Image.open(path) as im:
        exif = im.getexif()
        raw = exif.get_ifd(0x8769).get(0x9003) or exif.get(0x9003) or exif.get(0x0132)
    if raw:
        try:
            return datetime.strptime(str(raw).strip("\x00 ")[:19], "%Y:%m:%d %H:%M:%S"), "exif"
        except ValueError:
            pass
    return datetime.fromtimestamp(path.stat().st_mtime).replace(microsecond=0), "file"


def scan(root: Path, album: str | None, skip: Path | None = None) -> list[Item]:
    files = [p for p in root.rglob("*") if p.is_file() and p.suffix.lower() in INPUT_EXT
             and not (skip and skip in p.resolve().parents)]
    files.sort(key=lambda p: p.relative_to(root).as_posix().casefold())
    items, seen = [], {}
    for f in files:
        parts = f.relative_to(root).parts
        alb = ascii_name(album) if album else (ascii_name(parts[0]) if len(parts) > 1 else "")
        it = Item(f, f.relative_to(root).as_posix(), alb)
        items.append(it)
        if f.suffix.lower() in HEIC_EXT and not HEIF:
            it.status, it.note = "saltata", "HEIC: serve pillow-heif (pip install pillow-heif)"
            continue
        digest = hashlib.sha256(f.read_bytes()).hexdigest()
        if digest in seen:
            it.status, it.note = "duplicato", f"uguale a {seen[digest]}"
            continue
        seen[digest] = it.rel
        try:
            it.date, it.date_src = photo_date(f)
        except Exception as e:
            it.status, it.note = "errore", f"non leggibile: {type(e).__name__}"
    return items


def order(items: list[Item], how: str, seed: int) -> list[Item]:
    """Albums alphabetical ('' = FOTO/ itself first), then photos by date, name or a seeded shuffle."""
    out = []
    for alb in sorted({i.album for i in items}, key=str.casefold):
        group = sorted((i for i in items if i.album == alb), key=lambda i: i.rel.casefold())
        if how == "data":
            group.sort(key=lambda i: i.date or datetime.min)
        elif how == "casuale":
            random.Random(seed).shuffle(group)
        out += group
    return out


def ascii_name(text: str) -> str:
    """cf.safe_name after dropping accents: 'Città' -> 'Citta' instead of 'Citt'."""
    return cf.safe_name(unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode())


def number(items: list[Item]) -> None:
    count: dict[str, int] = {}
    for it in items:
        count[it.album] = count.get(it.album, 0) + 1
        it.name = f"{count[it.album]:04d}_{ascii_name(Path(it.rel).stem)[:NAME_MAX]}.sf6"


def choose_limit(n: int, cap: Capacity, n_dirs: int) -> int:
    """Photos that do not fit: ask how many to keep (interactive only)."""
    fit = cap.max_photos(n_dirs)
    print(f"\nAttenzione: {n} foto non ci stanno in {cap.name}: ne entrano al massimo {fit} "
          f"({FILE_ON_DISK // 1024} KB l'una su disco, ⚠ stima).", file=sys.stderr)
    if not sys.stdin.isatty():
        raise SystemExit(f"Riprova con --max {fit} (le prime {fit} nell'ordine scelto) o con un'altra --capacita.")
    others = {k: parse_capacity(k).max_photos(n_dirs) for k in CAPACITY_MB}
    hint = ", ".join(f"{k} = {v}" for k, v in others.items())
    while True:
        ans = input(f"Quante tenerne, le prime nell'ordine? [invio = {fit}, 0 = annulla; {hint}]: ").strip().lower()
        if not ans:
            return fit
        if ans in others:
            return others[ans]
        if ans.isdigit():
            if int(ans) == 0:
                raise SystemExit("annullato")
            if int(ans) <= fit:
                return int(ans)
            print(f"  ne entrano al massimo {fit}", file=sys.stderr)


# ---------- reports ----------

CSV_FIELDS = ["album", "file_sf6", "originale", "data", "fonte_data", "esito", "inquadratura", "motivo",
              "interesse", "volti", "livelli", "sat_media", "saturazione", "nitidezza", "secondi"]


def write_csv(path: Path, items: list[Item]) -> None:
    with path.open("w", newline="", encoding="utf-8-sig") as f:
        w = csv.DictWriter(f, CSV_FIELDS, delimiter=";", extrasaction="ignore")
        w.writeheader()
        for it in items:
            row = dict(it.params)
            row.update(album=it.album or "(FOTO)", file_sf6=it.name, originale=it.rel,
                       data=it.date.isoformat(sep=" ") if it.date else "", fonte_data=it.date_src,
                       esito=it.status or it.params.get("esito", ""))
            if it.note:
                row["motivo"] = it.note
            w.writerow(row)


def write_contact_sheet(path: Path, items: list[Item], summary: str) -> None:
    e = html.escape
    cards, others = [], []
    for it in items:
        p = it.params
        if it.status == "" and p.get("esito") == "ok":
            key = f"{it.album or '_'}__{Path(it.name).stem}"
            full = f"{it.album}/{it.name}" if it.album else it.name
            cards.append(
                f'<figure><figcaption><label><input type="checkbox" value="{e(full)}"> '
                f'<b>{e(full)}</b></label><br><small>{e(it.rel)}</small></figcaption>'
                f'<div class="pair"><a href="provino/{e(key)}_orig.jpg"><img src="provino/{e(key)}_orig.jpg" '
                f'alt="originale"></a><a href="provino/{e(key)}_6c.png"><img class="sf" '
                f'src="provino/{e(key)}_6c.png" alt="anteprima 6 colori"></a></div>'
                f'<p>{e(p["inquadratura"])} · {e(p["motivo"])} · interesse {p["interesse"]:.0%}<br>'
                f'livelli {e(p["livelli"])} · sat. media {p["sat_media"]} → ×{p["saturazione"]} · '
                f'nitidezza {p["nitidezza"]}</p></figure>')
        else:
            others.append(f"<tr><td>{e(it.rel)}</td><td>{e(it.status or p.get('esito', ''))}</td>"
                          f"<td>{e(it.note or p.get('motivo', ''))}</td></tr>")
    table = ("<h2>Non incluse</h2><table><tr><th>file</th><th>esito</th><th>motivo</th></tr>"
             + "".join(others) + "</table>") if others else ""
    path.write_text(f"""<!DOCTYPE html>
<html lang="it"><head><meta charset="utf-8"><title>Provino Segnafoto</title>
<style>
body{{font-family:system-ui,sans-serif;margin:1em;background:#f4f4f2;color:#222}}
.grid{{display:grid;grid-template-columns:repeat(auto-fill,minmax(430px,1fr));gap:1em}}
figure{{margin:0;background:#fff;padding:.6em;border-radius:6px;box-shadow:0 1px 3px #0002}}
figure:has(input:checked){{opacity:.45;outline:3px solid #c00}}
.pair{{display:flex;gap:.5em;align-items:flex-start}}
.pair img{{max-height:300px;max-width:100%}} .pair img.sf{{height:300px;image-rendering:pixelated}}
p{{font-size:.85em;margin:.4em 0 0}} table{{border-collapse:collapse}} td,th{{border:1px solid #ccc;padding:.2em .5em}}
#scarta{{width:100%;height:5em}}
</style></head><body>
<h1>Provino Segnafoto</h1>
<p>{e(summary)}<br>A sinistra l'originale (riquadro giallo = ritaglio, azzurro = volti), a destra l'anteprima
a 6 colori con la palette teorica (⚠ i colori veri del pannello si sapranno con P-02/P-03). Spunta le foto venute
male: l'elenco sotto dice quali file cancellare da <code>FOTO/</code>.</p>
<textarea id="scarta" readonly placeholder="file da cancellare"></textarea>
<div class="grid">{''.join(cards)}</div>
{table}
<script>
document.addEventListener('change', () => {{
  document.getElementById('scarta').value =
    [...document.querySelectorAll('input:checked')].map(c => 'FOTO/' + c.value).join('\\n');
}});
</script></body></html>
""", encoding="utf-8")


# ---------- main ----------

def progress(done: int, total: int, t0: float) -> None:
    w = 30
    fill = round(w * done / total) if total else w
    sys.stderr.write(f"\r[{'#' * fill}{'-' * (w - fill)}] {done}/{total}  {time.perf_counter() - t0:5.1f} s")
    sys.stderr.flush()


def build_opts(a: argparse.Namespace) -> dict:
    return {
        "inquadratura": a.inquadratura, "volti": not a.no_volti, "soglia_adatta": a.soglia_adatta,
        "perc_basso": a.percentili[0], "perc_alto": a.percentili[1], "stiramento_max": a.stiramento_max, "soglia_notte": a.soglia_notte,
        "saturazione": a.saturazione, "sat_min": a.sat_min, "sat_max": a.sat_max, "contrasto": a.contrasto,
        "curva_s": a.curva_s, "gamma_mezzitoni": a.gamma_mezzitoni, "nitidezza": a.nitidezza,
        "nitidezza_raggio": P.AUTO_NITIDEZZA_RAGGIO, "nitidezza_soglia": P.AUTO_NITIDEZZA_SOGLIA,
        "serpentina": not a.no_serpentina,
    }


def parse_args(argv: list[str] | None) -> argparse.Namespace:
    ap = argparse.ArgumentParser(description="Prepara una cartella di foto per la chiavetta del Segnafoto.")
    ap.add_argument("ingresso", help="cartella con le foto (le sottocartelle diventano album)")
    ap.add_argument("-o", "--uscita", default="album_sf6", help="cartella di uscita (default: ./album_sf6)")
    ap.add_argument("--sovrascrivi", action="store_true", help="rifà FOTO/, provino e album.csv se esistono già")
    ap.add_argument("--album", help="mette tutte le foto in FOTO/<album>/ (ignora le sottocartelle)")
    ap.add_argument("--ordine", choices=("data", "nome", "casuale"), default="data",
                    help="data = data di scatto EXIF (default), nome, casuale (ripetibile con --seme)")
    ap.add_argument("--seme", type=int, default=1, help="seme dell'ordine casuale (default 1)")
    ap.add_argument("--capacita", help="xiao (2 MB), pcb (32 MB) o un numero di MB: controlla che le foto ci stiano")
    ap.add_argument("--max", type=int, help="tiene solo le prime N foto nell'ordine scelto")
    ap.add_argument("--usb", metavar="UNITA", help="copia FOTO/ sull'unità (es. E:)")
    ap.add_argument("--processi", type=int, default=os.cpu_count() or 1, help="processi in parallelo")
    g = ap.add_argument_group("forzare l'automatico (default in palette.py, blocco AUTO_*)")
    g.add_argument("--inquadratura", choices=("auto", "riempi", "adatta"), default="auto")
    g.add_argument("--no-volti", action="store_true", help="non cerca volti nemmeno con OpenCV installato")
    g.add_argument("--soglia-adatta", type=float, default=P.AUTO_SOGLIA_ADATTA,
                   help=f"quota di interesse minima per ritagliare, 0 = sempre pieno (default {P.AUTO_SOGLIA_ADATTA})")
    g.add_argument("--percentili", type=float, nargs=2, metavar=("BASSO", "ALTO"),
                   default=(P.AUTO_PERCENTILE_BASSO, P.AUTO_PERCENTILE_ALTO))
    g.add_argument("--stiramento-max", type=float, default=P.AUTO_STIRAMENTO_MAX, help="1 = nessuno stiramento")
    g.add_argument("--soglia-notte", type=float, default=P.AUTO_SOGLIA_NOTTE,
                   help=f"luminosità mediana sotto cui non stira il contrasto (default {P.AUTO_SOGLIA_NOTTE}, 0 = mai)")
    g.add_argument("--saturazione", type=float, help="saturazione fissa per tutte (default: automatica)")
    g.add_argument("--sat-min", type=float, default=P.AUTO_SATURAZIONE_MIN)
    g.add_argument("--sat-max", type=float, default=P.AUTO_SATURAZIONE_MAX)
    g.add_argument("--contrasto", type=float, default=P.CONTRASTO_PREDEFINITO)
    g.add_argument("--curva-s", type=float, default=P.CURVA_S_PREDEFINITA)
    g.add_argument("--gamma-mezzitoni", type=float, default=P.GAMMA_MEZZITONI_PREDEFINITO)
    g.add_argument("--nitidezza", type=float, default=P.AUTO_NITIDEZZA, help="%% della maschera di contrasto, 0 = no")
    g.add_argument("--no-serpentina", action="store_true")
    return ap.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    a = parse_args(argv)
    for stream in (sys.stdout, sys.stderr):  # Windows console: never crash on ⚠ or accented file names
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(errors="replace")
    t0 = time.perf_counter()
    src = Path(a.ingresso)
    if not src.is_dir():
        raise SystemExit(f"cartella non trovata: {src}")
    out = Path(a.uscita)
    foto, prov = out / "FOTO", out / "provino"
    if foto.exists() and any(foto.iterdir()):
        if not a.sovrascrivi:
            raise SystemExit(f"{foto} non è vuota: usa --sovrascrivi o un'altra cartella con -o")
        shutil.rmtree(foto)
        shutil.rmtree(prov, ignore_errors=True)

    if cv2 is None and a.inquadratura == "auto" and not a.no_volti:
        print("nota: opencv-python 4.x non installato, ritaglio solo con la mappa di salienza", file=sys.stderr)
    items = order(scan(src, a.album, out.resolve() if out.resolve() != src.resolve() else None),
                  a.ordine, a.seme)
    todo = [i for i in items if not i.status]
    for it in items:
        if it.status == "saltata":
            print(f"salto {it.rel}: {it.note}", file=sys.stderr)

    # capacity: --capacita, else the free space of --usb
    cap = parse_capacity(a.capacita) if a.capacita else None
    usb_root = None
    if a.usb:
        usb_root = Path(a.usb + "/" if len(a.usb) == 2 and a.usb[1] == ":" else a.usb)
        if not usb_root.exists():
            raise SystemExit(f"unità non trovata: {a.usb}")
        if cap is None:
            cap = Capacity(f"{a.usb} (spazio libero)", shutil.disk_usage(usb_root).free, 0)
    limit = a.max if a.max is not None else len(todo)
    n_dirs = len({i.album for i in todo if i.album})
    if cap and min(limit, len(todo)) > cap.max_photos(n_dirs):
        limit = choose_limit(min(limit, len(todo)), cap, n_dirs)
    for it in todo[limit:]:
        it.status, it.note = "esclusa", "oltre il limite (--max / capacità)"
    todo = todo[:limit]
    number(todo)

    opts = build_opts(a)
    prov.mkdir(parents=True, exist_ok=True)
    jobs = []
    for it in todo:
        folder = foto / it.album if it.album else foto
        folder.mkdir(parents=True, exist_ok=True)
        key = prov / f"{it.album or '_'}__{Path(it.name).stem}"
        jobs.append({"src": str(it.src), "sf6": str(folder / it.name), "prev": f"{key}_6c.png",
                     "orig": f"{key}_orig.jpg", "opts": opts})
    foto.mkdir(parents=True, exist_ok=True)

    print(f"{len(todo)} foto da preparare con {a.processi} processi", file=sys.stderr)
    t1 = time.perf_counter()
    if a.processi <= 1:
        for k, (it, job) in enumerate(zip(todo, jobs), 1):
            it.params = process(job)
            progress(k, len(todo), t1)
    else:
        with ProcessPoolExecutor(a.processi) as ex:
            futs = {ex.submit(process, job): it for it, job in zip(todo, jobs)}
            for k, fut in enumerate(as_completed(futs), 1):
                futs[fut].params = fut.result()
                progress(k, len(todo), t1)
    sys.stderr.write("\n")
    dt = time.perf_counter() - t1

    ok = [i for i in todo if i.params.get("esito") == "ok"]
    for it in todo:
        if it.params.get("esito") != "ok":
            print(f"errore {it.rel}: {it.params.get('motivo')}", file=sys.stderr)
            it.status, it.note = "errore", it.params.get("motivo", "")
            Path(foto / it.album / it.name if it.album else foto / it.name).unlink(missing_ok=True)
    counts = {s: sum(1 for i in items if i.status == s) for s in ("duplicato", "saltata", "errore", "esclusa")}
    fits = ", ".join(f"{k} {parse_capacity(k).max_photos(n_dirs)}" for k in CAPACITY_MB)
    summary = (f"{len(ok)} foto pronte in {dt:.1f} s ({dt / max(len(todo), 1):.2f} s/foto, {a.processi} processi); "
               + ", ".join(f"{v} {k}" for k, v in counts.items() if v)
               + f"{'; ' if any(counts.values()) else ''}ci stanno al massimo: {fits} (stima da verificare)")
    write_csv(out / "album.csv", items)
    write_contact_sheet(out / "provino.html", items, summary)
    print(summary)
    print(f"cartella pronta: {foto}")
    print(f"controllo: {out / 'provino.html'} e {out / 'album.csv'}")

    if usb_root:
        dest = usb_root / "FOTO"
        for it in ok:
            d = dest / it.album if it.album else dest
            d.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(foto / it.album / it.name if it.album else foto / it.name, d / it.name)
        names = {(i.album, i.name) for i in ok}
        extra = [p for p in dest.rglob("*.sf6")
                 if (p.parent.name if p.parent != dest else "", p.name) not in names]
        print(f"copiate {len(ok)} foto in {dest}")
        if extra:
            print(f"attenzione: in {dest} ci sono altri {len(extra)} file .sf6 di prima; restano e si "
                  f"mescolano in ordine alfabetico", file=sys.stderr)
    print(f"tempo totale {time.perf_counter() - t0:.1f} s", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
