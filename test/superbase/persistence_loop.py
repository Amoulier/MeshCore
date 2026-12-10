"""Compile actual Companion persistence, buzzer CLI and DFU loop methods."""
from pathlib import Path
import argparse
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--sanitize", action="store_true")
args = parser.parse_args()
compiler = shutil.which("g++")
if not compiler:
    raise SystemExit("g++ is required for the Companion persistence regressions")


def method(source, signature):
    if source.count(signature) != 1:
        raise AssertionError(f"Ambiguous or changed production method: {signature}")
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


header = (root / "examples/companion_radio/MyMesh.h").read_text(encoding="utf-8")
mesh = (root / "examples/companion_radio/MyMesh.cpp").read_text(encoding="utf-8")
main = (root / "examples/companion_radio/main.cpp").read_text(encoding="utf-8")
storage = (root / "examples/companion_radio/DataStore.cpp").read_text(encoding="utf-8")
adapter_start = "namespace {\n// ConfigSerializer only checks the closing braces."
assert storage.count(adapter_start) == 1
adapters = storage[storage.index(adapter_start):storage.index("\n#endif", storage.index(adapter_start))]
storage_method = method(storage, "bool DataStore::savePrefs(NodePrefs& _prefs)")
utils = (root / "src/Utils.cpp").read_text(encoding="utf-8")
hex_table = [line for line in utils.splitlines() if line.startswith("static const char hex_chars[] = ")]
assert len(hex_table) == 1
hex_helpers = '#include <Utils.h>\nnamespace mesh {\n' + hex_table[0] + "\n" + "\n".join(
    method(utils, signature) for signature in (
        "void Utils::printHex(Stream& s, const uint8_t* src, size_t len)",
        "static uint8_t hexVal(char c)",
        "bool Utils::fromHex(uint8_t* dest, int dest_size, const char *src_hex)")) + "\n}"
retry_start = "void MyMesh::loop() {\n  BaseChatMesh::loop();"
retry_end = "\n  if (_cli_rescue) {"
assert mesh.count(retry_start) == mesh.count(retry_end) == 1
retry = mesh[mesh.index(retry_start):mesh.index(retry_end, mesh.index(retry_start))] + "\n}"
cli_start = '#ifdef PIN_BUZZER\n  if (strcmp(command, "get buzzer") == 0) {'
cli_end = '\n  if (memcmp(command, "set pin ", 8) == 0) {'
assert mesh.count(cli_start) == mesh.count(cli_end) == 1
cli = mesh[mesh.index(cli_start):mesh.index(cli_end)]
custom_start = '} else if (cmd_frame[0] == CMD_SET_CUSTOM_VAR && len >= 4) {'
custom_end = '} else if (cmd_frame[0] == CMD_GET_ADVERT_PATH && len >= PUB_KEY_SIZE+2) {'
assert mesh.count(custom_start) == mesh.count(custom_end) == 1
custom = mesh[mesh.index(custom_start) + len(custom_start):mesh.index(custom_end)]
state = "\n".join(method(header, sig) for sig in (
    "void savePrefs() override", "bool savePrefsChecked()", "bool prepareForShutdown()"))
loop = "\n".join(method(main, sig) for sig in (
    "static bool serviceSuperbaseDfu()", "static bool loopCore()",
    "static void loopDuringDisplayRefresh() {", "void loop() {"))

with tempfile.TemporaryDirectory(prefix="superbase-persistence-loop-") as output:
    output = Path(output)
    (output / "persistence-production.inc").write_text(state, encoding="utf-8")
    (output / "retry-production.inc").write_text(retry, encoding="utf-8")
    (output / "buzzer-cli-production.inc").write_text(cli, encoding="utf-8")
    (output / "custom-var-production.inc").write_text(custom, encoding="utf-8")
    (output / "main-loop-production.inc").write_text(loop, encoding="utf-8")
    (output / "storage-production.inc").write_text(adapters + "\n" + storage_method, encoding="utf-8")
    (output / "hex-production.inc").write_text(hex_helpers, encoding="utf-8")
    common = [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-g",
              "-DMUZI_BASE_SUPERIO", "-DPIN_BUZZER=22", "-DBLE_PIN_CODE=123456",
              "-DDISPLAY_CLASS=MockDisplay", "-DEINK_REFRESH_LOOP", "-DNRF52_PLATFORM",
              "-DHAS_EXTERNAL_WATCHDOG", "-DENV_INCLUDE_GPS=1", "-Isrc", "-I" + str(output)]
    if args.sanitize:
        common += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    for name in ("persistence_state", "main_loop"):
        executable = output / (name + ".exe")
        subprocess.run([*common, str(root / "test/superbase" / (name + ".cpp")),
                        "-o", str(executable)], cwd=root, check=True)
        subprocess.run([str(executable)], check=True)
    executable = output / "preference-write.exe"
    # The fake Stream provides Arduino Print's conversion/dispatch boundary;
    # serialization and every production write/flush/rename decision are real.
    storage_common = [compiler, "-std=c++17", "-Wall", "-Wextra", "-g",
                      "-Wno-unused-parameter", "-Wno-sign-compare", "-Wno-implicit-fallthrough",
                      "-DMUZI_BASE_SUPERIO", "-Itest/superbase/storage_mocks", "-Isrc", "-I" + str(output)]
    if args.sanitize:
        storage_common += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    subprocess.run([*storage_common, "test/superbase/preference_write.cpp", "src/helpers/ConfigSerializer.cpp",
                    "-o", str(executable)], cwd=root, check=True)
    subprocess.run([str(executable)], check=True)
