import json
import os
import tempfile
import zlib
import shutil
import struct
import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest
from PIL import Image

import converti_foto as cf
import palette as P

ROOT = Path(__file__).resolve().parent.parent
VALID = {i for _, i, _ in P.PALETTE}


def gradient(w=640, h=480) -> Image.Image:
    x = np.linspace(0, 255, w, dtype=np.float64)
    y = np.linspace(0, 255, h, dtype=np.float64)[:, None]
    rgb = np.stack([np.broadcast_to(x, (h, w)), np.broadcast_to(y, (h, w)),
                    np.broadcast_to(255 - x, (h, w))], axis=-1)
    return Image.fromarray(rgb.astype(np.uint8), "RGB")


@pytest.fixture(scope="module")
def sf6() -> bytes:
    return cf.convert_image(gradient(), saturation=1.2, contrast=1.1)


def test_file_size(sf6):
    assert len(sf6) == P.FILE_SIZE == 172_816


def test_header(sf6):
    magic, ver, bpp, w, h, flags = struct.unpack_from("<4sBBHHB", sf6)
    assert (magic, ver, bpp, w, h, flags) == (b"SGF6", 1, 4, 480, 720, 0)
    assert sf6[11:16] == b"\0" * 5


def test_locked_flag():
    data = cf.convert_image(Image.new("RGB", (480, 720), "white"), locked=True)
    assert data[10] == P.FLAG_LOCKED


def test_only_palette_indices(sf6):
    idx, _ = cf.decode(sf6)
    assert set(np.unique(idx).tolist()) <= VALID


def test_nibble_order():
    idx = np.full((P.HEIGHT, P.WIDTH), P.WHITE_INDEX, dtype=np.uint8)
    idx[0, 0] = 0x3      # red, left pixel of byte 0
    idx[0, 1] = 0x5      # blue, right pixel of byte 0
    data = cf.pack(idx)
    assert data[16] == 0x35
    assert data[17] == 0x11


def test_preview_round_trip(sf6, tmp_path):
    png = tmp_path / "a.png"
    cf.preview(sf6).save(png)
    rgb = np.asarray(Image.open(png).convert("RGB"))
    to_idx = {rgb_: i for _, i, rgb_ in P.PALETTE}
    idx = np.vectorize(lambda r, g, b: to_idx[(r, g, b)])(rgb[..., 0], rgb[..., 1], rgb[..., 2])
    assert cf.pack(idx.astype(np.uint8)) == sf6


def test_solid_palette_colours_stay_solid():
    for _, i, rgb in P.PALETTE:
        img = Image.new("RGB", (480, 720), rgb)
        idx, _ = cf.decode(cf.convert_image(img))
        assert (idx == i).all()


def test_fit_inside_adds_white_bands():
    img = Image.new("RGB", (1000, 500), (0, 0, 0))   # landscape, black
    idx, _ = cf.decode(cf.convert_image(img, fit_inside=True))
    assert (idx[0] == P.WHITE_INDEX).all() and (idx[-1] == P.WHITE_INDEX).all()
    assert (idx[P.HEIGHT // 2] == 0x0).all()


def test_fill_crop_has_no_bands():
    img = Image.new("RGB", (1000, 500), (0, 0, 0))
    idx, _ = cf.decode(cf.convert_image(img))
    assert (idx == 0x0).all()


def test_exif_rotation(tmp_path):
    img = Image.new("RGB", (300, 200), "white")
    img.paste((0, 0, 0), (0, 0, 150, 200))         # left half black
    exif = Image.Exif()
    exif[0x0112] = 6                                # rotate 90 CW on display
    path = tmp_path / "r.jpg"
    img.save(path, exif=exif)
    loaded = cf.load_image(path)
    assert loaded.size == (200, 300)
    assert loaded.getpixel((100, 10))[0] < 50       # black ends up on top


def test_cli_folder_and_usb(tmp_path):
    src = tmp_path / "in"
    src.mkdir()
    gradient(200, 300).save(src / "Città al mare.png")
    usb = tmp_path / "usb"
    usb.mkdir()
    out = tmp_path / "out"
    assert cf.main([str(src), "-o", str(out), "--anteprima", "--usb", str(usb), "--album", "viaggi"]) == 0
    assert (out / "Citt_al_mare.sf6").stat().st_size == P.FILE_SIZE
    assert (out / "Citt_al_mare_anteprima.png").exists()
    assert (usb / "FOTO" / "viaggi" / "Citt_al_mare.sf6").read_bytes() == (out / "Citt_al_mare.sf6").read_bytes()


def test_web_palette_defaults():
    src = (ROOT / "web" / "palette.js").read_text(encoding="utf-8")
    data = json.loads(src[src.index("{"):src.index("};") + 1])
    assert data["SATURAZIONE_PREDEFINITA"] == P.SATURAZIONE_PREDEFINITA
    assert data["CONTRASTO_PREDEFINITO"] == P.CONTRASTO_PREDEFINITO
    kw = cf.convert_image.__kwdefaults__
    assert (kw["saturation"], kw["contrast"]) == (P.SATURAZIONE_PREDEFINITA, P.CONTRASTO_PREDEFINITO)
    assert (kw["s_curve"], kw["midtone_gamma"]) == (P.CURVA_S_PREDEFINITA, P.GAMMA_MEZZITONI_PREDEFINITO)
    assert data["TONE_LUT"] == list(P.TONE_LUT)
    ap_help = subprocess.run([sys.executable, str(ROOT / "tools" / "converti_foto.py"), "-h"],
                             capture_output=True, text=True, encoding="utf-8").stdout
    assert f"default {P.SATURAZIONE_PREDEFINITA}" in ap_help
    assert f"default {P.CURVA_S_PREDEFINITA}" in ap_help


def test_web_palette_in_sync():
    assert (ROOT / "web" / "palette.js").read_text(encoding="utf-8") == P.js_source()


@pytest.mark.skipif(shutil.which("node") is None, reason="node non installato")
def test_js_dither_matches_python(tmp_path):
    """web/dither.js and this module must give the same bytes from the same 480x720 RGB input."""
    rgb = np.asarray(cf.fit_image(gradient()), dtype=np.uint8)
    raw = tmp_path / "in.rgb"
    raw.write_bytes(rgb.tobytes())
    for sat, con, serp in ((1.0, 1.0, True), (1.3, 1.15, True), (0.8, 0.9, False)):
        expected = cf.pack(cf.dither(cf.adjust(rgb, sat, con), serp))
        script = (
            "const D=require(process.argv[1]);const fs=require('fs');"
            "const b=fs.readFileSync(process.argv[2]);"
            "const o=JSON.parse(process.argv[3]);"
            "const f=D.convertRGB(new Uint8Array(b),3,o);"
            "process.stdout.write(Buffer.from(f).toString('hex'));"
        )
        opts = json.dumps({"saturation": sat, "contrast": con, "serpentine": serp, "locked": False})
        res = subprocess.run(["node", "-e", script, str(ROOT / "web" / "dither.js"), str(raw), opts],
                             capture_output=True, text=True, check=True)
        got = bytes.fromhex(res.stdout)
        assert got == expected, (sat, con, serp)


@pytest.mark.skipif(shutil.which("node") is None, reason="node non installato")
def test_js_crc32_matches_zlib(sf6):
    """web/dither.js crc32 (used by the page and the simulator) against zlib and the IEEE check value."""
    script = (
        "const D=require(process.argv[1]);const fs=require('fs');"
        "const a=D.crc32(new TextEncoder().encode('123456789'));"
        "const b=D.crc32(new Uint8Array(fs.readFileSync(process.argv[2])));"
        "process.stdout.write(a+' '+b);"
    )
    path = ROOT / "web" / "dither.js"
    with tempfile.NamedTemporaryFile(delete=False) as f:
        f.write(sf6)
    try:
        res = subprocess.run(["node", "-e", script, str(path), f.name], capture_output=True, text=True, check=True)
    finally:
        os.unlink(f.name)
    a, b = map(int, res.stdout.split())
    assert a == 0xCBF43926
    assert b == zlib.crc32(sf6)


@pytest.mark.skipif(shutil.which("node") is None, reason="node non installato")
def test_web_reading_helpers():
    """web/lettura.js: pace, time-to-finish and the Goodreads-style CSV."""
    script = r"""
const L = require(process.argv[1]);
const out = {
  paceNone: L.pace(120, 100, 5, 0),
  pace: L.pace(150, 100, 100, 40),
  est: L.estimate(330, 150, 50, 30),
  perc: L.percent(120, 330),
  dur: [L.duration(45), L.duration(60), L.duration(390)],
  csv: L.toCSV([{title: 'Il nome, della "rosa"', author: 'Eco', pages: 503, rating: 5,
                 dateRead: '2026-12-05', dateAdded: '2026-11-01', shelf: 'read'}]),
};
process.stdout.write(JSON.stringify(out));
"""
    res = subprocess.run(["node", "-e", script, str(ROOT / "web" / "lettura.js")],
                         capture_output=True, text=True, encoding="utf-8", check=True)
    out = json.loads(res.stdout)
    assert out["paceNone"] is None                       # under 10 minutes: no pace yet
    assert out["pace"] == 50                             # 50 pages in 60 minutes
    assert out["est"] == {"minutesLeft": 216, "daysAtGoal": 8}
    assert out["perc"] == 36
    assert out["dur"] == ["45 min", "1 h", "6 h 30 min"]
    lines = out["csv"].split("\r\n")
    assert lines[0] == "Title,Author,ISBN,My Rating,Number of Pages,Date Read,Date Added,Bookshelves,Exclusive Shelf"
    assert lines[1] == '"Il nome, della ""rosa""",Eco,,5,503,2026/12/05,2026/11/01,read,read'


# Example of a palette measured on another Spectra 6 panel (esp32-photoframe docs), used only to
# exercise the measured-palette path; it is NOT our panel's palette.
MEASURED = (
    ("nero", 0x0, (2, 2, 2)),
    ("bianco", 0x1, (179, 182, 171)),
    ("giallo", 0x2, (201, 184, 0)),
    ("rosso", 0x3, (117, 10, 0)),
    ("blu", 0x5, (0, 47, 107)),
    ("verde", 0x6, (33, 69, 40)),
)


def test_tone_lut():
    assert P.TONE_LUT == P.tone_lut(P.CURVA_S_PREDEFINITA, P.GAMMA_MEZZITONI_PREDEFINITO)
    assert P.tone_lut(0.0, 1.0) == tuple(range(256))
    for s, g in ((1.0, 1.0), (0.5, 0.75), (0.3, 1.2)):
        lut = P.tone_lut(s, g)
        assert lut[0] == 0 and lut[255] == 255
        assert all(a <= b for a, b in zip(lut, lut[1:]))          # monotonic
    s_lut = P.tone_lut(1.0, 1.0)
    assert s_lut[64] < 64 and s_lut[192] > 192 and s_lut[128] in (127, 128)
    assert P.tone_lut(0.0, 0.75)[128] > 128                      # gamma < 1 lifts midtones


def test_panel_luts_squeeze_to_panel_range():
    ideal = (("nero", 0x0, (0, 0, 0)), ("bianco", 0x1, (255, 255, 255)))
    assert cf.panel_luts(ideal) == [list(P.SRGB_TO_LIN)] * 3     # ideal palette: no change
    luts = cf.panel_luts(MEASURED)
    for c in range(3):
        assert luts[c][0] == P.SRGB_TO_LIN[MEASURED[0][2][c]]
        assert luts[c][255] == P.SRGB_TO_LIN[MEASURED[1][2][c]]


def test_measured_palette_solid_colours():
    for name, i, rgb in P.PALETTE:
        img = Image.new("RGB", (480, 720), rgb)
        idx = cf.dither(np.asarray(cf.fit_image(img)), True, MEASURED)
        if i in (P.WHITE_INDEX, P.BLACK_INDEX):
            assert (idx == i).all(), name                              # paper white / black stay solid
        assert set(np.unique(idx)) <= VALID


@pytest.mark.skipif(shutil.which("node") is None, reason="node non installato")
def test_js_tone_and_measured_palette_match_python(tmp_path):
    rgb = np.asarray(cf.fit_image(gradient()), dtype=np.uint8)
    lut = P.tone_lut(0.6, 0.8)
    expected = cf.pack(cf.dither(cf.tone(cf.adjust(rgb, 1.2, 1.1), lut), True, MEASURED))
    raw = tmp_path / "in.rgb"
    raw.write_bytes(rgb.tobytes())
    cfg = tmp_path / "cfg.json"
    cfg.write_text(json.dumps({"lut": list(lut),
                               "palette": [{"name": n, "index": i, "rgb": list(c)} for n, i, c in MEASURED]}))
    script = (
        "const D=require(process.argv[1]);const fs=require('fs');"
        "const b=new Uint8Array(fs.readFileSync(process.argv[2]));"
        "const c=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));"
        "const rgb=D.tone(D.adjust(b,3,1.2,1.1),c.lut);"
        "const f=D.pack(D.dither(rgb,true,c.palette),0);"
        "process.stdout.write(Buffer.from(f).toString('hex'));"
    )
    res = subprocess.run(["node", "-e", script, str(ROOT / "web" / "dither.js"), str(raw), str(cfg)],
                         capture_output=True, text=True, check=True)
    assert bytes.fromhex(res.stdout) == expected


def test_targets_and_measure_round_trip(tmp_path):
    import bersaglio as B
    assert B.main(["--crea", "-o", str(tmp_path)]) == 0
    full, _ = cf.decode((tmp_path / "bersaglio_pieni.sf6").read_bytes())
    dots, _ = cf.decode((tmp_path / "bersaglio_trame.sf6").read_bytes())
    for k, x0, y0, x1, y1 in B.cells():
        ink = P.PALETTE[k][1]
        assert (full[y0:y1, x0:x1] == ink).all()
        assert set(np.unique(dots[y0:y1, x0:x1]).tolist()) == {ink, P.WHITE_INDEX}
    assert (full[:B.BORDER] == P.WHITE_INDEX).all()
    # synthetic photo: panel seen as MEASURED, under light that makes the paper (230,226,215)
    paper = (230, 226, 215)
    lin = np.array(P.SRGB_TO_LIN, dtype=np.float64) / P.LIN_MAX
    photo = np.zeros((P.HEIGHT, P.WIDTH, 3), dtype=np.uint8)
    seen = {i: c for _, i, c in MEASURED}
    for k, x0, y0, x1, y1 in B.cells():
        v = lin[list(seen[P.PALETTE[k][1]])] * lin[list(paper)]
        photo[y0:y1, x0:x1] = [int(np.abs(lin - x).argmin()) for x in v]
    path = tmp_path / "foto.png"
    Image.fromarray(photo).save(path)
    got = B.measure(path, paper)
    for (name, i, rgb), (_, _, want) in zip(got, MEASURED):
        assert max(abs(a - b) for a, b in zip(rgb, want)) <= 2, (name, rgb, want)
