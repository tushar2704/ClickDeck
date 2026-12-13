"""Post-build PlatformIO script for ClickDeck Cardputer-Adv firmwares.

Produces:
  - dist/<slug>_app.bin    (M5Launcher SD / BootHub ota_0 compatible app binary)
  - dist/<slug>_merged.bin (Full 0x0 Web Serial flash image)
  - dist/SHA256SUMS        (SHA-256 digests of both binaries)

Also enforces ClickDeck Zero-PSRAM and Flash size budgets:
  - App binary < 3.2 MB (or custom_max_app_bytes for protected factory partition)
  - Static RAM (.data + .bss) < 100 KB (102,400 bytes)
"""

Import("env")

import hashlib
import os
import re
import shutil
import subprocess
import sys


DEFAULT_MAX_APP_BYTES = 3200000  # < 3.2 MB (fits M5Launcher & 0x330000 ota_0)
MAX_STATIC_RAM_BYTES = 102400    # < 100 KB static RAM (preserves >= 200 KB heap)


def sha256_file(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def audit_elf_ram(elf_path: str, size_tool: str) -> tuple[int, int, int]:
    """Return (flash_bytes, dram_data, dram_bss) in bytes using `size -A`."""
    try:
        proc = subprocess.run(
            [size_tool, "-A", elf_path],
            capture_output=True,
            text=True,
            check=True,
        )
    except Exception as exc:
        print(f"[ClickDeck Audit] Warning: could not run size tool ({exc})")
        return (0, 0, 0)

    sections = {}
    for line in proc.stdout.splitlines():
        m = re.match(r"^\s*(\S+)\s+(\d+)\s+\d+\s*$", line)
        if m:
            sections[m.group(1)] = int(m.group(2))

    flash_b = sections.get(".flash.text", 0) + sections.get(".flash.rodata", 0)
    data_b = sections.get(".dram0.data", 0)
    bss_b = sections.get(".dram0.bss", 0)
    return (flash_b, data_b, bss_b)


def post_build_package(source, target, env):
    project_dir = env.subst("$PROJECT_DIR")
    build_dir = env.subst("$BUILD_DIR")
    progname = env.subst("${PROGNAME}")

    fw_bin = os.path.join(build_dir, f"{progname}.bin")
    fw_elf = os.path.join(build_dir, f"{progname}.elf")
    if not os.path.isfile(fw_bin):
        sys.stderr.write(f"[ClickDeck] Missing firmware binary: {fw_bin}\n")
        env.Exit(1)

    slug = env.GetProjectOption("custom_app_slug", os.path.basename(project_dir))
    max_app_bytes = int(env.GetProjectOption("custom_max_app_bytes", str(DEFAULT_MAX_APP_BYTES)))

    dist_dir = os.path.join(project_dir, "dist")
    os.makedirs(dist_dir, exist_ok=True)

    app_bin_out = os.path.join(dist_dir, f"{slug}_app.bin")
    merged_bin_out = os.path.join(dist_dir, f"{slug}_merged.bin")
    sums_out = os.path.join(dist_dir, "SHA256SUMS")

    shutil.copy2(fw_bin, app_bin_out)
    app_size = os.path.getsize(app_bin_out)

    # 1. Flash size audit
    print(f"[ClickDeck Audit] App binary : {app_bin_out} ({app_size:,} / {max_app_bytes:,} bytes)")
    if app_size > max_app_bytes:
        sys.stderr.write(
            f"[ClickDeck Audit] ERROR: {slug}_app.bin ({app_size} bytes) exceeds limit ({max_app_bytes} bytes)!\n"
        )
        env.Exit(1)

    # 2. Static RAM audit
    size_cmd = env.subst("$SIZETOOL") or "xtensa-esp32s3-elf-size"
    if not shutil.which(size_cmd):
        tc_dir = env.PioPlatform().get_package_dir("toolchain-xtensa-esp32s3")
        if tc_dir:
            cand = os.path.join(tc_dir, "bin", "xtensa-esp32s3-elf-size")
            if os.path.isfile(cand):
                size_cmd = cand

    text_b, data_b, bss_b = audit_elf_ram(fw_elf, size_cmd)
    static_ram = data_b + bss_b
    est_free_headroom = 327680 - static_ram
    print(
        f"[ClickDeck Audit] Static RAM : {static_ram:,} bytes (data={data_b:,}, bss={bss_b:,}) "
        f"| Est. headroom: {est_free_headroom:,} bytes | Max: {MAX_STATIC_RAM_BYTES:,} bytes"
    )
    if static_ram > MAX_STATIC_RAM_BYTES:
        sys.stderr.write(
            f"[ClickDeck Audit] ERROR: Static RAM ({static_ram} bytes) exceeds 100 KB budget ({MAX_STATIC_RAM_BYTES} bytes)!\n"
        )
        env.Exit(1)

    # 3. Build 0x0 merged Web Serial binary via esptool.py
    platform = env.PioPlatform()
    esptool_dir = platform.get_package_dir("tool-esptoolpy")
    esptool_py = os.path.join(esptool_dir, "esptool.py") if esptool_dir else ""
    if not esptool_py or not os.path.isfile(esptool_py):
        sys.stderr.write("[ClickDeck] ERROR: tool-esptoolpy/esptool.py not found.\n")
        env.Exit(1)

    board = env.BoardConfig()
    flash_mode = env.subst("${__get_board_flash_mode(__env__)}") or board.get("build.flash_mode", "qio")
    flash_freq = env.subst("${__get_board_f_image(__env__)}") or "80m"
    flash_size = board.get("upload.flash_size", "8MB")
    app_offset = env.subst("$ESP32_APP_OFFSET") or "0x10000"

    merge_cmd = [
        env.subst("$PYTHONEXE"),
        esptool_py,
        "--chip",
        "esp32s3",
        "merge_bin",
        "-o",
        merged_bin_out,
        "--flash_mode",
        flash_mode,
        "--flash_freq",
        flash_freq,
        "--flash_size",
        flash_size,
    ]

    for img_offset, img_path in env.get("FLASH_EXTRA_IMAGES", []):
        resolved = env.subst(img_path)
        if os.path.isfile(resolved):
            merge_cmd.extend([str(img_offset), resolved])

    merge_cmd.extend([str(app_offset), fw_bin])

    subprocess.run(merge_cmd, check=True)
    merged_size = os.path.getsize(merged_bin_out)
    print(f"[ClickDeck Audit] Merged bin : {merged_bin_out} ({merged_size:,} bytes)")

    # 4. Write SHA256SUMS
    with open(sums_out, "w", encoding="utf-8") as fh:
        fh.write(f"{sha256_file(app_bin_out)}  {os.path.basename(app_bin_out)}\n")
        fh.write(f"{sha256_file(merged_bin_out)}  {os.path.basename(merged_bin_out)}\n")
    print(f"[ClickDeck Audit] Checksums  : {sums_out}")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", post_build_package)
