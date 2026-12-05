"""Panel palette measurement (P-02).

1. Make the targets and copy them to the bookmark (USB, FOTO/):
       python tools/bersaglio.py --crea
   bersaglio_pieni.sf6: six solid blocks, 2 columns x 3 rows, in PALETTE order
                        (nero, bianco / giallo, rosso / blu, verde) on a white border.
   bersaglio_trame.sf6: the same blocks as a 1-pixel checkerboard of each ink with white,
                        to see how much the colour fades when the dots are isolated.
2. Photograph the panel in even daylight, no flash, with a sheet of white paper next to it.
   Crop the photo exactly to the panel's active area (any image editor).
3. Read the paper colour in the photo (R,G,B, any colour picker) and run:
       python tools/bersaglio.py --misura foto_ritagliata.jpg --carta 231,229,224
   It prints the PALETTE lines (ink colour as seen, relative to the paper = white) to copy into palette.py.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import palette as P  # noqa: E402
import converti_foto as cf  # noqa: E402

COLS, ROWS, BORDER = 2, 3, 20


def cells():
    """(index into PALETTE, x0, y0, x1, y1) of each block, inside the white border."""
    cw, ch = P.WIDTH // COLS, P.HEIGHT // ROWS
    for k in range(len(P.PALETTE)):
        cx, cy = (k % COLS) * cw, (k // COLS) * ch
        yield k, cx + BORDER, cy + BORDER, cx + cw - BORDER, cy + ch - BORDER


def target(checker: bool) -> bytes:
    idx = np.full((P.HEIGHT, P.WIDTH), P.WHITE_INDEX, dtype=np.uint8)
    yy, xx = np.mgrid[0:P.HEIGHT, 0:P.WIDTH]
    dots = (xx + yy) % 2 == 0
    for k, x0, y0, x1, y1 in cells():
        ink = P.PALETTE[k][1]
        if checker:
            block = idx[y0:y1, x0:x1]
            block[dots[y0:y1, x0:x1]] = ink
        else:
            idx[y0:y1, x0:x1] = ink
    return cf.pack(idx)


def measure(photo: Path, paper: tuple[int, int, int]) -> list[tuple[str, int, tuple[int, int, int]]]:
    """Median of the central half of each block, white-balanced so that the paper becomes 255,255,255."""
    img = Image.open(photo).convert("RGB").resize((P.WIDTH, P.HEIGHT), Image.LANCZOS)
    rgb = np.asarray(img)
    to_lin = np.array(P.SRGB_TO_LIN, dtype=np.float64) / P.LIN_MAX
    paper_lin = to_lin[list(paper)]
    out = []
    for k, x0, y0, x1, y1 in cells():
        qx, qy = (x1 - x0) // 4, (y1 - y0) // 4
        patch = rgb[y0 + qy:y1 - qy, x0 + qx:x1 - qx].reshape(-1, 3)
        lin = np.clip(np.median(to_lin[patch], axis=0) / paper_lin, 0.0, 1.0)
        # back to sRGB 8 bit: nearest entry of the table
        srgb = tuple(int(np.abs(to_lin - v).argmin()) for v in lin)
        name, idx, _ = P.PALETTE[k]
        out.append((name, idx, srgb))
    return out


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="Bersagli e misura dei colori del pannello (P-02).")
    ap.add_argument("--crea", action="store_true", help="scrive bersaglio_pieni.sf6 e bersaglio_trame.sf6")
    ap.add_argument("-o", "--uscita", default=".", help="cartella per i bersagli (default: qui)")
    ap.add_argument("--misura", metavar="FOTO", help="foto del pannello ritagliata sull'area attiva")
    ap.add_argument("--carta", metavar="R,G,B", help="colore del foglio bianco nella foto")
    a = ap.parse_args(argv)
    if not a.crea and not a.misura:
        ap.error("serve --crea oppure --misura")
    if a.crea:
        out = Path(a.uscita)
        out.mkdir(parents=True, exist_ok=True)
        for name, checker in (("bersaglio_pieni", False), ("bersaglio_trame", True)):
            (out / f"{name}.sf6").write_bytes(target(checker))
            print(f"scritto {out / name}.sf6")
    if a.misura:
        if not a.carta:
            ap.error("--misura richiede --carta R,G,B")
        paper = tuple(int(v) for v in a.carta.split(","))
        if len(paper) != 3 or not all(1 <= v <= 255 for v in paper):
            ap.error("--carta: tre numeri 1..255, es. 231,229,224")
        print("# misurati da", Path(a.misura).name, "- copia in PALETTE di tools/palette.py")
        for name, idx, rgb in measure(Path(a.misura), paper):
            print(f'    ("{name}", {idx:#x}, {rgb}),')
    return 0


if __name__ == "__main__":
    sys.exit(main())
