"""PlatformIO PRE script for stable source names in runtime strings and DWARF."""
from hashlib import sha256
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR")).resolve()
core = Path(env.PioPlatform().config.get("platformio", "core_dir")).resolve()
build = Path(env.subst("$PROJECT_BUILD_DIR")).resolve()
dependencies = Path(env.subst("$PROJECT_LIBDEPS_DIR")).resolve()
# GCC applies its most recently specified matching mapping. Put the narrower
# roots last so a build under a home directory still gets its own label.
roots = [
    (Path.home(), "/build/host"),
    (core, "/build/sdk"),
    (project, "/build/project"),
    (build, "/build/generated"),
    (dependencies, "/build/dependencies"),
]

file_flags = []
assembler_flags = []
for directory, label in roots:
    for spelling in dict.fromkeys([directory.as_posix(), str(directory)]):
        file_flags.append(f"-ffile-prefix-map={spelling}={label}")
        assembler_flags.append(f"-Wa,--debug-prefix-map,{spelling}={label}")

# A response file keeps each mapping intact even when the project path contains
# whitespace. The argument filename is derived from the contents for SCons.
response_root = project / ".pio" / "path-map"
response_root.mkdir(parents=True, exist_ok=True)

def response(options):
    data = ("".join('"' + opt.replace("\\", "\\\\").replace('"', '\\"') + '"\n' for opt in options)).encode()
    path = response_root / (sha256(data).hexdigest() + ".rsp")
    if not path.exists():
        path.write_bytes(data)
    elif path.read_bytes() != data:
        raise ValueError("Invalid path-map response file")
    return "@" + path.relative_to(project).as_posix()

env.Append(CCFLAGS=[response(file_flags + assembler_flags)],
           ASFLAGS=[response(assembler_flags)])
