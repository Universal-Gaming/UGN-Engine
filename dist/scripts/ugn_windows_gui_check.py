#!/usr/bin/env python3
"""Capture actual exported-game renderer output without third-party Python packages.

Public API: check_game(binary: Path, output: Path, expected_marker: str) -> dict.
The game writes its own viewport PNGs using the engine's native MovieWriter.
This is a rendering smoke check, not a hardware certification or input test.
"""

import argparse
import ctypes
import hashlib
import json
import math
import os
import re
import struct
import subprocess
import tempfile
import time
import zlib
from collections import Counter
from pathlib import Path
from typing import Any

PROCESS_TIMEOUT_SECONDS = 25
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")
DISPLAY_ERRORS = (
    "could not initialize angle",
    "can't initialize an egl display",
    "can't create an egl display",
    "could not create d3d11 device",
    "unable to create displaysystem",
    "all display drivers failed",
    "could not initialize native opengl",
    "adapters enumeration reported zero accessible devices",
)


def _png_stats(path):
    """Decode the noninterlaced 8-bit RGB/RGBA PNGs emitted by MovieWriter."""
    content = path.read_bytes()
    if len(content) > 64 * 1024 * 1024 or not content.startswith(PNG_SIGNATURE):
        raise ValueError("Invalid or oversized PNG")
    offset, header, compressed, finished = 8, None, bytearray(), False
    while offset + 12 <= len(content):
        size = struct.unpack_from(">I", content, offset)[0]
        kind = content[offset + 4 : offset + 8]
        end = offset + 8 + size
        if end + 4 > len(content):
            raise ValueError("Truncated PNG chunk")
        data = content[offset + 8 : end]
        crc = struct.unpack_from(">I", content, end)[0]
        if zlib.crc32(kind + data) & 0xFFFFFFFF != crc:
            raise ValueError("PNG CRC mismatch")
        if kind == b"IHDR":
            if header is not None or size != 13:
                raise ValueError("Invalid PNG header")
            header = struct.unpack(">IIBBBBB", data)
        elif kind == b"IDAT":
            compressed.extend(data)
        elif kind == b"IEND":
            finished = True
            break
        offset = end + 4
    if header is None or not compressed or not finished:
        raise ValueError("Incomplete PNG")
    width, height, depth, color_type, compression, filtering, interlace = header
    if not 0 < width * height <= 4_194_304:
        raise ValueError("Unexpected frame dimensions")
    if depth != 8 or color_type not in (2, 6) or compression or filtering or interlace:
        raise ValueError("Expected noninterlaced 8-bit RGB or RGBA frame")
    channels = 3 if color_type == 2 else 4
    stride = width * channels
    expected_size = height * (stride + 1)
    decoder = zlib.decompressobj()
    raw = decoder.decompress(bytes(compressed), expected_size + 1)
    if len(raw) != expected_size or not decoder.eof:
        raise ValueError("Invalid PNG pixel data length")
    previous = bytearray(stride)
    step = max(1, math.ceil(math.sqrt(width * height / 50_000)))
    colors, sample_count, visible_samples = Counter(), 0, 0
    minima, maxima = [255] * 3, [0] * 3
    for y in range(height):
        start = y * (stride + 1)
        mode = raw[start]
        row = bytearray(raw[start + 1 : start + 1 + stride])
        if mode not in range(5):
            raise ValueError("Unknown PNG row filter")
        if mode:
            for x in range(stride):
                left = row[x - channels] if x >= channels else 0
                above = previous[x]
                upper_left = previous[x - channels] if x >= channels else 0
                if mode == 1:
                    prediction = left
                elif mode == 2:
                    prediction = above
                elif mode == 3:
                    prediction = (left + above) // 2
                else:
                    p = left + above - upper_left
                    distances = (abs(p - left), abs(p - above), abs(p - upper_left))
                    prediction = (left, above, upper_left)[distances.index(min(distances))]
                row[x] = (row[x] + prediction) & 255
        if y % step == 0:
            for x in range(0, width, step):
                pixel = x * channels
                alpha = row[pixel + 3] if channels == 4 else 255
                # Transparent pixels cannot establish visible rendering evidence.
                color = tuple(row[pixel + c] * alpha // 255 for c in range(3))
                colors[color] += 1
                sample_count += 1
                visible_samples += alpha > 0
                for c in range(3):
                    minima[c] = min(minima[c], color[c])
                    maxima[c] = max(maxima[c], color[c])
        previous = row
    dominant_fraction = colors.most_common(1)[0][1] / sample_count
    channel_range = max(maxima[c] - minima[c] for c in range(3))
    nonuniform = (
        width >= 64
        and height >= 64
        and len(colors) >= 2
        and channel_range >= 16
        and dominant_fraction <= 0.999
        and visible_samples >= sample_count // 2
    )
    return {
        "file": str(path),
        "sha256": hashlib.sha256(content).hexdigest(),
        "width": width,
        "height": height,
        "color_type": color_type,
        "sample_count": sample_count,
        "visible_samples": visible_samples,
        "unique_sample_colors": len(colors),
        "channel_min": minima,
        "channel_max": maxima,
        "maximum_channel_range": channel_range,
        "dominant_color_fraction": round(dominant_fraction, 6),
        "sample_colors": [{"rgb": list(color), "count": count} for color, count in colors.most_common(12)],
        "nonuniform": nonuniform,
    }


def _run_windows(command, cwd, log_path):
    """Start suspended, assign a kill-on-close job, then allow the game to run.

    Assigning before ResumeThread prevents a console wrapper from escaping tree
    cleanup by creating its GUI child before it enters our job. Windows runners
    support nested jobs, including the engine console wrapper's own job.
    """
    import msvcrt
    from ctypes import wintypes as w

    class StartupInfo(ctypes.Structure):
        _fields_ = [
            ("cb", w.DWORD),
            ("lpReserved", w.LPWSTR),
            ("lpDesktop", w.LPWSTR),
            ("lpTitle", w.LPWSTR),
            ("dwX", w.DWORD),
            ("dwY", w.DWORD),
            ("dwXSize", w.DWORD),
            ("dwYSize", w.DWORD),
            ("dwXCountChars", w.DWORD),
            ("dwYCountChars", w.DWORD),
            ("dwFillAttribute", w.DWORD),
            ("dwFlags", w.DWORD),
            ("wShowWindow", w.WORD),
            ("cbReserved2", w.WORD),
            ("lpReserved2", ctypes.POINTER(ctypes.c_ubyte)),
            ("hStdInput", w.HANDLE),
            ("hStdOutput", w.HANDLE),
            ("hStdError", w.HANDLE),
        ]

    class ProcessInfo(ctypes.Structure):
        _fields_ = [("hProcess", w.HANDLE), ("hThread", w.HANDLE), ("dwProcessId", w.DWORD), ("dwThreadId", w.DWORD)]

    class BasicLimits(ctypes.Structure):
        _fields_ = [
            ("PerProcessUserTimeLimit", ctypes.c_longlong),
            ("PerJobUserTimeLimit", ctypes.c_longlong),
            ("LimitFlags", w.DWORD),
            ("MinimumWorkingSetSize", ctypes.c_size_t),
            ("MaximumWorkingSetSize", ctypes.c_size_t),
            ("ActiveProcessLimit", w.DWORD),
            ("Affinity", ctypes.c_size_t),
            ("PriorityClass", w.DWORD),
            ("SchedulingClass", w.DWORD),
        ]

    class IoCounters(ctypes.Structure):
        _fields_ = [
            (name, ctypes.c_ulonglong)
            for name in (
                "ReadOperationCount",
                "WriteOperationCount",
                "OtherOperationCount",
                "ReadTransferCount",
                "WriteTransferCount",
                "OtherTransferCount",
            )
        ]

    class ExtendedLimits(ctypes.Structure):
        _fields_ = [("BasicLimitInformation", BasicLimits), ("IoInfo", IoCounters)] + [
            (name, ctypes.c_size_t)
            for name in ("ProcessMemoryLimit", "JobMemoryLimit", "PeakProcessMemoryUsed", "PeakJobMemoryUsed")
        ]

    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    signatures = {
        "CreateJobObjectW": ([w.LPVOID, w.LPCWSTR], w.HANDLE),
        "SetInformationJobObject": ([w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD], w.BOOL),
        "AssignProcessToJobObject": ([w.HANDLE, w.HANDLE], w.BOOL),
        "CreateProcessW": (
            [
                w.LPCWSTR,
                w.LPWSTR,
                w.LPVOID,
                w.LPVOID,
                w.BOOL,
                w.DWORD,
                w.LPVOID,
                w.LPCWSTR,
                ctypes.POINTER(StartupInfo),
                ctypes.POINTER(ProcessInfo),
            ],
            w.BOOL,
        ),
        "ResumeThread": ([w.HANDLE], w.DWORD),
        "WaitForSingleObject": ([w.HANDLE, w.DWORD], w.DWORD),
        "GetExitCodeProcess": ([w.HANDLE, ctypes.POINTER(w.DWORD)], w.BOOL),
        "TerminateJobObject": ([w.HANDLE, w.UINT], w.BOOL),
        "TerminateProcess": ([w.HANDLE, w.UINT], w.BOOL),
        "CloseHandle": ([w.HANDLE], w.BOOL),
    }
    for name, (arguments, result_type) in signatures.items():
        function = getattr(kernel, name)
        function.argtypes, function.restype = arguments, result_type
    process, job, assigned = ProcessInfo(), None, False
    result = {"exit_code": None, "timed_out": False, "cleanup_errors": []}
    try:
        job = kernel.CreateJobObjectW(None, None)
        if not job:
            raise ctypes.WinError(ctypes.get_last_error())
        limits = ExtendedLimits()
        limits.BasicLimitInformation.LimitFlags = 0x2000  # KILL_ON_JOB_CLOSE
        if not kernel.SetInformationJobObject(job, 9, ctypes.byref(limits), ctypes.sizeof(limits)):
            raise ctypes.WinError(ctypes.get_last_error())
        with log_path.open("wb") as log, open(os.devnull, "rb") as stdin:
            log_handle = msvcrt.get_osfhandle(log.fileno())
            input_handle = msvcrt.get_osfhandle(stdin.fileno())
            startup = StartupInfo()
            startup.cb = ctypes.sizeof(startup)
            startup.dwFlags = 0x100  # STARTF_USESTDHANDLES
            startup.hStdInput = input_handle
            startup.hStdOutput = startup.hStdError = log_handle
            os.set_handle_inheritable(log_handle, True)
            os.set_handle_inheritable(input_handle, True)
            try:
                command_line = ctypes.create_unicode_buffer(subprocess.list2cmdline(command))
                if not kernel.CreateProcessW(
                    command[0],
                    command_line,
                    None,
                    None,
                    True,
                    0x4,
                    None,
                    str(cwd),
                    ctypes.byref(startup),
                    ctypes.byref(process),
                ):  # CREATE_SUSPENDED
                    raise ctypes.WinError(ctypes.get_last_error())
            finally:
                os.set_handle_inheritable(log_handle, False)
                os.set_handle_inheritable(input_handle, False)
            result["pid"] = process.dwProcessId
            if not kernel.AssignProcessToJobObject(job, process.hProcess):
                raise ctypes.WinError(ctypes.get_last_error())
            assigned = True
            if kernel.ResumeThread(process.hThread) == 0xFFFFFFFF:
                raise ctypes.WinError(ctypes.get_last_error())
            waited = kernel.WaitForSingleObject(process.hProcess, PROCESS_TIMEOUT_SECONDS * 1000)
            if waited == 0x102:
                result["timed_out"] = True
            elif waited != 0:
                raise ctypes.WinError(ctypes.get_last_error())
            else:
                code = w.DWORD()
                if not kernel.GetExitCodeProcess(process.hProcess, ctypes.byref(code)):
                    raise ctypes.WinError(ctypes.get_last_error())
                result["exit_code"] = code.value
    except Exception as error:
        result["launch_error"] = f"{type(error).__name__}: {error}"
    finally:
        if assigned:
            if not kernel.TerminateJobObject(job, 1):
                result["cleanup_errors"].append(str(ctypes.WinError(ctypes.get_last_error())))
        elif process.hProcess:
            if not kernel.TerminateProcess(process.hProcess, 1):
                result["cleanup_errors"].append(str(ctypes.WinError(ctypes.get_last_error())))
        if job:
            kernel.CloseHandle(job)  # Kill-on-close remains a second cleanup guarantee.
        if process.hProcess:
            result["process_exit_confirmed"] = kernel.WaitForSingleObject(process.hProcess, 2000) == 0
            if not result["process_exit_confirmed"]:
                result["cleanup_errors"].append("Process exit was not confirmed after job cleanup")
        for handle in (process.hThread, process.hProcess):
            if handle:
                kernel.CloseHandle(handle)
        result["cleanup_method"] = "Windows kill-on-close Job Object; assigned before resume"
    return result


def check_game(binary: Path, output: Path, expected_marker: str) -> dict[str, Any]:
    """Write log/PNGs/result.json under output and return a qualified outcome.

    A pass requires normal exit, the caller's game marker, and a nonuniform
    frame from a real renderer. Renderer availability problems and flat/missing
    frames remain inconclusive. No desktop capture or headless fallback is used.
    """
    started = time.monotonic()
    binary, output = Path(binary).resolve(), Path(output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    frame_directory = Path(tempfile.mkdtemp(prefix="frames-", dir=output))
    log_path = output / "renderer.log"
    result: dict[str, Any] = {
        "schema_version": 1,
        "status": "inconclusive",
        "binary": str(binary),
        "capture_source": "native MovieWriter game viewport PNG",
        "headless": False,
        "rendering_observed": False,
        "hardware_tested": False,
        "interaction_tested": False,
        "expected_marker": expected_marker,
        "marker_found": False,
        "log_file": str(log_path),
        "frames": [],
        "frame_directory": str(frame_directory),
        "process_timeout_seconds": PROCESS_TIMEOUT_SECONDS,
        "limitation": "Nonuniform pixels establish rendered output, not gameplay correctness or hardware compatibility.",
    }
    command = [
        str(binary),
        "--rendering-method",
        "gl_compatibility",
        "--rendering-driver",
        "opengl3_angle",
        "--audio-driver",
        "Dummy",
        "--windowed",
        "--resolution",
        "960x640",
        "--max-fps",
        "30",
        "--fixed-fps",
        "30",
        "--write-movie",
        str(frame_directory / "frame.png"),
        "--quit-after",
        "3",
        "--verbose",
    ]
    result.update(command=command, cwd=str(binary.parent))
    log_path.write_text("", encoding="utf-8")
    try:
        if os.name != "nt":
            result["reason"] = "A Windows display session is required; no graphics attempt was made."
        elif not binary.is_file() or not expected_marker.strip():
            result.update(status="failure", reason="Missing game executable or expected startup marker.")
        else:
            execution = _run_windows(command, binary.parent, log_path)
            result["process"] = execution
            log = ANSI.sub("", log_path.read_text(encoding="utf-8", errors="replace"))
            result["marker_found"] = expected_marker in log
            result["renderer_log_lines"] = [
                line
                for line in log.splitlines()
                if any(word in line.lower() for word in ("opengl", "angle", "renderer", "movie maker"))
            ][:30]
            paths = sorted(frame_directory.glob("frame*.png"))
            result["captured_frame_count"] = len(paths)
            # Last frame is most useful after scene startup; retain all originals.
            if paths:
                result["frames"].append(_png_stats(paths[-1]))
            visible = any(frame["nonuniform"] for frame in result["frames"])
            result["rendering_observed"] = visible
            if execution.get("cleanup_errors") or execution.get("launch_error"):
                result.update(
                    status="failure", reason="The graphics process could not be safely launched or cleaned up."
                )
            elif any(message in log.lower() for message in DISPLAY_ERRORS):
                result["reason"] = (
                    "The runner could not initialize the requested display renderer; inspect renderer.log."
                )
            elif execution["timed_out"]:
                result["reason"] = (
                    "The real-render attempt exceeded its 25-second deadline; its process tree was terminated."
                )
            elif execution["exit_code"] != 0:
                result.update(
                    status="failure", reason="The exported game exited with an error during the graphics attempt."
                )
            elif "ERROR:" in log or "Assertion failed" in log:
                result.update(
                    status="failure", reason="The exported game reported an engine error during the graphics attempt."
                )
            elif not result["marker_found"]:
                result.update(
                    status="failure", reason="The expected game startup marker was absent from the graphics run."
                )
            elif not visible:
                result["reason"] = (
                    "No valid nonuniform viewport frame was observed; rendered gameplay is not established."
                )
            else:
                result.update(
                    status="passed",
                    reason="The game emitted its startup marker and a nonuniform viewport PNG through the real renderer.",
                )
    except Exception as error:
        result.update(status="failure", reason=f"{type(error).__name__}: {error}")
    result["duration_seconds"] = round(time.monotonic() - started, 3)
    result["result_file"] = str(output / "result.json")
    (output / "result.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("expected_marker")
    arguments = parser.parse_args()
    result = check_game(arguments.binary, arguments.output, arguments.expected_marker)
    print(json.dumps(result, indent=2))
    return {"passed": 0, "failure": 1, "inconclusive": 2}[result["status"]]


if __name__ == "__main__":
    raise SystemExit(main())
