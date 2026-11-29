"""Build/configure only. This utility deliberately has no upload operation."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
MODELS = ("g1", "g2-pm2105", "g2-pm2005")

def export_firmware(config_path, secrets_path=None):
    """Keep ESPHome's originals and add device/version-labelled copies beside them."""
    from esphome.config import read_config
    from esphome.core import CORE
    from esphome import yaml_util

    original_secrets = yaml_util.SECRET_YAML
    if secrets_path is not None:
        yaml_util.SECRET_YAML = str(secrets_path)
    CORE.reset()
    try:
        CORE.config_path = config_path
        config = read_config({})
        if config is None:
            raise RuntimeError(f"Could not read firmware metadata from {config_path}")
        name = config["esphome"]["name"]
        version = re.sub(r"[^A-Za-z0-9._-]", "-", str(config["esphome"]["project"]["version"]))
        directory = CORE.firmware_bin.parent
        for kind in ("factory", "ota"):
            source = directory / f"firmware.{kind}.bin"
            destination = directory / f"{name}.firmware.{version}.{kind}.bin"
            shutil.copy2(source, destination)
            print(f"Firmware: {destination}", flush=True)
    finally:
        CORE.reset()
        yaml_util.SECRET_YAML = original_secrets

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", choices=(*MODELS, "all"))
    parser.add_argument("--config-only", action="store_true")
    parser.add_argument("--secrets", type=Path, metavar="PATH",
                        help="Secrets YAML file (relative to the current directory); default: devices/secrets.yaml")
    args = parser.parse_args()
    secrets_path = args.secrets.expanduser().resolve() if args.secrets is not None else None
    if secrets_path is not None and not secrets_path.is_file():
        parser.error(f"Secrets file does not exist or is not a file: {secrets_path}")
    if secrets_path is None and not (ROOT / "devices/secrets.yaml").exists():
        parser.error("Create devices/secrets.yaml using the documented local setup first")
    env = os.environ | {
        "PLATFORMIO_CORE_DIR": str(ROOT / ".local/platformio"),
        "XDG_CACHE_HOME": str(ROOT / ".local/cache"),
        "PIP_CACHE_DIR": str(ROOT / ".local/pip-cache"),
    }
    for model in MODELS if args.model == "all" else (args.model,):
        config_path = ROOT / "devices" / f"{model}.yaml"
        command = [sys.executable, "-m", "esphome"]
        if secrets_path is not None:
            # An absolute SECRET_YAML applies to !secret in every included package.
            # Keep the override inside this child process; never swap local files.
            command = [sys.executable, "-c",
                       "import runpy, sys; from esphome import yaml_util; "
                       "yaml_util.SECRET_YAML = sys.argv.pop(1); "
                       "runpy.run_module('esphome', run_name='__main__')",
                       str(secrets_path)]
        subprocess.run([*command, "config" if args.config_only else "compile", str(config_path)], cwd=ROOT, env=env, check=True)
        if not args.config_only:
            export_firmware(config_path, secrets_path)

if __name__ == "__main__":
    main()
