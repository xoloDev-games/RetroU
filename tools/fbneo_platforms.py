"""Shared hardware classification for the exact FBNeo sources we compile."""
import re

# FBNeo also emulates home consoles/computers. Do not pull those into the arcade
# app, and do not confuse HARDWARE_PREFIX_CARTRIDGE with a console: MVS uses it.
CONSOLE_HARDWARE = re.compile(
    r"HARDWARE_(?:ASTROHOME|ATARI2600|CHANNELF|COLECO|FDS|GBA|MSX|NES|SNES(?:_\w+)?|"
    r"SPECTRUM|PCENGINE_\w+|SEGA_(?:32X|GAME_GEAR|MASTER_SYSTEM|MEGACD|MEGADRIVE|SG1000))\b"
)


def platform_for(hardware):
    if CONSOLE_HARDWARE.search(hardware):
        return None
    for token, name in (
        ("HARDWARE_CAPCOM_CPS1", "cps1"), ("HARDWARE_CAPCOM_CPSCHANGER", "cps1"),
        ("HARDWARE_CAPCOM_CPS2", "cps2"), ("HARDWARE_CAPCOM_CPS3", "cps3"),
        ("HARDWARE_SNK_NGPC", "pocketcolor"), ("HARDWARE_SNK_NGP", "pocket"),
        ("HARDWARE_SNK_NEOCD", "neocd"), ("HARDWARE_SNK_NEOGEO", "neogeo"),
        ("HARDWARE_SNK_MVS", "neogeo"), ("HARDWARE_SNK_DEDICATED_PCB", "neogeo"),
    ):
        if token in hardware:
            return name
    return "arcade" if "HARDWARE_" in hardware else None
