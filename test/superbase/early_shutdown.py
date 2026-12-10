"""Check actual board protective shutdown before filesystem initialization."""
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
if compiler is None:
    raise SystemExit("g++ is required for the early-shutdown regression")
source = (root / "variants/muzi_base/MuziBaseBoard.cpp").read_text(encoding="utf-8")
signature = "void MuziBaseBoard::initiateShutdown(uint8_t reason) {"
assert source.count(signature) == 1
start = source.index(signature)
end = source.index("{", start) + 1
depth = 1
while depth:
    depth += (source[end] == "{") - (source[end] == "}")
    end += 1
method = source[start:end]
header = (root / "src/helpers/NRF52Board.h").read_text(encoding="utf-8")
reasons = "\n".join(line for line in header.splitlines() if line.startswith("#define SHUTDOWN_REASON_"))
assert "SHUTDOWN_REASON_BOOT_PROTECT" in reasons and "SHUTDOWN_REASON_LOW_VOLTAGE" in reasons
with tempfile.TemporaryDirectory(prefix="superbase-early-shutdown-") as output:
    output = Path(output)
    (output / "early-shutdown-production.inc").write_text(reasons + "\n" + method, encoding="utf-8")
    executable = output / "early-shutdown.exe"
    command = [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-g", "-I" + str(output)]
    if args.sanitize:
        command += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    subprocess.run([*command, "test/superbase/early_shutdown.cpp", "-o", str(executable)], cwd=root, check=True)
    subprocess.run([str(executable)], check=True)
