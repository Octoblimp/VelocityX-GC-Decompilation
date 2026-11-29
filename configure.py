#!/usr/bin/env python3

###
# Generates build files for the project.
# This file also includes the project configuration,
# such as compiler flags and the object matching status.
#
# Usage:
#   python3 configure.py
#   ninja
#
# Append --help to see available options.
###

import argparse
import sys
from pathlib import Path
from typing import Any, Dict, List

from tools.project import (
    Object,
    ProgressCategory,
    ProjectConfig,
    calculate_progress,
    generate_build,
    is_windows,
)

# Game versions
DEFAULT_VERSION = 0
VERSIONS = [
    "HOTWHE",  # 0
]

parser = argparse.ArgumentParser()
parser.add_argument(
    "mode",
    choices=["configure", "progress"],
    default="configure",
    help="script mode (default: configure)",
    nargs="?",
)
parser.add_argument(
    "-v",
    "--version",
    choices=VERSIONS,
    type=str.upper,
    default=VERSIONS[DEFAULT_VERSION],
    help="version to build",
)
parser.add_argument(
    "--build-dir",
    metavar="DIR",
    type=Path,
    default=Path("build"),
    help="base build directory (default: build)",
)
parser.add_argument(
    "--binutils",
    metavar="BINARY",
    type=Path,
    help="path to binutils (optional)",
)
parser.add_argument(
    "--compilers",
    metavar="DIR",
    type=Path,
    help="path to compilers (optional)",
)
parser.add_argument(
    "--map",
    action="store_true",
    help="generate map file(s)",
)
parser.add_argument(
    "--debug",
    action="store_true",
    help="build with debug info (non-matching)",
)
if not is_windows():
    parser.add_argument(
        "--wrapper",
        metavar="BINARY",
        type=Path,
        help="path to wibo or wine (optional)",
    )
parser.add_argument(
    "--dtk",
    metavar="BINARY | DIR",
    type=Path,
    help="path to decomp-toolkit binary or source (optional)",
)
parser.add_argument(
    "--objdiff",
    metavar="BINARY | DIR",
    type=Path,
    help="path to objdiff-cli binary or source (optional)",
)
parser.add_argument(
    "--sjiswrap",
    metavar="EXE",
    type=Path,
    help="path to sjiswrap.exe (optional)",
)
parser.add_argument(
    "--ninja",
    metavar="BINARY",
    type=Path,
    help="path to ninja binary (optional)",
)
parser.add_argument(
    "--verbose",
    action="store_true",
    help="print verbose output",
)
parser.add_argument(
    "--non-matching",
    dest="non_matching",
    action="store_true",
    help="builds equivalent (but non-matching) or modded objects",
)
parser.add_argument(
    "--warn",
    dest="warn",
    type=str,
    choices=["all", "off", "error"],
    help="how to handle warnings",
)
parser.add_argument(
    "--no-progress",
    dest="progress",
    action="store_false",
    help="disable progress calculation",
)
args = parser.parse_args()

config = ProjectConfig()
config.version = str(args.version)
version_num = VERSIONS.index(config.version)

# Apply arguments
config.build_dir = args.build_dir
config.dtk_path = args.dtk
config.objdiff_path = args.objdiff
config.binutils_path = args.binutils
config.compilers_path = args.compilers
config.generate_map = args.map
config.non_matching = args.non_matching
config.sjiswrap_path = args.sjiswrap
config.ninja_path = args.ninja
config.progress = args.progress
if not is_windows():
    config.wrapper = args.wrapper
# Don't build asm unless we're --non-matching
if not config.non_matching:
    config.asm_dir = None

# Tool versions
config.binutils_tag = "2.42-2"
config.compilers_tag = "20251118"
config.dtk_tag = "v1.8.3"
config.objdiff_tag = "v3.6.1"
config.sjiswrap_tag = "v1.2.2"
config.wibo_tag = "1.0.3"

# Project
config.config_path = Path("config") / config.version / "config.yml"
config.check_sha_path = Path("config") / config.version / "build.sha1"
config.asflags = [
    "-mgekko",
    "--strip-local-absolute",
    "-I include",
    f"-I build/{config.version}/include",
    f"--defsym BUILD_VERSION={version_num}",
]
config.ldflags = [
    "-fp hardware",
    "-nodefaults",
]
if args.debug:
    config.ldflags.append("-g")  # Or -gdwarf-2 for Wii linkers
if args.map:
    config.ldflags.append("-mapunused")
    # config.ldflags.append("-listclosure") # For Wii linkers

# Use for any additional files that should cause a re-configure when modified
config.reconfig_deps = []

# Optional numeric ID for decomp.me preset
# Can be overridden in libraries or objects
config.scratch_preset_id = None

# Base flags, common to most GC/Wii games.
# Generally leave untouched, with overrides added below.
cflags_base = [
    "-nodefaults",
    "-proc gekko",
    "-align powerpc",
    "-enum int",
    "-fp hardware",
    "-Cpp_exceptions off",
    "-O4,p",
    "-inline auto",
    '-pragma "cats off"',
    '-pragma "warn_notinlined off"',
    "-maxerrors 1",
    "-nosyspath",
    "-RTTI off",
    "-fp_contract on",
    "-str reuse",
    "-multibyte",  # For Wii compilers, replace with `-enc SJIS`
    "-i include",
    f"-i build/{config.version}/include",
    f"-DBUILD_VERSION={version_num}",
    f"-DVERSION_{config.version}",
]

# Debug flags
if args.debug:
    # Or -sym dwarf-2 for Wii compilers
    cflags_base.extend(["-sym on", "-DDEBUG=1"])
else:
    cflags_base.append("-DNDEBUG=1")

# Warning flags
if args.warn == "all":
    cflags_base.append("-W all")
elif args.warn == "off":
    cflags_base.append("-W off")
elif args.warn == "error":
    cflags_base.append("-W error")

# Metrowerks library flags
cflags_runtime = [
    *cflags_base,
    "-use_lmw_stmw on",
    "-str reuse,pool,readonly",
    "-gccinc",
    "-common off",
    "-inline auto",
]

# MetroTRK was built without small data sections
cflags_trk = ["-sdata 0", "-sdata2 0", "-str reuse,readonly"]

# REL flags
cflags_rel = [
    *cflags_base,
    "-sdata 0",
    "-sdata2 0",
]

config.linker_version = "GC/1.3.2"
config.shift_jis = False


# Helper function for Dolphin libraries
def DolphinLib(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/1.2.5n",
        "cflags": cflags_base,
        "progress_category": "sdk",
        "objects": objects,
    }


# Helper function for REL script objects
def Rel(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/1.3.2",
        "cflags": cflags_rel,
        "progress_category": "game",
        "objects": objects,
    }


Matching = True                   # Object matches and should be linked
NonMatching = False               # Object does not match and should not be linked
Equivalent = config.non_matching  # Object should be linked when configured with --non-matching


# Object is only matching for specific versions
def MatchingFor(*versions):
    return config.version in versions


config.warn_missing_config = True
config.warn_missing_source = False
config.libs = [
    {
        "lib": "game",
        "mw_version": config.linker_version,
        "cflags": cflags_base,
        "progress_category": "game",
        "objects": [
            Object(Matching, "Action.c"),
            Object(Matching, "AI.c"),
            Object(NonMatching, "AI_CarA.c"),
            Object(NonMatching, "AnimHandler.c"),
            Object(Matching, "AttachThing.c"),
            Object(Matching, "AudioManager.c"),
            Object(Matching, "BSPN0.c"),
            Object(NonMatching, "CameraManager.c"),
            Object(NonMatching, "CarA.c"),
            Object(NonMatching, "CarA_Stunts.c"),
            Object(NonMatching, "CarA_Suspension.c"),
            Object(Matching, "CollisionPoly.c"),
            Object(NonMatching, "CollisionTerrain.c"),
            Object(Matching, "CollisionThing.c"),
            Object(Matching, "CollisionTriangle.c"),
            Object(Matching, "Control.c"),
            Object(Matching, "CoronaHolder.c"),
            Object(NonMatching, "Creature.c"),
            Object(NonMatching, "DataGamePackLoad.c"),
            Object(Matching, "debris.c"),
            Object(Matching, "Destructible.c"),
            Object(Matching, "Emitter.c"),
            Object(NonMatching, "EventSequence.c"),
            Object(Matching, "ExtractKeys.c"),
            Object(Matching, "FileStreaming.c"),
            Object(Matching, "ForceFeedback.c"),
            Object(NonMatching, "GameSettings.c"),
            Object(Matching, "GeometryHandler.c"),
            Object(Matching, "GridManager.c"),
            Object(NonMatching, "InterfaceManager.c"),
            Object(Matching, "ItemThing.c", mw_version="GC/2.7"),
            Object(Matching, "LensFlare.c", mw_version="GC/2.7"),
            Object(Matching, "LightHolder.c", mw_version="GC/2.7"),
            Object(Matching, "LineManager.c", mw_version="GC/2.7"),
            Object(Matching, "LogHandler.c", mw_version="GC/2.7"),
            Object(Matching, "Looker.c", mw_version="GC/2.7"),
            Object(Matching, "Main.c", mw_version="GC/2.7"),
            Object(Matching, "MatrixCache.c", mw_version="GC/2.7"),
            Object(Matching, "NavHolder.c", mw_version="GC/2.7"),
            Object(NonMatching, "ParticleManager.c", mw_version="GC/2.7"),
            Object(Matching, "PhysicalObject.c", mw_version="GC/2.7"),
            Object(Matching, "Playback.c", mw_version="GC/2.7"),
            Object(NonMatching, "Player.c", mw_version="GC/2.7"),
            Object(Matching, "ProcessManager.c", mw_version="GC/2.7"),
            Object(Matching, "Projectile.c", mw_version="GC/2.7"),
            Object(Matching, "ShaderHolder.c", mw_version="GC/2.7"),
            Object(Matching, "ShowStats.c", mw_version="GC/2.7"),
            Object(Matching, "SmartProjectiles.c", mw_version="GC/2.7"),
            Object(Matching, "SoundSequence.c", mw_version="GC/2.7"),
            Object(Matching, "State_GamePlay.c", mw_version="GC/2.7"),
            Object(Matching, "State_Movie.c", mw_version="GC/2.7"),
            Object(Matching, "State_RenderTest.c", mw_version="GC/2.7"),
            Object(Matching, "State_Shutdown.c", mw_version="GC/2.7"),
            Object(Matching, "State_TitleScreen.c", mw_version="GC/1.3.2r"),
            Object(Matching, "StateManager.c", mw_version="GC/1.3.2r"),
            Object(Matching, "Thing.c", mw_version="GC/1.3.2r"),
            Object(NonMatching, "ThingManager.c", mw_version="GC/1.3.2r"),
            Object(NonMatching, "Trail.c", mw_version="GC/1.3.2r"),
            Object(Matching, "Trigger.c", mw_version="GC/1.3.2r"),
            Object(Matching, "VertexColorSeqManager.c", mw_version="GC/1.3.2r"),
            Object(Matching, "VolumeManager.c", mw_version="GC/1.3.2r"),
            Object(Matching, "WildCard.c", mw_version="GC/1.3.2r"),
            Object(NonMatching, "World.c", mw_version="GC/1.3.2r"),
            Object(Matching, "PlayerManager.c"),
            Object(Matching, "AI_Creature.c"),
            Object(Matching, "ViewManager.c"),
            Object(Matching, "Tracer.c"),
            Object(Matching, "LightManager.c"),
            Object(Matching, "State_GameManager.c"),
            Object(NonMatching, "State_ProgressionManager.c"),
            Object(Matching, "CarA_AR.c"),
            Object(Matching, "CarA_HW.c"),
            Object(Matching, "GameRules.c"),
            Object(Matching, "GameSpecificInterfaces.c"),
            Object(Matching, "FlashHolder.c"),
            Object(Matching, "BulletHoles.c"),
            Object(Matching, "Motion.c"),
            Object(Matching, "dolphin/base/PPCArch.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OS.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSAlarm.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSAlloc.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSArena.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSAudioSystem.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSCache.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSContext.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSError.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSFont.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSInterrupt.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSLink.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSMessage.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSMemory.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/OSMutex.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSReboot.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSReset.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSResetSW.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSRtc.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSSync.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSThread.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/OSTime.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/time.dolphin.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/os/__start.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/os/__ppc_eabi_init.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/db/db.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/mtx/mtx.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/mtx/mtx44.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/mtx/vec.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/dvd/dvdlow.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/dvd/dvdfs.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/dvd/dvd.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/dvd/dvdqueue.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/dvd/dvderror.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/dvd/fstload.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/vi/vi.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/pad/Padclamp.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/pad/Pad.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ai/ai.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ar/ar.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/ar/arq.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/ax/AX.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ax/AXAlloc.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ax/AXAux.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ax/AXCL.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ax/AXOut.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ax/AXSPB.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/ax/AXVPB.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/ax/AXProf.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/ax/AXComp.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/ax/DSPCode.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/axfx/delay.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/axfx/axfx.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/dsp/dsp.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/dsp/dsp_debug.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/dsp/dsp_task.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDBios.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDUnlock.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/card/CARDRdwr.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDBlock.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDDir.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDCheck.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDMount.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDFormat.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDOpen.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/card/CARDCreate.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/card/CARDRead.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/card/CARDWrite.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/card/CARDDelete.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/card/CARDStat.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/card/CARDNet.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXInit.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gx/GXFifo.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXAttr.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXMisc.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXGeometry.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXFrameBuf.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXLight.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXTexture.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXBump.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXTev.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXPixel.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXDraw.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gx/GXStubs.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gx/GXDisplayList.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXTransform.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gx/GXPerf.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/si/SIBios.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/si/SISamplingRate.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/si/SISteering.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/si/SISteeringXfer.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/si/SISteeringAuto.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/exi/EXIBios.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/exi/EXIUart.c", mw_version="GC/1.2.5n"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mainloop.c", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/nubevent.c", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/nubinit.c", extra_cflags=[*cflags_trk, "-inline deferred"]),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/msg.c", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/msgbuf.c", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/serpoll.c", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/usr_put.c", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/dispatch.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/msghndlr.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/support.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mutex_TRK.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/notify.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/flush_cache.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/mem_TRK.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/__exception.s", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/targimpl.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/targsupp.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/dolphin_trk.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/mpc_7xx_603e.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/main_TRK.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(NonMatching, "TRK_MINNOW_DOLPHIN/dolphin_trk_glue.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/targcont.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/target_options.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mslsupp.c", mw_version="GC/1.3", extra_cflags=cflags_trk),
            Object(Matching, "Runtime/__mem.c"),
            Object(Matching, "Runtime/__va_arg.c", mw_version="GC/1.3"),
            Object(Matching, "Runtime/global_destructor_chain.c"),
            Object(NonMatching, "Runtime/New.c"),
            Object(Matching, "Runtime/NewMore.c"),
            Object(NonMatching, "Runtime/NMWException.c"),
            Object(NonMatching, "Runtime/runtime.c"),
            Object(Matching, "Runtime/__init_cpp_exceptions.c"),
            Object(NonMatching, "Runtime/Gecko_ExceptionPPC.c"),
            Object(Matching, "Runtime/GCN_mem_alloc.c"),
            Object(Matching, "MSL_C/abort_exit.c"),
            Object(NonMatching, "MSL_C/alloc.c"),
            Object(Matching, "MSL_C/ansi_files.c"),
            Object(NonMatching, "MSL_C/ansi_fp.c"),
            Object(Matching, "MSL_C/buffer_io.c"),
            Object(Matching, "MSL_C/ctype.c"),
            Object(NonMatching, "MSL_C/direct_io.c"),
            Object(Matching, "MSL_C/errno.c"),
            Object(Matching, "MSL_C/file_io.c"),
            Object(Matching, "MSL_C/FILE_POS.c"),
            Object(Matching, "MSL_C/mbstring.c"),
            Object(Matching, "MSL_C/mem.c"),
            Object(NonMatching, "MSL_C/mem_funcs.c"),
            Object(Matching, "MSL_C/misc_io.c"),
            Object(NonMatching, "MSL_C/printf.c"),
            Object(Matching, "MSL_C/rand.c"),
            Object(Matching, "MSL_C/signal.c"),
            Object(Matching, "MSL_C/string.c"),
            Object(Matching, "MSL_C/time.c"),
            Object(Matching, "MSL_C/uart_console_io.c"),
            Object(Matching, "MSL_C/float.c"),
            Object(Matching, "MSL_C/wchar_io.c"),
            Object(NonMatching, "MSL_C/e_acos.c"),
            Object(Matching, "MSL_C/e_atan2.c"),
            Object(NonMatching, "MSL_C/e_pow.c"),
            Object(NonMatching, "MSL_C/e_rem_pio2.c"),
            Object(Matching, "MSL_C/k_cos.c"),
            Object(NonMatching, "MSL_C/k_rem_pio2.c"),
            Object(Matching, "MSL_C/k_sin.c"),
            Object(NonMatching, "MSL_C/k_tan.c"),
            Object(Matching, "MSL_C/s_atan.c"),
            Object(Matching, "MSL_C/s_copysign.c"),
            Object(Matching, "MSL_C/s_cos.c"),
            Object(NonMatching, "MSL_C/s_floor.c"),
            Object(Matching, "MSL_C/s_frexp.c"),
            Object(Matching, "MSL_C/s_ldexp.c"),
            Object(Matching, "MSL_C/s_modf.c"),
            Object(Matching, "MSL_C/s_sin.c"),
            Object(Matching, "MSL_C/s_tan.c"),
            Object(Matching, "MSL_C/w_acos.c"),
            Object(Matching, "MSL_C/w_atan2.c"),
            Object(Matching, "MSL_C/w_pow.c"),
            Object(Matching, "MSL_C/math_ppc.c"),
            Object(Matching, "amcstubs/AmcExi2Stubs.c"),
            Object(Matching, "odenotstub/odenotstub.c"),
            Object(NonMatching, "OdemuExi2/DebuggerDriver.c", mw_version="GC/1.2.5n"),
            Object(Matching, "bgmath_NGC.c", mw_version="GC/2.7"),
            Object(Matching, "Debug_NGC.c", mw_version="GC/2.7"),
            Object(Matching, "Main_NGC.c", mw_version="GC/2.7"),
            Object(Matching, "MemoryManager.c", mw_version="GC/2.7"),
            Object(Matching, "Plane.c", mw_version="GC/2.7"),
            Object(Matching, "Random.c", mw_version="GC/2.7"),
            Object(Matching, "TimeHandler.c", mw_version="GC/2.7"),
            Object(Matching, "TimeHandler_NGC.c", mw_version="GC/2.7"),
            Object(Matching, "Anim.c", mw_version="GC/2.7"),
            Object(Matching, "FontManager.c"),
            Object(Matching, "Gfx_Anim.c"),
            Object(NonMatching, "Gfx_DisplayList.c"),
            Object(Matching, "Gfx_GeometryHandler.c"),
            Object(Matching, "Gfx_Main.c"),
            Object(NonMatching, "Gfx_TextureHandler.c"),
            Object(Matching, "MovieManager.c"),
            Object(NonMatching, "Render_Texture_.c"),
            Object(NonMatching, "Render_.c", mw_version="GC/2.7"),
            Object(NonMatching, "Render_Geometry_.c", mw_version="GC/2.7"),
            Object(Matching, "Render_Lines_.c", mw_version="GC/2.7"),
            Object(Matching, "Render_Matrix_.c", mw_version="GC/2.7"),
            Object(NonMatching, "Render_QuadTri_.c", mw_version="GC/2.7"),
            Object(Matching, "THPVideoDecode.c", mw_version="GC/2.7"),
            Object(Matching, "THPDraw.c", mw_version="GC/2.7"),
            Object(Matching, "THPPlay.c", mw_version="GC/2.7"),
            Object(NonMatching, "THPPlayer.c", mw_version="GC/2.7"),
            Object(Matching, "THPRead.c", mw_version="GC/2.7"),
            Object(Matching, "THPAudioDecode.c", mw_version="GC/2.7"),
            Object(NonMatching, "thp/THPDec.c", mw_version="GC/2.7"),
            Object(NonMatching, "thp/THPAudio.c", mw_version="GC/2.7"),
            Object(Matching, "Voice_.c", mw_version="GC/2.7"),
            Object(Matching, "IT_.c", mw_version="GC/2.7"),
            Object(Matching, "MIDI_.c", mw_version="GC/2.7"),
            Object(Matching, "Music_.c", mw_version="GC/2.7"),
            Object(Matching, "RIFF_.c", mw_version="GC/2.7"),
            Object(Matching, "Audio_.c", mw_version="GC/2.7"),
            Object(Matching, "Voice.c", mw_version="GC/2.7"),
            Object(NonMatching, "IT.c", mw_version="GC/2.0"),
            Object(Matching, "MIDI.c", mw_version="GC/2.0"),
            Object(Matching, "Music.c", mw_version="GC/2.0"),
            Object(Matching, "Audio.c", mw_version="GC/2.0"),
            Object(NonMatching, "allsrc.c", mw_version="GC/2.0"),
            Object(Matching, "dolphin/gba/GBA.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gba/GBAGetProcessStatus.c", mw_version="GC/1.2.5n"),
            Object(NonMatching, "dolphin/gba/GBAJoyBoot.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gba/GBARead.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gba/GBAWrite.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gba/GBAXfer.c", mw_version="GC/1.2.5n"),
            Object(Matching, "dolphin/gba/GBAKey.c", mw_version="GC/1.2.5n"),
            Object(Matching, "DataChunk.c", mw_version="GC/2.0p1"),
            Object(Matching, "FileManager.c", mw_version="GC/2.0p1"),
            Object(Matching, "FileManager_NGC.c", mw_version="GC/2.0p1"),
            Object(Matching, "Input.c", mw_version="GC/2.0p1"),
            Object(Matching, "Input_NGC.c", mw_version="GC/2.0p1"),
            Object(Matching, "gba.c", mw_version="GC/2.0p1"),
            Object(Matching, "lg/Constant.c", mw_version="GC/2.0p1"),
            Object(Matching, "lg/Force.c", mw_version="GC/2.0p1"),
            Object(Matching, "lg/LGWheels.c", mw_version="GC/2.0p1"),
            Object(Matching, "lg/Periodic.c", mw_version="GC/2.0p1"),
            Object(Matching, "lg/Ramp.c", mw_version="GC/2.0p1"),
            Object(Matching, "lg/Wheels.c", mw_version="GC/2.0p1"),
            Object(Matching, "lg/Condition.c", mw_version="GC/2.0p1"),
        ],
    },
]


# Optional callback to adjust link order. This can be used to add, remove, or reorder objects.
# This is called once per module, with the module ID and the current link order.
#
# For example, this adds "dummy.c" to the end of the DOL link order if configured with --non-matching.
# "dummy.c" *must* be configured as a Matching (or Equivalent) object in order to be linked.
def link_order_callback(module_id: int, objects: List[str]) -> List[str]:
    # Don't modify the link order for matching builds
    if not config.non_matching:
        return objects
    if module_id == 0:  # DOL
        return objects + ["dummy.c"]
    return objects


# Uncomment to enable the link order callback.
# config.link_order_callback = link_order_callback


# Optional extra categories for progress tracking
# Adjust as desired for your project
config.progress_categories = [
    ProgressCategory("game", "Game Code"),
    ProgressCategory("sdk", "SDK Code"),
]
config.progress_each_module = args.verbose
# Optional extra arguments to `objdiff-cli report generate`
config.progress_report_args = [
    # Marks relocations as mismatching if the target value is different
    # Default is "functionRelocDiffs=none", which is most lenient
    # "--config functionRelocDiffs=data_value",
]

if args.mode == "configure":
    # Write build.ninja and objdiff.json
    generate_build(config)
elif args.mode == "progress":
    # Print progress information
    calculate_progress(config)
else:
    sys.exit("Unknown mode: " + args.mode)
