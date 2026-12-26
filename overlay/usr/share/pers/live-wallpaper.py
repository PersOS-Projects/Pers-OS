"""Pers OS native wallpaper motion controller. No desktop overlay windows."""
import ast
import fcntl
import json
import math
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time
from urllib.parse import unquote, urlparse
import xml.etree.ElementTree as ET

from PIL import Image, ImageEnhance, ImageOps

WALLPAPERS = Path("/usr/share/wallpapers")
BACKGROUNDS = Path("/usr/share/backgrounds/pers")
NAMES = ("Pers", "PersBlue", "PersPurple", "PersMilkyWay",
         "PersGreenArcade", "PersGreenCitrine", "PersGreenContour", "PersGreenFacet",
         "PersGreenHalo", "PersGreenLattice", "PersGreenSatin", "PersGreenSignal")
CONFIG = Path(os.environ.get("XDG_CONFIG_HOME", str(Path.home() / ".config")))
CACHE = Path(os.environ.get("XDG_CACHE_HOME", str(Path.home() / ".cache"))) / "pers-live-wallpaper-v1"
DISABLED = CONFIG / "pers" / "wallpaper-motion-disabled"
PLUGIN = "ir.perslinux.motion"
FRAME_COUNT = 24
FRAME_SECONDS = 1.0
RUNNING = True


def command(*args):
    try:
        proc = subprocess.run(args, text=True, capture_output=True, timeout=4, check=False)
        return proc.stdout.strip() if proc.returncode == 0 else None
    except (OSError, subprocess.TimeoutExpired):
        return None


def source(name):
    if name not in NAMES:
        return None
    for candidate in (BACKGROUNDS / (name + ".png"),
                      WALLPAPERS / name / "contents/images/3840x2160.png",
                      WALLPAPERS / name / "contents/images/1920x1080.jpg"):
        if candidate.is_file():
            return candidate
    return None


def name_for(value):
    """Only recognize Pers assets and our own generated frames, never arbitrary user images."""
    if not isinstance(value, str) or not value:
        return None
    if value.startswith("file:"):
        url = urlparse(value)
        if url.netloc not in ("", "localhost"):
            return None
        value = unquote(url.path)
    path = Path(value)
    for root in (BACKGROUNDS, WALLPAPERS, CACHE):
        try:
            relative = path.relative_to(root)
        except ValueError:
            continue
        if not relative.parts or ".." in relative.parts:
            return None
        first = relative.parts[0]
        if root == BACKGROUNDS:
            name = Path(first).stem
        else:
            name = first
        return name if name in NAMES else None
    return None


def frame_directory(name):
    path = source(name)
    if path is None:
        return None
    info = path.stat()
    return CACHE / name / f"{info.st_size}-{info.st_mtime_ns}"


def frames(name):
    """Generate only the selected wallpaper once, preserving the original image."""
    directory = frame_directory(name)
    if directory is None:
        return None
    files = [directory / f"{i:02d}.jpg" for i in range(FRAME_COUNT)]
    if all(p.is_file() for p in files) and (directory / "loop.xml").is_file():
        return directory
    directory.mkdir(parents=True, exist_ok=True)
    with Image.open(source(name)) as original:
        image = original.convert("RGB")
        image = ImageOps.fit(image, (1920, 1080), Image.Resampling.LANCZOS)
        w, h = image.size
        for i, target in enumerate(files):
            phase = 2 * math.pi * i / FRAME_COUNT
            zoom = 1.055 + 0.025 * (1 - math.cos(phase))
            cw, ch = w / zoom, h / zoom
            x = (w - cw) * (0.5 + 0.30 * math.sin(phase))
            y = (h - ch) * (0.5 + 0.30 * math.cos(phase))
            frame = image.crop((x, y, x + cw, y + ch)).resize(
                (1920, 1080), Image.Resampling.LANCZOS)
            # Slow breathing light; the original Milky Way stars remain intact.
            frame = ImageEnhance.Brightness(frame).enhance(1 + 0.035 * math.sin(phase))
            tmp = target.with_suffix(".tmp")
            frame.save(tmp, format="JPEG", quality=89, optimize=True)
            tmp.replace(target)
    root = ET.Element("background")
    start = ET.SubElement(root, "starttime")
    for key, value in (("year", 2020), ("month", 1), ("day", 1),
                       ("hour", 0), ("minute", 0), ("second", 0)):
        ET.SubElement(start, key).text = str(value)
    for i, target in enumerate(files):
        static = ET.SubElement(root, "static")
        ET.SubElement(static, "duration").text = "0.1"
        ET.SubElement(static, "file").text = str(target)
        trans = ET.SubElement(root, "transition", {"type": "overlay"})
        ET.SubElement(trans, "duration").text = "0.9"
        ET.SubElement(trans, "from").text = str(target)
        ET.SubElement(trans, "to").text = str(files[(i + 1) % FRAME_COUNT])
    tmp = directory / "loop.tmp"
    ET.ElementTree(root).write(tmp, encoding="utf-8", xml_declaration=True)
    tmp.replace(directory / "loop.xml")
    return directory


def gaming():
    result = command("busctl", "--user", "--auto-start=no", "get-property",
                     "com.feralinteractive.GameMode", "/com/feralinteractive/GameMode",
                     "com.feralinteractive.GameMode", "ClientCount")
    return bool(result and re.fullmatch(r"[iux] [1-9][0-9]*", result))


def desired(value, active, desktop, phase):
    name = name_for(value)
    if name is None:
        return None
    original = source(name)
    if original is None:
        return None
    if not active:
        # Keep a user's native static selection untouched; restore only generated frames.
        return original if str(value).startswith(str(CACHE)) or str(value).startswith(CACHE.as_uri()) else None
    directory = frames(name)
    if directory:
        return directory / ("loop.xml" if desktop == "gnome" else f"{phase:02d}.jpg")
    return None


def gnome(active, phase):
    schema = "org.gnome.desktop.background"
    for key in ("picture-uri", "picture-uri-dark"):
        value = command("gsettings", "get", schema, key)
        if value is None:
            continue
        try:
            value = ast.literal_eval(value)
        except (ValueError, SyntaxError):
            continue
        target = desired(value, active, "gnome", phase)
        if target and target.as_uri() != value:
            command("gsettings", "set", schema, key, target.as_uri())


def xfce(active, phase):
    props = command("xfconf-query", "-c", "xfce4-desktop", "-l")
    if not props:
        return
    for prop in props.splitlines():
        if not prop.endswith("/last-image"):
            continue
        value = command("xfconf-query", "-c", "xfce4-desktop", "-p", prop)
        target = desired(value, active, "xfce", phase)
        if target and str(target) != value:
            command("xfconf-query", "-c", "xfce4-desktop", "-p", prop, "-s", str(target))


RON_SOURCE = re.compile(r'(\bsource:\s*Path\()("(?:[^"\\]|\\.)*")(\))')


def cosmic(active, phase):
    for kind in ("CosmicBackground", "CosmicBackground.Dark", "CosmicBackground.Light"):
        directory = CONFIG / "cosmic" / ("com.system76." + kind) / "v1"
        if not directory.is_dir():
            continue
        for path in directory.iterdir():
            if path.name == "same-on-all" or not path.is_file() or path.is_symlink():
                continue
            try:
                content = path.read_text()
                match = RON_SOURCE.search(content)
                if not match:
                    continue
                value = json.loads(match[2])
                target = desired(value, active, "cosmic", phase)
                if not target or str(target) == value:
                    continue
                updated = content[:match.start(2)] + json.dumps(str(target)) + content[match.end(2):]
                # Atomic update, and don't overwrite a change made by cosmic-settings.
                tmp = directory.parent / ("." + path.name + ".pers-motion")
                tmp.write_text(updated)
                if path.read_text() == content:
                    tmp.replace(path)
                else:
                    tmp.unlink(missing_ok=True)
            except (OSError, ValueError):
                continue


def plasma(active, _phase):
    # Plasma's own wallpaper plugin provides smooth GPU-composited motion.
    # No image reloads or external windows. Use the script API to preserve all desktop widgets.
    names = json.dumps({name: source(name).as_uri() for name in NAMES if source(name)})
    script = """
        const names = %s;
        const enabled = %s;
        const plugin = %s;
        const backgrounds = "/usr/share/backgrounds/pers/";
        const wallpapers = "/usr/share/wallpapers/";
        for (const d of desktops()) {
            if (d.wallpaperPlugin === plugin) {
                d.currentConfigGroup = ["Wallpaper", plugin, "General"];
                if (String(d.readConfig("Paused")) !== String(!enabled)) {
                    d.writeConfig("Paused", !enabled);
                    d.reloadConfig();
                }
                continue;
            }
            if (!enabled || d.wallpaperPlugin !== "org.kde.image") continue;
            d.currentConfigGroup = ["Wallpaper", "org.kde.image", "General"];
            let image = String(d.readConfig("Image"));
            if (image.startsWith("file://")) image = image.slice(7);
            let name = "";
            if (image.startsWith(backgrounds))
                name = image.slice(backgrounds.length).split(".")[0];
            else if (image.startsWith(wallpapers))
                name = image.slice(wallpapers.length).split("/")[0];
            if (!Object.prototype.hasOwnProperty.call(names, name)) continue;
            d.wallpaperPlugin = plugin;
            d.currentConfigGroup = ["Wallpaper", plugin, "General"];
            d.writeConfig("Image", names[name]);
            d.writeConfig("Paused", false);
            d.reloadConfig();
        }
    """ % (names, json.dumps(active), json.dumps(PLUGIN))
    command("qdbus6", "org.kde.plasmashell", "/PlasmaShell",
            "org.kde.PlasmaShell.evaluateScript", script)


def backend():
    desktop = os.environ.get("XDG_CURRENT_DESKTOP", "").lower()
    for name, function in (("kde", plasma), ("gnome", gnome), ("xfce", xfce), ("cosmic", cosmic)):
        if name in desktop:
            return name, function
    return None, None


def stop(_signum, _frame):
    global RUNNING
    RUNNING = False


def main():
    if "--toggle" in sys.argv:
        DISABLED.parent.mkdir(parents=True, exist_ok=True)
        if DISABLED.exists():
            DISABLED.unlink()
            message = "Wallpaper motion enabled"
        else:
            DISABLED.touch()
            message = "Wallpaper motion disabled"
        command("notify-send", "Pers Wallpapers", message)
        return
    if os.geteuid() == 0:
        return
    name, apply = backend()
    if apply is None:
        return
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR", str(CACHE)))
    runtime.mkdir(parents=True, exist_ok=True)
    with (runtime / "pers-live-wallpaper.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return
        signal.signal(signal.SIGTERM, stop)
        signal.signal(signal.SIGINT, stop)
        while RUNNING:
            active = not DISABLED.exists() and not gaming()
            phase = int(time.monotonic() / FRAME_SECONDS) % FRAME_COUNT
            try:
                apply(active, phase)
            except (OSError, ValueError) as error:
                print(f"Pers Wallpaper: {error}", file=sys.stderr)
            # Only the stepped backends need a frame change each second.
            time.sleep(FRAME_SECONDS if active and name in ("xfce", "cosmic") else 3)


if __name__ == "__main__":
    main()
