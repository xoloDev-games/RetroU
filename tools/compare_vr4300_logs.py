"""Compare the two RetroU64 boot-v7 diagnostic logs."""

import argparse
from pathlib import Path
import re


CHECKPOINTS = (
    ("DADDIU/DSLL32/SD, palabra alta", 0xFFFFFFFF),
    ("DADDIU/DSLL32/SD, palabra baja", 0x00000001),
    ("BEQ tomado y delay slot", 7),
    ("BNE no tomado y delay slot", 12),
    ("LB con extensión de signo", 0xFFFFFF81),
    ("LBU sin extensión de signo", 0x00000081),
    ("SYSCALL normal, EPC", 0xA400009C),
    ("SYSCALL normal, Cause.BD y ExcCode", 0x00000020),
    ("SYSCALL normal, Status.EXL", 2),
    ("SYSCALL en delay slot, EPC", 0xA40000A4),
    ("SYSCALL en delay slot, Cause.BD y ExcCode", 0x80000020),
    ("SYSCALL en delay slot, Status.EXL", 2),
    ("Status.EXL después de ERET", 0),
    ("TLB anidada, vector", 0x180),
    ("TLB anidada, EPC original", 0xA40000E8),
    ("TLB anidada, Cause.BD y ExcCode", 0x80000008),
    ("TLB anidada, Status.EXL", 2),
    ("TLB anidada, BadVAddr", 0x12345678),
    ("TLB anidada, Context", 0x00091A20),
    ("TLB anidada, EntryHi", 0x12344000),
    ("TLB inicial, vector", 0),
    ("TLB inicial, EPC", 0xA40000F8),
    ("TLB inicial, Cause.BD y ExcCode", 0x00000008),
    ("TLB inicial, Status.EXL", 2),
    ("TLB inicial, BadVAddr", 0x2345678C),
    ("TLB inicial, Context", 0x0011A2B0),
    ("TLB inicial, EntryHi", 0x23456000),
    ("Status.EXL después de las excepciones TLB", 0),
    ("Código original, primera llamada", 7),
    ("Código original, segunda llamada", 7),
    ("Código modificado, después de invalidar la caché", 42),
    ("DMA SP de ida y vuelta, primera palabra", 0x13579BDF),
    ("DMA SP de ida y vuelta, segunda palabra", 0x2468ACE0),
    ("SI_STATUS antes de la interrupción", 0),
    ("SI_STATUS con interrupción pendiente", 0x1000),
    ("MI_INTR con interrupción SI pendiente", 2),
    ("SI_STATUS después de reconocer la interrupción", 0),
    ("MI_INTR después de reconocer la interrupción SI", 0),
    ("DMA SI, última palabra transferida", 0),
    ("RSP VADD, elementos 0 y 1", 0x002A0003),
    ("RSP VADD, saturación positiva y negativa", 0x7FFF8000),
    ("RSP VADD, elementos 4 y 5", 0x000AFFFB),
    ("RSP VADD, elementos 6 y 7", 0),
)


def read_run(path):
    records = path.read_text(encoding="utf-8", errors="replace").splitlines()
    lines = [line for line in records if line.startswith("VR4300 ")]
    start = re.fullmatch(
        r"VR4300 begin suite=boot-v7 mode=(interpreter|dynarec) "
        r"rom=([0-9a-f]{8}:[0-9a-f]{8})", lines[0] if lines else ""
    )
    if not start:
        raise ValueError(f"{path}: se requiere un log del diagnóstico boot-v7")
    if len(lines) != len(CHECKPOINTS) + 2:
        raise ValueError(f"{path}: registro incompleto o con varias ejecuciones")
    if lines[-1] != "VR4300 end vi=1 signature=0000600d":
        raise ValueError(f"{path}: la prueba no completó el programa ({lines[-1]})")
    values = []
    for index, line in enumerate(lines[1:-1]):
        match = re.fullmatch(f"VR4300 checkpoint index={index} value=([0-9a-f]{{8}})", line)
        if not match:
            raise ValueError(f"{path}: punto de control {index} ausente o inválido")
        values.append(int(match[1], 16))
    measurements = [line for line in records if line.startswith("VR4300: JIT ")]
    metrics = re.fullmatch(
        r"VR4300: JIT compilaciones=(\d+) compile_us=(\d+) total_us=(\d+)",
        measurements[0] if len(measurements) == 1 else "",
    )
    if not metrics:
        raise ValueError(f"{path}: falta una medición JIT válida")
    blocks, compile_us, elapsed_us = map(int, metrics.groups())
    if (blocks > 0) != (start[1] == "dynarec") or compile_us > elapsed_us or (not blocks and compile_us):
        raise ValueError(f"{path}: medición JIT incompatible con el modo registrado")
    timing = [line for line in records if line.startswith("VR4300: SI ")]
    si_counts = re.fullmatch(
        r"VR4300: SI count_antes=(\d+) count_irq=(\d+)",
        timing[0] if len(timing) == 1 else "",
    )
    if not si_counts:
        raise ValueError(f"{path}: falta el conteo del DMA SI")
    before, irq = map(int, si_counts.groups())
    if not (0 <= before < irq < 5000 and irq - before >= 0x900):
        raise ValueError(f"{path}: conteo SI inesperado ({before} → {irq})")
    rsp = [line for line in records if line.startswith("VR4300: RSP ")]
    if rsp != ["VR4300: RSP instrucciones=5 fin=0 sp_status=43 mi_intr=01"]:
        raise ValueError(f"{path}: el RSP no completó BREAK con el estado y la IRQ esperados ({rsp})")
    return start[1], start[2], values, (blocks, compile_us, elapsed_us, irq - before)


def compare(first, second):
    modes = {run[0]: run[2] for run in (first, second)}
    if modes.keys() != {"interpreter", "dynarec"}:
        raise ValueError("Se requiere un log por modo")
    if first[1] != second[1]:
        raise ValueError("Los encabezados de las ROM son distintos. Usa la misma ROM")
    for (name, expected), interpreter, dynarec in zip(
        CHECKPOINTS, modes["interpreter"], modes["dynarec"]
    ):
        if interpreter != dynarec or interpreter != expected:
            problem = "Primera divergencia" if interpreter != dynarec else "Primer valor incorrecto en ambos"
            return (
                f"{problem} en {name}. Intérprete={interpreter:08x}, "
                f"dynarec={dynarec:08x}, esperado={expected:08x}"
            )
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs=2)
    args = parser.parse_args()
    try:
        runs = tuple(read_run(path) for path in args.logs)
        failure = compare(*runs)
    except (OSError, ValueError) as error:
        parser.exit(2, f"{error}\n")
    if failure:
        parser.exit(1, f"{failure}\n")
    print(f"OK. Ambos modos coinciden con los {len(CHECKPOINTS)} valores esperados.")
    for mode, _, _, (blocks, compile_us, elapsed_us, si_delay) in runs:
        print(f"{mode}: {elapsed_us} µs de ejecución")
        if blocks:
            print(f"  {blocks} compilaciones en {compile_us} µs ({compile_us / blocks:.2f} µs por compilación)")
        print(f"  IRQ SI observada tras {si_delay} incrementos de Count.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
