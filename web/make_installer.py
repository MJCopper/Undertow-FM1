#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# (custom) undertow's installer page for its GitHub Pages site, from Undertow's web/index_pkg.html: the same installer
# (package, USB transfer and current backup modules inlined, as web/make_site.py does) with the fork's package, name and
# links. The site's layout is flat (installer/, editor/, firmware/), not make_site.py's webapp/installer/.
#   web/make_installer.py build/undertow.1.2.fwsc "v1.2" site
#     -> site/installer/index.html, site/firmware/undertow.1.2.fwsc (+ LICENSE, LICENSING.md, LICENSES/)
import html as H
import json
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from make_site import product_of, installer_bundle  # noqa: E402

REPO = "https://github.com/MJCopper/Undertow-FM1"


# (custom) UNDERTOW's logo in the page's own colours (as web/editor.html wears it)
BRAND_CSS = """  h1.brand { display: flex; align-items: center; flex-wrap: wrap; gap: 12px; }
  h1.brand svg { height: 100px; max-width: 100%; width: auto; display: block; }
  h1.brand .ed { font-size: 16px; font-weight: 600; color: var(--dim); }
"""


def main(pkg, version, out):
    name = "undertow." + re.sub(r"[^A-Za-z0-9.-]", "-", version.removeprefix("v")) + ".fwsc"
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    shutil.copy(HERE.parent / "docs/logo/undertow-favicon-32.png", out / "favicon.png")
    raw = Path(pkg).read_bytes()
    product = product_of(raw)
    if not product.startswith("FM-1_742"):
        raise SystemExit(f"{pkg}: identity {product!r} is not undertow's (FM-1_742xx)")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no Undertow loader in it (an official package patched? the site ships ./build.sh's)")
    page = (HERE / "index_pkg.html").read_text(encoding="utf-8")
    logo = (HERE.parent / "docs" / "logo" / "undertow-logo.svg").read_text(encoding="utf-8").strip()   # (make_logo.py)
    lib = installer_bundle()
    meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name,
                       "packages": [{"product": product, "pkg": "../firmware/" + name}]})
    swaps = [
        ("/*LIB*/", lib), ("/*META*/", meta),
        ("</style>", BRAND_CSS + "</style>"),
        (re.search(r'<h1 class="brand">.*?</h1>', page, re.S).group(0), "<h1 class=\"brand\">" + logo + "<span class=\"ed\">installer</span></h1>\n"
         "  <p class=\"small\">Undertow firmware for the FM-1 (" + H.escape(version)
         + "). This page installs Undertow.</p>"),
        ("../../firmware/", "../firmware/"),
        ('<p><a href="../../learn/" style="color:inherit" data-t="learn"></a></p>',
         f'<p><a href="{REPO}/blob/main/docs/PERFORMANCE.md" style="color:inherit">Performance guide</a> · '
         f'<a href="{REPO}/blob/main/docs/PERFORMANCE.es.md" style="color:inherit">Guía de performance</a></p>'),
        ("M-VAVE, FM-1 and SMK-37 are trademarks of their respective owners.<br>",
         "M-VAVE, FM-1 and SMK-37 are trademarks of their respective owners; other product names in the guides only "
         "describe what a feature was modelled on. undertow is not affiliated with or endorsed by any of them.<br>"),
    ]
    for old, new in swaps:
        if old not in page:
            raise SystemExit(f"index_pkg.html: {old[:60]!r} not found; update make_installer.py")
        page = page.replace(old, new)
    inst, fw = out / "installer", out / "firmware"
    for d in (inst, fw / "LICENSES"):
        d.mkdir(parents=True, exist_ok=True)
    (inst / "index.html").write_text(page, encoding="utf-8")
    (fw / name).write_bytes(raw)
    names = sorted(f.name for f in (HERE.parent / "LICENSES").glob("*.txt"))
    for n in names:
        shutil.copy(HERE.parent / "LICENSES" / n, fw / "LICENSES" / n)
    (fw / "LICENSES" / "index.html").write_text(
        '<!doctype html><meta charset="utf-8"><title>undertow licences</title><h1>Licence texts</h1><ul>'
        + "".join(f'<li><a href="{n}">{n}</a></li>' for n in names)
        + '</ul><p><a href="../LICENSING.md">LICENSING.md</a> · <a href="../LICENSE">LICENSE (GPL-3.0)</a></p>\n',
        encoding="utf-8")
    for doc in ("LICENSE", "LICENSING.md"):
        shutil.copy(HERE.parent / doc, fw / doc)
    print(f"installer: {inst / 'index.html'} ({len(page)} B), firmware/{name} ({len(raw)} B, {product})")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit(__doc__ or "usage: make_installer.py PKG VERSION OUT")
    main(*sys.argv[1:])
