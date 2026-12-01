from pathlib import Path
import sys
from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(env.subst("$PROJECT_DIR")) / "scripts"))
from esp_dmx_tx_patch import apply

profile = env.subst("$PIOENV")
apply(Path(env.subst("$PROJECT_LIBDEPS_DIR")) / profile / "esp_dmx/src",
      lite=profile == "esp32lite_unit")
