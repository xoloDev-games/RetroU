"""Summarize TV flip intervals and observed audio underruns in a Wii U profile."""

import argparse
import math
from pathlib import Path
import re
from statistics import median
from struct import Struct


PACE_ENTRY = Struct(">QQIIII")
WAIT_LABELS = {
    (ord("C"), 2): "CPU esperando tarea de vídeo con plazo",
    (ord("C"), 3): "CPU esperando tarea de vídeo sin plazo",
    (ord("W"), 1): "GX2 esperando espacio para presentar",
    (ord("W"), 2): "GX2 esperando el fin de un fotograma anterior",
}


def analyze(log, first_vi, last_vi, marked=False, scene="logos", waits=False):
    records = log.read_text(encoding="utf-8", errors="replace")
    capture = re.findall(
        r"^MULTICORE-PACE file=((?:multicore-core[02]|retrordp(?:-dual|-tv|-waitcap)?)-pace\.bin) written=1 "
        r"ticks_per_second=(\d+) audio_samples=(\d+)$", records, re.MULTILINE
    )
    workload = re.findall(r"^MULTICORE workload=boot_no_input limit_vi=(1800|2400)$", records, re.MULTILINE)
    if len(capture) != 1 or len(workload) != 1:
        raise ValueError(f"{log}: no contiene un registro automático completo")
    name, ticks, samples = capture[0]
    ticks = int(ticks)
    audio = [
        tuple(map(int, row)) for row in re.findall(
            r"^MULTICORE-AUDIO vi=(\d+) tick=(\d+) underrun_delta=(\d+)$", records, re.MULTILINE
        )
    ]
    if ticks <= 0 or len(audio) != int(samples):
        raise ValueError(f"{log}: reloj o muestras de audio incompletos")

    sync_ticks = [stamp for _, stamp, _ in audio]
    marker_range = None
    if marked:
        markers = [
            tuple(map(int, row)) for row in re.findall(
                r"^MULTICORE-MARK index=(\d+) vi=(\d+) tick=(\d+)$", records, re.MULTILINE
            )
        ]
        start_index = 2 if scene == "mira" else 0
        pair = markers[start_index:start_index + 2]
        if (len(pair) != 2 or [row[0] for row in pair] != [start_index + 1, start_index + 2]
                or not 1 <= pair[0][1] < pair[1][1] <= int(workload[0])
                or pair[0][2] >= pair[1][2]):
            raise ValueError(f"{log}: se requieren dos marcas válidas para {scene}")
        marker_range = pair[0][2], pair[1][2]
        sync_ticks.extend(marker_range)

    def selected(vi, stamp):
        if marker_range:
            return vi != 0 and marker_range[0] <= stamp <= marker_range[1]
        return first_vi <= vi <= last_vi

    audio = [(stamp, delta) for vi, stamp, delta in audio if selected(vi, stamp)]

    data = log.with_name(name).read_bytes()
    if not data or len(data) % PACE_ENTRY.size:
        raise ValueError(f"{name}: registro de presentación incompleto")
    video_marks = [(sequence, stamp) for stamp, _, kind, sequence, _, _ in PACE_ENTRY.iter_unpack(data)
                   if kind == ord("M")]
    video_vis = [vi for vi, _ in video_marks]
    if len(video_vis) != int(workload[0]) or any(
            ((after - before) & 0xFFFFFFFF) != 1 for before, after in zip(video_vis, video_vis[1:])):
        raise ValueError(f"{name}: numeración de VI de vídeo incompleta")
    if sync_ticks and not any(video_marks[0][1] <= stamp <= video_marks[-1][1] for stamp in sync_ticks):
        raise ValueError(f"{name}: los tiempos del log y del binario corresponden a ejecuciones distintas")
    video_vi_base = (video_vis[0] - 1) & 0xFFFFFFFF

    def local_video_vi(vi):
        return (vi - video_vi_base) & 0xFFFFFFFF if vi else 0

    previous = None
    intervals = []
    missing = 0
    fresh = set()
    shown = set()
    wait_events = {}
    if waits and "RETRO-RDP wait_profile=1" not in records:
        raise ValueError(f"{log}: no contiene la instrumentación de esperas")
    for stamp, _, kind, sequence, vi, flag in PACE_ENTRY.iter_unpack(data):
        if kind == ord("P") and flag:
            shown_vi = local_video_vi(sequence)
            if selected(shown_vi, stamp):
                fresh.add(shown_vi)
        if kind == ord("R"):
            previous = None
        if kind != ord("F"):
            continue
        vi = local_video_vi(vi)
        if not selected(vi, stamp):
            previous = None
            continue
        shown.add(vi)
        if previous:
            last_stamp, last_sequence = previous
            if ((sequence - last_sequence) & 0xFFFFFFFF) != 1 or stamp <= last_stamp:
                missing += 1
            else:
                intervals.append((last_stamp, stamp, (stamp - last_stamp) * 1000 / ticks))
        previous = stamp, sequence
    if not intervals:
        raise ValueError(f"{name}: no hay intervalos consecutivos de TV en los VI seleccionados")

    values = sorted(interval for _, _, interval in intervals)
    gaps = [(start, end) for start, end, interval in intervals if interval > 25]
    if waits:
        for end, start, kind, vi, reason, _ in PACE_ENTRY.iter_unpack(data):
            label = WAIT_LABELS.get((kind, reason))
            if kind == ord("W"):
                vi = local_video_vi(vi)
            if label and end > start and selected(vi, end):
                wait_events.setdefault(label, []).append((start, end))
    wait_summary = {
        label: (len(events), sum(end - start for start, end in events) * 1000 / ticks,
                max(end - start for start, end in events) * 1000 / ticks,
                sum(any(begin < gap_end and finish > gap_start for begin, finish in events)
                    for gap_start, gap_end in gaps))
        for label, events in wait_events.items()
    }
    near = ticks * 20 // 1000
    audio_near_gaps = sum(delta for stamp, delta in audio if any(
        start - near <= stamp <= end + near for start, end in gaps
    ))
    duration = (marker_range[1] - marker_range[0]) / ticks if marker_range else None
    return name, len(values), median(values), values[math.ceil(len(values) * 0.95) - 1], values[-1], \
        len(gaps), sum(delta for _, delta in audio), audio_near_gaps, missing, len(fresh), len(fresh & shown), duration, wait_summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    parser.add_argument("--first-vi", type=int, default=1)
    parser.add_argument("--last-vi", type=int, default=1800)
    parser.add_argument("--marked", action="store_true", help="Medir entre las dos pulsaciones registradas")
    parser.add_argument("--scene", choices=("logos", "mira"), help="Seleccionar el tramo marcado")
    parser.add_argument("--waits", action="store_true", help="Resumir esperas y solapamientos con pausas de TV")
    args = parser.parse_args()
    try:
        if not 1 <= args.first_vi <= args.last_vi <= 2400:
            raise ValueError("El intervalo de VI debe estar entre 1 y 2400")
        if len(args.logs) > 2:
            raise ValueError("Indica uno o dos logs")
        rows = [analyze(path, args.first_vi, args.last_vi, args.marked or bool(args.scene), args.scene or "logos", args.waits)
                for path in args.logs]
        if len({log.resolve() for log in args.logs}) != len(rows):
            raise ValueError("Se requieren dos archivos de captura distintos")
    except (OSError, ValueError) as error:
        parser.exit(2, f"{error}\n")
    for path, row in zip(args.logs, rows):
        name, count, med, p95, maximum, gaps, underruns, coincident, missing, fresh, fresh_shown, duration, waits = row
        if len(rows) > 1:
            name = str(path)
        if duration is not None:
            print(f"{name}: tramo marcado de {duration:.2f} s")
        print(f"{name}: {count} intervalos TV; mediana {med:.2f} ms, p95 {p95:.2f} ms, máximo {maximum:.2f} ms")
        print(f"  >25 ms: {gaps}; underruns: {underruns}, cerca de un intervalo largo: {coincident}; saltos de captura: {missing}")
        print(f"  VI con imagen nueva preparada: {fresh}; también identificados en TV: {fresh_shown}")
        for label, (occurrences, total, longest, overlap) in waits.items():
            print(f"  {label}: {occurrences}, {total:.2f} ms acumulados, máximo {longest:.2f} ms, "
                  f"solapada con {overlap} intervalos TV largos")


if __name__ == "__main__":
    main()
