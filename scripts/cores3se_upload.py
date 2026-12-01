"""Use official esptool for CoreS3SE uploads and keep PlatformIO's build tools."""

import os
from pathlib import Path
import subprocess
import sys


VERSION = "4.7.0"
RELEASE = (
    "https://files.pythonhosted.org/packages/1b/8b/"
    "f0d1e75879dee053874a4f955ed1e9ad97275485f51cb4bc2cb4e9b24479/"
    "esptool-4.7.0.tar.gz"
    "#sha256=01454e69e1ef3601215db83ff2cb1fc79ece67d24b0e5d43d451b410447c4893"
)
PROFILES = ("cores3se_unit", "cores3se_base")
NATIVE_UPLOADER = '"$PYTHONEXE" "$UPLOADER" '


def configure_upload(env, targets):
    if "upload" not in targets or env.subst("$PIOENV") not in PROFILES:
        return
    if env.GetProjectOption("upload_command") or env.subst("$UPLOAD_PROTOCOL") not in ("", "esptool"):
        return
    command = env["UPLOADCMD"]
    if not command.startswith(NATIVE_UPLOADER):
        raise RuntimeError("Unexpected CoreS3SE upload command. Check the PlatformIO platform version.")
    launcher = (
        '"$PYTHONEXE" -B "$PROJECT_DIR/scripts/cores3se_upload.py" '
        '"$PROJECT_WORKSPACE_DIR" '
    )
    env.Replace(UPLOADCMD=launcher + command[len(NATIVE_UPLOADER):])


def has_pinned_esptool(python):
    if not python.is_file():
        return False
    result = subprocess.run(
        [str(python), "-I", "-B", "-m", "esptool", "version"],
        capture_output=True,
        text=True,
    )
    return result.returncode == 0 and result.stdout.splitlines()[-1:] == [VERSION]


def upload(workspace, arguments):
    from platformio.package.lockfile import LockFile

    tool = workspace / ("esptool-" + VERSION)
    python = tool / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    workspace.mkdir(parents=True, exist_ok=True)
    with LockFile(str(tool), timeout=300):
        if not has_pinned_esptool(python):
            print("Preparing project-local esptool " + VERSION, flush=True)
            try:
                subprocess.run([sys.executable, "-I", "-B", "-m", "venv", str(tool)], check=True)
                subprocess.run(
                    [str(python), "-I", "-B", "-m", "pip", "--isolated",
                     "install", "--index-url", "https://pypi.org/simple",
                     "--disable-pip-version-check", "--force-reinstall", RELEASE],
                    check=True,
                )
            except subprocess.CalledProcessError:
                sys.exit("Could not provision esptool. Check Python venv/ensurepip support and PyPI access.")
            if not has_pinned_esptool(python):
                sys.exit("The project-local esptool did not report version " + VERSION)
    return subprocess.call([str(python), "-I", "-B", "-m", "esptool", *arguments])


if "Import" in globals():
    from SCons.Script import COMMAND_LINE_TARGETS

    Import("env")
    configure_upload(env, COMMAND_LINE_TARGETS)
elif __name__ == "__main__":
    sys.exit(upload(Path(sys.argv[1]), sys.argv[2:]))
