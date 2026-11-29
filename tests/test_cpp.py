from pathlib import Path
import os
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]

def test_cpp_protocols(tmp_path):
    env = os.environ | {"ZIG_GLOBAL_CACHE_DIR": str(ROOT / ".local/zig-cache")}
    for source in ("test_protocol.cpp", "test_components.cpp", "test_pm_layout.cpp", "test_wifi_reset.cpp", "test_voc_relative.cpp", "test_stock.cpp", "test_sgp30_baseline.cpp", "test_sgp30_driver.cpp"):
        output = tmp_path / source.removesuffix(".cpp")
        args = [sys.executable, "-m", "ziglang", "c++", "-std=c++17", "-ffp-contract=off", "-Wall", "-Wextra", "-Werror", "-I" + str(ROOT / "tests/stubs"), "-I" + str(ROOT), str(ROOT / "tests" / source), "-o", str(output)]
        if source == "test_sgp30_driver.cpp":
            args.insert(4, "-I" + str(ROOT / "tests/sgp30_stubs"))
        subprocess.run(args, cwd=ROOT, env=env, check=True)
        subprocess.run([str(output)], check=True)
