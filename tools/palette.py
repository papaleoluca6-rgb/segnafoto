"""Spectra 6 palette and .sf6 format constants: the single source for tools/ and web/.

Values from the firmware/tools protocol, sections 1-2. Indices and RGB are provisional
(to be confirmed against the osptek JD7601 example code); change them only here,
then regenerate web/palette.js with:

    python tools/palette.py --js
"""

import json
import sys
from pathlib import Path

WIDTH = 480
HEIGHT = 720
HEADER_SIZE = 16
MAGIC = b"SGF6"
VERSION = 1
BPP = 4
FLAG_LOCKED = 0x01
DATA_SIZE = WIDTH * HEIGHT // 2          # 172 800
FILE_SIZE = HEADER_SIZE + DATA_SIZE      # 172 816

# (name, nibble index, sRGB of the ink as SEEN on the panel, relative to white paper = 255,255,255).
# The file stores only the index; this colour drives dithering and previews.
# ⚠ TBD - Luca, misura P-02 con tools/bersaglio.py (README di tools): oggi valori nominali, non misurati.
PALETTE = (
    ("nero", 0x0, (0, 0, 0)),
    ("bianco", 0x1, (255, 255, 255)),
    ("giallo", 0x2, (255, 230, 0)),
    ("rosso", 0x3, (200, 0, 0)),
    ("blu", 0x5, (0, 60, 200)),
    ("verde", 0x6, (0, 140, 60)),
)

WHITE_INDEX = 0x1
BLACK_INDEX = 0x0

# Valori predefiniti di saturazione e contrasto (1.0 = foto invariata), usati sia da converti_foto.py
# sia dagli slider della pagina web. Da regolare dopo la prova sul pannello, P-03.
SATURAZIONE_PREDEFINITA = 1.0
CONTRASTO_PREDEFINITO = 1.0

# Curva dei toni applicata dopo saturazione e contrasto (sRGB 8 bit). Valori neutri: foto invariata.
# CURVA_S: 0 = nessuna, 1 = curva a S piena (più contrasto nei mezzitoni, ombre e luci compresse).
# GAMMA_MEZZITONI: 1 = nessuna, < 1 schiarisce i mezzitoni, > 1 li scurisce.
# Da regolare dopo la prova sul pannello, P-03.
CURVA_S_PREDEFINITA = 0.0
GAMMA_MEZZITONI_PREDEFINITO = 1.0

# Linear-light scale used by the integer Floyd-Steinberg (0..LIN_MAX).
LIN_MAX = 65535


def _srgb_to_linear(v: int) -> int:
    c = v / 255.0
    lin = c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return int(lin * LIN_MAX + 0.5)


# sRGB 8 bit -> linear 0..65535. Exported as literal integers to JS so both sides match bit for bit.
SRGB_TO_LIN = tuple(_srgb_to_linear(v) for v in range(256))


def tone_lut(s_curve: float = CURVA_S_PREDEFINITA, midtone_gamma: float = GAMMA_MEZZITONI_PREDEFINITO) -> tuple:
    """256-entry sRGB -> sRGB table: midtone gamma, then a smoothstep S-curve blended by s_curve."""
    out = []
    for v in range(256):
        x = v / 255.0
        if midtone_gamma != 1.0:
            x = x ** midtone_gamma
        if s_curve:
            x = x + s_curve * (x * x * (3.0 - 2.0 * x) - x)
        out.append(int(min(max(x, 0.0), 1.0) * 255.0 + 0.5))
    return tuple(out)


# Exported as literal integers so the page uses exactly the same curve.
TONE_LUT = tone_lut()


def js_source() -> str:
    data = {
        "WIDTH": WIDTH,
        "HEIGHT": HEIGHT,
        "HEADER_SIZE": HEADER_SIZE,
        "FILE_SIZE": FILE_SIZE,
        "VERSION": VERSION,
        "BPP": BPP,
        "FLAG_LOCKED": FLAG_LOCKED,
        "WHITE_INDEX": WHITE_INDEX,
        "BLACK_INDEX": BLACK_INDEX,
        "LIN_MAX": LIN_MAX,
        "SATURAZIONE_PREDEFINITA": SATURAZIONE_PREDEFINITA,
        "CONTRASTO_PREDEFINITO": CONTRASTO_PREDEFINITO,
        "CURVA_S_PREDEFINITA": CURVA_S_PREDEFINITA,
        "GAMMA_MEZZITONI_PREDEFINITO": GAMMA_MEZZITONI_PREDEFINITO,
        "TONE_LUT": list(TONE_LUT),
        "PALETTE": [{"name": n, "index": i, "rgb": list(rgb)} for n, i, rgb in PALETTE],
        "SRGB_TO_LIN": list(SRGB_TO_LIN),
    }
    return (
        "// Built by tools/palette.py --js. Do not edit by hand.\n"
        "var SF6 = " + json.dumps(data, separators=(",", ":"), ensure_ascii=False) + ";\n"
        "if (typeof module !== 'undefined') module.exports = SF6;\n"
    )


if __name__ == "__main__":
    if "--js" in sys.argv:
        target = Path(__file__).resolve().parent.parent / "web" / "palette.js"
        target.write_text(js_source(), encoding="utf-8", newline="\n")
        print(f"scritto {target}")
    else:
        for name, idx, rgb in PALETTE:
            print(f"{idx:#x}  {name:7s} {rgb}")
