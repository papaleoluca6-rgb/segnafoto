import csv
import re
import struct
from pathlib import Path

import numpy as np
import pytest
from PIL import Image, ImageDraw

import converti_foto as cf
import palette as P
import prepara_album as pa

VALID = {i for _, i, _ in P.PALETTE}


def scene(w, h, seed=0, subject_x=None):
    """Noisy gradient, optionally a red disc at subject_x (0..1) as the obvious subject."""
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:h, 0:w] / max(w, h)
    a = np.stack([80 + 60 * yy, 120 + 40 * xx, 160 - 50 * yy], -1) + rng.normal(0, 3, (h, w, 3))
    img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    if subject_x is not None:
        r = min(w, h) * 0.2
        cx, cy = w * subject_x, h * 0.5
        ImageDraw.Draw(img).ellipse([cx - r, cy - r, cx + r, cy + r], fill=(220, 20, 20), outline=(0, 0, 0), width=5)
    return img


def save(img, path, date=None):
    path.parent.mkdir(parents=True, exist_ok=True)
    kw = {}
    if date and path.suffix == ".jpg":
        exif = Image.Exif()
        exif[0x0132] = date
        kw["exif"] = exif
    img.save(path, **kw)
    return path


def opts(**kw):
    a = pa.parse_args(["x"])
    o = pa.build_opts(a)
    o.update(kw)
    return o


@pytest.fixture(scope="module")
def album(tmp_path_factory):
    src = tmp_path_factory.mktemp("in")
    save(scene(900, 600, 1, 0.2), src / "Città al mare.jpg", "2024:05:01 10:00:00")
    save(scene(600, 900, 2), src / "b.jpg", "2023:01:01 10:00:00")
    save(scene(640, 960, 3), src / "Gita" / "c.png")
    save(scene(800, 600, 4, 0.5), src / "Gita" / "sub" / "d.webp")
    (src / "copia.jpg").write_bytes((src / "b.jpg").read_bytes())
    (src / "x.heic").write_bytes(b"not really")
    out = tmp_path_factory.mktemp("out")
    assert pa.main([str(src), "-o", str(out), "--processi", "2", "--sovrascrivi"]) == 0
    return src, out


def test_files_and_headers(album):
    _, out = album
    files = sorted((out / "FOTO").rglob("*.sf6"))
    assert [f.relative_to(out / "FOTO").as_posix() for f in files] == [
        "0001_b.sf6", "0002_Citta_al_mare.sf6", "Gita/0001_c.sf6", "Gita/0002_d.sf6"]
    for f in files:
        data = f.read_bytes()
        assert len(data) == P.FILE_SIZE
        assert struct.unpack_from("<4sBBHHB", data) == (P.MAGIC, P.VERSION, P.BPP, P.WIDTH, P.HEIGHT, 0)
        idx, _ = cf.decode(data)
        assert set(np.unique(idx)) <= VALID


def test_csv_and_contact_sheet(album):
    _, out = album
    rows = list(csv.DictReader((out / "album.csv").open(encoding="utf-8-sig"), delimiter=";"))
    status = {r["originale"]: r["esito"] for r in rows}
    assert status["copia.jpg"] == "duplicato"
    assert status["x.heic"] == ("saltata" if not pa.HEIF else "errore")
    assert sum(1 for s in status.values() if s == "ok") == 4
    html = (out / "provino.html").read_text(encoding="utf-8")
    refs = re.findall(r'src="(provino/[^"]+)"', html)
    assert len(refs) == 8 and all((out / r).is_file() for r in refs)


def test_deterministic(album, tmp_path):
    src, out = album
    assert pa.main([str(src), "-o", str(tmp_path), "--processi", "1"]) == 0
    for f in (out / "FOTO").rglob("*.sf6"):
        assert (tmp_path / "FOTO" / f.relative_to(out / "FOTO")).read_bytes() == f.read_bytes()


def test_refuses_to_mix_with_old_output(album):
    src, out = album
    with pytest.raises(SystemExit):
        pa.main([str(src), "-o", str(out)])


def test_order_and_numbering(tmp_path):
    for name, date in (("a.jpg", "2024:03:01 00:00:00"), ("b.jpg", "2022:01:01 00:00:00"),
                       ("c.jpg", "2023:06:01 00:00:00")):
        save(scene(60, 90), tmp_path / name, date)
    items = pa.scan(tmp_path, None)
    assert [i.date_src for i in items] == ["exif"] * 3
    by_date = pa.order(items, "data", 1)
    pa.number(by_date)
    assert [(i.rel, i.name) for i in by_date] == [("b.jpg", "0001_b.sf6"), ("c.jpg", "0002_c.sf6"),
                                                   ("a.jpg", "0003_a.sf6")]
    assert [i.rel for i in pa.order(items, "nome", 1)] == ["a.jpg", "b.jpg", "c.jpg"]
    assert [i.rel for i in pa.order(items, "casuale", 7)] == [i.rel for i in pa.order(items, "casuale", 7)]


def test_album_option_and_subfolders(tmp_path):
    save(scene(60, 90), tmp_path / "root.jpg")
    save(scene(60, 90, 1), tmp_path / "Estate é" / "deep" / "x.jpg")
    assert {i.album for i in pa.scan(tmp_path, None)} == {"", "Estate_e"}
    assert {i.album for i in pa.scan(tmp_path, "Tutte qui")} == {"Tutte_qui"}


def test_duplicates_are_exact(tmp_path):
    save(scene(60, 90), tmp_path / "a.png")
    (tmp_path / "b.png").write_bytes((tmp_path / "a.png").read_bytes())
    save(scene(60, 90, 5), tmp_path / "c.png")
    status = {i.rel: i.status for i in pa.scan(tmp_path, None)}
    assert status == {"a.png": "", "b.png": "duplicato", "c.png": ""}


def test_heic_skipped_without_pillow_heif(tmp_path, monkeypatch):
    monkeypatch.setattr(pa, "HEIF", False)
    (tmp_path / "IMG_1.HEIC").write_bytes(b"x")
    assert pa.scan(tmp_path, None)[0].status == "saltata"


def test_capacity_model():
    assert pa.FILE_ON_DISK == 176_128
    assert pa.parse_capacity("xiao").max_photos(0) == 11
    assert pa.parse_capacity("pcb").max_photos(0) == 190
    assert pa.parse_capacity("1").max_photos(0) == 5
    assert pa.parse_capacity("1").max_photos(3) == 5   # 3 album dirs: 12 KB more, still 5
    with pytest.raises(SystemExit):
        pa.parse_capacity("tanto")


def test_capacity_check_and_max(tmp_path):
    src = tmp_path / "in"
    for k in range(3):
        save(scene(60, 90, k), src / f"{k}.png")
    # 0.5 MB holds 2 photos: without a terminal it stops and suggests --max
    with pytest.raises(SystemExit, match="--max 2"):
        pa.main([str(src), "-o", str(tmp_path / "o1"), "--capacita", "0.5", "--processi", "1"])
    assert pa.main([str(src), "-o", str(tmp_path / "o2"), "--capacita", "0.5", "--max", "2",
                    "--processi", "1"]) == 0
    assert sorted(p.name for p in (tmp_path / "o2" / "FOTO").iterdir()) == ["0001_0.sf6", "0002_1.sf6"]
    rows = list(csv.DictReader((tmp_path / "o2" / "album.csv").open(encoding="utf-8-sig"), delimiter=";"))
    assert [r["esito"] for r in rows] == ["ok", "ok", "esclusa"]


# ---------- automatic settings ----------

def test_frame_keeps_off_centre_subject():
    img = Image.new("RGB", (1200, 800), (120, 140, 160))
    ImageDraw.Draw(img).ellipse([60, 300, 260, 500], fill=(220, 20, 20))
    fr = pa.frame(img, opts())
    assert fr.mode == "riempi" and fr.reason == "salienza"
    x0, _, x1, _ = fr.crop
    assert x0 <= 60 and x1 >= 260


def test_frame_wide_detail_uses_bands():
    rng = np.random.default_rng(0)
    img = Image.fromarray(rng.integers(0, 255, (400, 1200, 3), dtype=np.uint8))
    assert pa.frame(img, opts()).mode == "riempi"          # default: always fill
    fr = pa.frame(img, opts(soglia_adatta=0.6))
    assert fr.mode == "adatta" and fr.kept < 0.6
    assert pa.frame(img, opts(soglia_adatta=0.6, inquadratura="riempi")).mode == "riempi"


def test_frame_faces():
    img = Image.new("RGB", (1200, 800), (128, 128, 128))
    fr = pa.frame(img, opts(), faces=[(900, 200, 150, 150)])
    assert fr.mode == "riempi" and fr.crop[0] <= 900 and fr.crop[2] >= 1050
    wide = [(50, 200, 150, 150), (1000, 200, 150, 150)]
    fr = pa.frame(img, opts(), faces=wide)
    assert fr.mode == "riempi" and abs((fr.crop[0] + fr.crop[2]) / 2 - 600) < 1
    assert pa.frame(img, opts(soglia_adatta=0.6), faces=wide).mode == "adatta"


def test_frame_already_2_3():
    assert pa.frame(Image.new("RGB", (480, 720)), opts()).reason == "formato già 2:3"


def test_auto_saturation_limits():
    lo, hi = P.AUTO_SATURAZIONE_MIN, P.AUTO_SATURAZIONE_MAX
    vals = [pa.auto_saturation(s, lo, hi) for s in (0.0, 0.2, 0.3, 0.45, 0.9)]
    assert vals[0] == hi and vals[-1] == lo
    assert vals == sorted(vals, reverse=True)


def test_bands_stay_white_and_stretch_capped():
    img = Image.fromarray(np.full((300, 1500, 3), 100, np.uint8))
    img.paste((140, 120, 110), (0, 0, 1500, 150))
    sf6, params, fr = pa.auto_convert(img, opts(inquadratura="adatta"))
    assert fr.mode == "adatta"
    assert params["livelli"].endswith(f"x{P.AUTO_STIRAMENTO_MAX}")
    idx, _ = cf.decode(sf6)
    assert (idx[:100] == P.WHITE_INDEX).all() and (idx[-100:] == P.WHITE_INDEX).all()


def test_night_photo_not_brightened():
    rng = np.random.default_rng(3)
    a = rng.integers(5, 40, (720, 480, 3), dtype=np.uint8)
    a[300:340, 200:240] = 230                              # a lamp
    sf6, params, _ = pa.auto_convert(Image.fromarray(a), opts())
    assert params["livelli"].endswith("x1.0 (notturna)")
    idx, _ = cf.decode(sf6)
    assert (idx == P.BLACK_INDEX).mean() > 0.7              # stays dark
    _, day, _ = pa.auto_convert(Image.fromarray(a), opts(soglia_notte=0))
    assert "notturna" not in day["livelli"]
