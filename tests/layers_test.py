"""Regression checks for unity-build layer enforcement."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_layers import check

with TemporaryDirectory() as tmp:
    root = Path(tmp)
    src = root / "src"
    src.mkdir()
    exceptions = root / "exceptions.txt"
    exceptions.write_text("")
    (src / "ui.c").write_text("static void redraw(void) {}\n")
    store = src / "project_save.c"
    store.write_text('/* ui_message("ignored"); */\nstatic int save(void) { return 0; }')
    assert check(root, exceptions) == []
    store.write_text('#include "ui.c"\nstatic void save(void) { redraw(); }\n')
    errors = check(root, exceptions)
    assert any("includes higher layer" in line for line in errors)
    assert any("upward call to redraw" in line for line in errors)
    store.write_text("static void save(void) { transport_req = 2; }")
    assert any("request interface" in line for line in check(root, exceptions))
    store.write_text("static void save(void) { fm1_enc_take(0); }")
    assert any("encoder access" in line for line in check(root, exceptions))
    store.write_text("")
    exceptions.write_text("src/project_save.c redraw\n")
    assert any("unused exception" in line for line in check(root, exceptions))
print("Layer checks reject upward calls, includes, mailbox writes and encoder bypass")
