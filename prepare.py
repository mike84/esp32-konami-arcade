"""Fetch the locked hardware support and generate an ESP-IDF project."""
import os
from pathlib import Path
import subprocess
import sys

REV = "2a8aa0717eb95d573542c16a35d4150366a2a5af"
os.chdir(Path(__file__).resolve().parent)
platform = Path(os.environ.get("ARCADE_PLATFORM", ".deps/platform")).resolve()
if "ARCADE_PLATFORM" not in os.environ:
    if not (platform / ".git").is_dir():
        if platform.exists() and any(platform.iterdir()):
            raise SystemExit(f"Expected an empty directory at {platform}")
        subprocess.run(["git", "init", "-q", platform], check=True)
    git = ["git", "-C", platform]
    if subprocess.run(git + ["rev-parse", "--verify", "--quiet", "HEAD"], capture_output=True).returncode:
        subprocess.run(git + ["fetch", "--depth=1", "https://github.com/mike84/esp32-arcade-platform.git", REV], check=True)
        subprocess.run(git + ["checkout", "--detach", REV], check=True)
    if subprocess.check_output(git + ["rev-parse", "HEAD"], text=True).strip() != REV:
        raise SystemExit("Platform revision changed. Move .deps/platform aside and retry.")
sys.path.insert(0, str(platform))
import arcade
arcade.prepare("konami")
