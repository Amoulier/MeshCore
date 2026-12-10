"""Exercise real Companion UI methods and control-page drawing against fake I/O."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sanitize", action="store_true")
parser.add_argument("--source-ref", help="Read production UI from an existing Git commit")
args = parser.parse_args()


def read(path):
    if args.source_ref:
        return subprocess.check_output(
            ["git", "show", f"{args.source_ref}:{path}"], cwd=root, encoding="utf-8")
    return (root / path).read_text(encoding="utf-8")


def section(text, start, end):
    assert text.count(start) == 1 and text.count(end) == 1, "Production extraction anchors changed"
    return text.split(start, 1)[1].split(end, 1)[0]


ui_path = "src/helpers/ui/companion-new/"
source = read(ui_path + "UITask.cpp")
declaration = read(ui_path + "UITask.h")
# Use the actual class declaration, exposing state only to the fixture. Arduino
# unsigned long is 32-bit; keep that ABI when running on 64-bit Linux hosts.
declaration = re.sub(r"^[ \t]*#include[^\n]*\n", "", declaration, flags=re.MULTILINE)
declaration = declaration.replace("class UITask :", "struct UITask :", 1)
declaration = declaration.replace("unsigned long", "uint32_t")
methods_start = "void UITask::begin("
assert source.count(methods_start) == 1
methods = methods_start + source.split(methods_start, 1)[1]
helpers = read("src/helpers/TxtDataHelpers.cpp")
copy_method = "void StrHelper::strzcpy" + section(
    helpers, "void StrHelper::strzcpy", "bool StrHelper::isBlank")

page_methods = "struct ControlPageFixture { UITask* _task; NodePrefs* _node_prefs;\n"
for name, next_name in (("BLUETOOTH", "SOUNDS"), ("SOUNDS", "LEDS"), ("LEDS", "ADVERT")):
    body = section(source, f"}} else if (_page == HomePage::{name}) {{",
                   f"}} else if (_page == HomePage::{next_name}) {{")
    # These are boundaries of board/page conditionals, not part of drawing.
    body = re.sub(r"^\s*#(?:endif|ifdef MUZI_BASE_SUPERIO)\s*$", "", body, flags=re.MULTILINE)
    page_methods += f"void draw{name}(DisplayDriver& display) {{ char tmp[80];\n{body}\n}}\n"
page_methods += "};\n"

icons = read(ui_path + "icons.h")
manifest = json.loads(read(ui_path + "material/manifest.json"))
for name, expected in manifest["bitmaps_sha256"].items():
    match = re.search(rf"static const uint8_t {name}\[\] = \{{(.*?)\}};", icons, re.DOTALL)
    assert match, f"Missing approved icon {name}"
    bitmap = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]+)", match[1]))
    assert len(bitmap) == 128 and hashlib.sha256(bitmap).hexdigest() == expected

compiler = shutil.which("g++")
if not compiler:
    raise SystemExit("g++ is required")
with tempfile.TemporaryDirectory(prefix="superbase-ui-") as temporary:
    output = Path(temporary)
    for name, text in (("ui-declaration.inc", declaration), ("ui-methods.inc", methods),
                       ("ui-pages.inc", page_methods), ("ui-icons.inc", icons),
                       ("ui-copy.inc", copy_method)):
        (output / name).write_text(text, encoding="utf-8")
    executable = output / "superbase-ui.exe"
    flags = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-g"] if args.sanitize else []
    subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Wno-unused-parameter",
                    "-Wno-unused-variable", *flags, "-Isrc", "-I" + str(output),
                    "test/superbase_ui/regression.cpp", "-o", str(executable)], cwd=root, check=True)
    subprocess.run([str(executable)], check=True)
