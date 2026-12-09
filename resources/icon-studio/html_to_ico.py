#!/usr/bin/env python3
"""Render icon.html in a browser and save it as a multi-size Windows icon."""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

FOLDER = Path(__file__).resolve().parent
SIZES = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)]


def find_browser():
    for name in ("msedge", "chrome"):
        if browser := shutil.which(name):
            return Path(browser)

    roots = (
        os.environ.get("ProgramFiles(x86)"),
        os.environ.get("ProgramFiles"),
        os.environ.get("LocalAppData"),
    )
    for root in filter(None, roots):
        for browser in (
            Path(root) / "Microsoft/Edge/Application/msedge.exe",
            Path(root) / "Google/Chrome/Application/chrome.exe",
        ):
            if browser.is_file():
                return browser
    raise FileNotFoundError("Install Microsoft Edge or Google Chrome to render the HTML.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("html", nargs="?", type=Path, default=FOLDER / "icon.html")
    parser.add_argument("-o", "--output", type=Path, default=FOLDER / "Videam.ico")
    args = parser.parse_args()

    source, output = args.html.resolve(), args.output.resolve()
    if not source.is_file():
        parser.error(f"HTML file not found: {source}")
    if source == output:
        parser.error("The output must not overwrite the HTML source.")

    try:
        browser = find_browser()
        with tempfile.TemporaryDirectory() as temp:
            png = Path(temp) / "icon.png"
            subprocess.run(
                [
                    str(browser), "--headless", "--disable-gpu",
                    "--default-background-color=00000000",
                    "--force-device-scale-factor=1",
                    "--hide-scrollbars", "--window-size=512,512",
                    "--virtual-time-budget=2000",
                    f"--user-data-dir={Path(temp) / 'profile'}",
                    f"--screenshot={png}", source.as_uri(),
                ],
                check=True,
                capture_output=True,
                text=True,
                timeout=60,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            )
            with Image.open(png) as image:
                if image.size != (512, 512):
                    raise ValueError(f"Expected a 512x512 render, got {image.size}.")
                output.parent.mkdir(parents=True, exist_ok=True)
                image.convert("RGBA").save(output, format="ICO", sizes=SIZES)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f"Could not create icon: {error}", file=sys.stderr)
        if isinstance(error, subprocess.CalledProcessError) and error.stderr:
            print(error.stderr.strip(), file=sys.stderr)
        return 1

    print(f"Created {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
