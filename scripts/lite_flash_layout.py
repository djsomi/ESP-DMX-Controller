"""Relocate Arduino OTA metadata and verify the actual Lite upload inputs."""
import json
from pathlib import Path
import sys

from SCons.Script import COMMAND_LINE_TARGETS
from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
sys.dont_write_bytecode = True
root = Path(env.subst("$PROJECT_DIR"))
sys.path.insert(0, str(root / "scripts"))
from firmware_layout import inspect_lite, validate_lite_table, partition_sdk, validate_linked_assets, write_json
from build_provenance import identity
from web_asset_pipeline import verify, build_source_digest

platform = env.PioPlatform()
framework = Path(platform.get_package_dir("framework-arduinoespressif32"))
esptool = Path(platform.get_package_dir("tool-esptoolpy"))
build = Path(env.subst("$BUILD_DIR"))
board = env.BoardConfig()
if (env.subst("$PIOENV"), board.get("build.mcu"), board.get("upload.flash_size"),
    board.get("build.flash_mode"), board.get("build.f_flash")) != (
        "esp32lite_unit", "esp32", "4MB", "dio", "40000000L"):
    raise RuntimeError("Lite layout requires ESP32, 4MB, DIO and 40 MHz")

csv = root / "partitions/esp32lite_4mb_ota.csv"
if (root / board.get("build.partitions")).resolve() != csv.resolve():
    raise RuntimeError("Unexpected Lite partition CSV")
table = partition_sdk(framework).PartitionTable.from_csv(csv.read_text())
validate_lite_table(table)

# Arduino's default boot_app0 at 0xe000 would write into Lite NVS.
# PlatformIO has already copied FLASH_EXTRA_IMAGES into UPLOADERFLAGS.
extras = [(offset, env.subst(path)) for offset, path in env["FLASH_EXTRA_IMAGES"]]
if [(int(offset, 0), Path(path).name) for offset, path in extras] != [
        (0x1000, "bootloader.bin"), (0x8000, "partitions.bin"), (0xe000, "boot_app0.bin")]:
    raise RuntimeError("Unexpected Arduino classic ESP32 extra images")
flags = list(env["UPLOADERFLAGS"])
if flags[-6:] != [part for image in extras for part in image]:
    raise RuntimeError("PlatformIO uploader flags differ from Arduino image list")
extras[-1] = (hex(table[1].offset), extras[-1][1])
env.Replace(FLASH_EXTRA_IMAGES=extras,
            UPLOADERFLAGS=flags[:-6] + [part for image in extras for part in image])
if int(env.subst("$ESP32_APP_OFFSET"), 0) != table[2].offset:
    raise RuntimeError("PlatformIO application offset differs from Lite app0")
if "upload" in COMMAND_LINE_TARGETS and env["UPLOADCMD"] != (
        '"$PYTHONEXE" "$UPLOADER" $UPLOADERFLAGS $ESP32_APP_OFFSET $SOURCE'):
    raise RuntimeError("Unexpected Lite upload command")


def validate(source, target, env):
    flags = [str(flag) for flag in env.subst_list("$UPLOADERFLAGS")[0]]
    for key, value in {"--chip": "esp32", "--flash_size": "4MB",
                       "--flash_mode": "dio", "--flash_freq": "40m"}.items():
        if flags.count(key) != 1 or flags[flags.index(key) + 1] != value:
            raise RuntimeError(f"Unexpected Lite uploader option {key}")
    if flags[-6:] != [part for image in extras for part in image]:
        raise RuntimeError("Lite uploader extra images changed")
    app = build / "firmware.bin"
    images = [(flags[i], flags[i + 1]) for i in range(len(flags) - 6, len(flags), 2)]
    images.append((env.subst("$ESP32_APP_OFFSET"), str(app)))
    receipt = inspect_lite(csv, framework, esptool, images)
    info = json.loads((build / "lite_identity.json").read_text(encoding="utf-8"))
    digest = build_source_digest(root)
    if identity(root, "esp32lite_unit", digest) != info:
        raise RuntimeError("Lite build inputs changed during compilation; rebuild before upload")
    application = app.read_bytes()
    if info["build_id"].encode() not in application:
        raise RuntimeError("Missing linked Lite build identity")
    manifest = verify(root)
    validate_linked_assets(root, application, manifest, digest, info["environment"], receipt["layout"])
    receipt["assets_sha256"] = manifest["bundle_sha256"]
    receipt["provenance"] = info
    write_json(build / "lite_layout.json", receipt)
    print("Lite verified: classic ESP32 / 4MB DIO 40MHz, SDK partitions and actual uploader offsets")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", validate)
env.AddPreAction("upload", validate)
env.AddCustomTarget("lite_check", "$BUILD_DIR/${PROGNAME}.bin", validate,
                    title="Validate Lite images", description="Verify upload inputs without a device")
